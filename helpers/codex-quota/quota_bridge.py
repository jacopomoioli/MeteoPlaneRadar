#!/usr/bin/env python3
"""Serve read-only Codex and Claude quota snapshots over HTTP."""

import argparse
import json
import logging
import os
import selectors
import shutil
import subprocess
import threading
import time
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


class QuotaUnavailable(Exception):
    """The CLI did not provide a usable quota snapshot."""


def send_message(process, message):
    process.stdin.write(json.dumps(message).encode("utf-8") + b"\n")


class AppServerReplies:
    def __init__(self, process, selector, timeout):
        self.output = process.stdout
        self.selector = selector
        self.selector.register(self.output, selectors.EVENT_READ)
        self.deadline = time.monotonic() + timeout
        self.pending = b""

    def result(self, request_id, method):
        while True:
            line, newline, rest = self.pending.partition(b"\n")
            if newline:
                self.pending = rest
                message = json.loads(line)
                if message.get("id") != request_id or "method" in message:
                    continue
                if "result" not in message or "error" in message:
                    raise QuotaUnavailable(f"Codex rejected {method}")
                return message["result"]

            remaining = self.deadline - time.monotonic()
            if remaining <= 0 or not self.selector.select(remaining):
                raise QuotaUnavailable("Codex App Server timed out")
            chunk = os.read(self.output.fileno(), 8192)
            if not chunk:
                raise QuotaUnavailable("Codex App Server closed its output")
            self.pending += chunk
            if len(self.pending) > 1024 * 1024:
                raise QuotaUnavailable("Codex App Server response exceeded 1 MiB")


def quota_windows(result):
    buckets = result.get("rateLimitsByLimitId") or {}
    limits = buckets.get("codex") or result.get("rateLimits") or {}
    if limits.get("limitId") not in (None, "codex"):
        raise QuotaUnavailable("Codex quota bucket is missing")

    windows = []
    for slot in ("primary", "secondary"):
        window = limits.get(slot)
        if not window:
            continue
        used = window.get("usedPercent")
        duration = window.get("windowDurationMins")
        reset = window.get("resetsAt")
        if type(used) not in (int, float) or not 0 <= used <= 100:
            raise QuotaUnavailable("Codex returned an invalid usage percentage")
        if duration is not None and (type(duration) is not int or duration <= 0):
            raise QuotaUnavailable("Codex returned an invalid quota window length")
        if reset is not None and (type(reset) is not int or reset < 0):
            raise QuotaUnavailable("Codex returned an invalid reset time")
        windows.append({
            "windowDurationMins": duration,
            "usedPercent": used,
            "resetsAt": reset,
        })

    if not windows:
        raise QuotaUnavailable("Codex returned no quota windows")
    return windows


def read_quota(codex, timeout):
    with subprocess.Popen(
        [codex, "app-server", "--listen", "stdio://"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
        bufsize=0,
    ) as process:
        try:
            with selectors.DefaultSelector() as selector:
                replies = AppServerReplies(process, selector, timeout)
                send_message(process, {
                    "id": 0,
                    "method": "initialize",
                    "params": {
                        "clientInfo": {
                            "name": "meteoplaneradar_quota",
                            "title": "MeteoPlaneRadar quota bridge",
                            "version": "0.1.0",
                        },
                    },
                })
                replies.result(0, "initialize")
                send_message(process, {"method": "initialized", "params": {}})
                send_message(process, {"id": 1, "method": "account/rateLimits/read"})
                result = replies.result(1, "account/rateLimits/read")
                credits = result.get("rateLimitResetCredits")
                count = credits.get("availableCount") if isinstance(credits, dict) else None
                return {
                    "windows": quota_windows(result),
                    "availableResetCount": count if type(count) is int and count >= 0 else None,
                }
        finally:
            process.stdin.close()
            try:
                process.wait(timeout=1)
            except subprocess.TimeoutExpired:
                process.kill()


CLAUDE_WINDOWS = {"session": 300, "weekly_all": 10080}


def claude_windows(report):
    limits = (report.get("rate_limits") or {}).get("limits")
    if not limits:
        raise QuotaUnavailable("Claude returned no plan limits")

    windows = []
    for limit in limits:
        # Model-specific weekly limits are left out: the radar has one weekly ring.
        duration = CLAUDE_WINDOWS.get(limit.get("kind"))
        if duration is None:
            continue
        used = limit.get("percent")
        if type(used) not in (int, float) or not used >= 0:
            raise QuotaUnavailable("Claude returned an invalid usage percentage")
        reset = limit.get("resets_at")
        if reset is not None:
            # Python before 3.11 does not accept the Z suffix.
            moment = datetime.fromisoformat(reset.replace("Z", "+00:00"))
            if moment.tzinfo is None:
                moment = moment.replace(tzinfo=timezone.utc)
            reset = int(moment.timestamp())
        windows.append({
            "windowDurationMins": duration,
            "usedPercent": min(used, 100),
            "resetsAt": reset,
        })

    if not windows:
        raise QuotaUnavailable("Claude returned no session or weekly limit")
    return windows


def read_claude_quota(claude, timeout):
    # /usage is answered by the CLI itself: no model call, so it uses no quota.
    try:
        output = subprocess.run(
            [claude, "-p", "/usage", "--output-format", "stream-json", "--verbose",
             "--no-session-persistence", "--strict-mcp-config", "--setting-sources", ""],
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            timeout=timeout,
        ).stdout
    except subprocess.TimeoutExpired:
        raise QuotaUnavailable("Claude Code timed out") from None
    for line in output.splitlines():
        message = json.loads(line)
        if message.get("type") == "assistant" and message.get("usage_report"):
            return {
                "provider": {"name": "Claude"},
                "windows": claude_windows(message["usage_report"]),
            }
    raise QuotaUnavailable("Claude returned no usage report; sign in with `claude auth login`")


class QuotaCache:
    def __init__(self, name, read, interval):
        self.name = name
        self.read = read
        self.interval = interval
        self.lock = threading.Lock()
        self.fetched_at = None
        self.quota = {}
        self.failed = False

    def refresh(self, stop):
        while not stop.is_set():
            quota = None
            try:
                quota = self.read()
            except QuotaUnavailable as error:
                logging.warning("%s quota refresh failed: %s", self.name, error)
            except (OSError, ValueError, AttributeError, TypeError):
                logging.warning("%s quota refresh failed: unable to read the CLI", self.name)
            with self.lock:
                self.failed = quota is None
                if quota is not None:
                    self.fetched_at = int(time.time())
                    self.quota = quota
            stop.wait(self.interval)

    def snapshot(self):
        with self.lock:
            if self.fetched_at is None:
                return 503, {"error": "quota_unavailable"}
            return 200, {
                "fetchedAt": self.fetched_at,
                "stale": self.failed or time.time() - self.fetched_at > 2 * self.interval,
                **self.quota,
            }


def quota_handler(caches):
    class QuotaHandler(BaseHTTPRequestHandler):
        timeout = 5

        def do_GET(self):
            cache = caches.get(self.path)
            if cache:
                status, snapshot = cache.snapshot()
            else:
                status, snapshot = 404, {"error": "not_found"}
            body = json.dumps(snapshot).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, format, *args):
            pass

    return QuotaHandler


def positive_int(value):
    number = int(value)
    if number <= 0:
        raise argparse.ArgumentTypeError("must be greater than zero")
    return number


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", default="127.0.0.1", help="IPv4 address to listen on")
    parser.add_argument("--port", type=positive_int, default=8765)
    parser.add_argument("--interval", type=positive_int, default=60, help="seconds between Codex refreshes")
    parser.add_argument("--claude-interval", type=positive_int, default=180, help="seconds between Claude refreshes")
    parser.add_argument("--timeout", type=positive_int, default=15, help="seconds allowed per refresh")
    parser.add_argument("--codex", default="codex", help="Codex CLI executable")
    parser.add_argument("--claude", default="claude", help="Claude Code CLI executable")
    args = parser.parse_args()
    if args.port > 65535:
        parser.error("--port must be at most 65535")
    codex = shutil.which(args.codex)
    claude = shutil.which(args.claude)
    if not codex and not claude:
        parser.error(f"Neither Codex nor Claude Code was found: {args.codex}, {args.claude}")

    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    caches = {}
    if codex:
        caches["/quota"] = QuotaCache(
            "Codex", lambda: read_quota(codex, args.timeout), args.interval)
    else:
        logging.warning("Codex executable not found: %s", args.codex)
    if claude:
        caches["/claude"] = QuotaCache(
            "Claude", lambda: read_claude_quota(claude, args.timeout), args.claude_interval)
    else:
        logging.warning("Claude Code executable not found: %s", args.claude)
    stop = threading.Event()
    refreshes = [threading.Thread(target=cache.refresh, args=(stop,)) for cache in caches.values()]
    try:
        with ThreadingHTTPServer((args.bind, args.port), quota_handler(caches)) as server:
            for path in caches:
                logging.info("Serving quota at http://%s:%d%s", args.bind, args.port, path)
            for refresh in refreshes:
                refresh.start()
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
            finally:
                stop.set()
                for refresh in refreshes:
                    refresh.join()
    except OSError as error:
        parser.exit(1, f"Could not serve quota: {error}\n")


if __name__ == "__main__":
    main()
