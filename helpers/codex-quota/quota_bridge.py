#!/usr/bin/env python3
"""Serve a read-only Codex quota snapshot over HTTP."""

import argparse
import json
import logging
import os
import selectors
import shutil
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


class QuotaUnavailable(Exception):
    """The Codex App Server did not provide a usable quota snapshot."""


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


class QuotaCache:
    def __init__(self, codex, interval, timeout):
        self.codex = codex
        self.interval = interval
        self.timeout = timeout
        self.lock = threading.Lock()
        self.fetched_at = None
        self.quota = {}
        self.failed = False

    def refresh(self, stop):
        while not stop.is_set():
            quota = None
            try:
                quota = read_quota(self.codex, self.timeout)
            except QuotaUnavailable as error:
                logging.warning("Quota refresh failed: %s", error)
            except (OSError, ValueError, AttributeError, TypeError):
                logging.warning("Quota refresh failed: unable to read the Codex App Server")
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


def quota_handler(cache):
    class QuotaHandler(BaseHTTPRequestHandler):
        timeout = 5

        def do_GET(self):
            if self.path == "/quota":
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
    parser.add_argument("--interval", type=positive_int, default=60, help="seconds between refreshes")
    parser.add_argument("--timeout", type=positive_int, default=15, help="seconds allowed per refresh")
    parser.add_argument("--codex", default="codex", help="Codex CLI executable")
    args = parser.parse_args()
    if args.port > 65535:
        parser.error("--port must be at most 65535")
    codex = shutil.which(args.codex)
    if not codex:
        parser.error(f"Codex executable not found: {args.codex}")

    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    cache = QuotaCache(codex, args.interval, args.timeout)
    stop = threading.Event()
    refresh = threading.Thread(target=cache.refresh, args=(stop,))
    try:
        with ThreadingHTTPServer((args.bind, args.port), quota_handler(cache)) as server:
            logging.info("Serving quota at http://%s:%d/quota", args.bind, args.port)
            refresh.start()
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
            finally:
                stop.set()
                refresh.join()
    except OSError as error:
        parser.exit(1, f"Could not serve quota: {error}\n")


if __name__ == "__main__":
    main()
