#!/usr/bin/env python3
"""Check the Claude side of the quota bridge with a stand-in CLI."""

import json
import pathlib
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).parent.parent / "helpers/codex-quota"))
import quota_bridge as bridge


def limit(kind, percent, resets_at):
    return {"kind": kind, "group": "x", "percent": percent, "resets_at": resets_at}


class ClaudeQuota(unittest.TestCase):
    def read(self, *messages, timeout=10, prefix=""):
        with tempfile.TemporaryDirectory() as folder:
            cli = pathlib.Path(folder, "claude")
            lines = "\n".join(json.dumps(message) for message in messages)
            cli.write_text(f"#!/bin/sh\n{prefix}\ncat <<'END'\n{lines}\nEND\n")
            cli.chmod(0o755)
            return bridge.read_claude_quota(str(cli), timeout)

    def report(self, limits):
        return {"type": "assistant", "usage_report": {"rate_limits": {"limits": limits}}}

    def test_reads_session_and_weekly(self):
        quota = self.read({"type": "system"}, self.report([
            limit("session", 12.5, "2026-12-26T15:00:00.123456+00:00"),
            limit("weekly_all", 104, "2026-12-26T16:00:00+01:00"),
            limit("weekly_scoped", 80, "2026-12-26T15:00:00Z"),
        ]), {"type": "result"})
        self.assertEqual(quota, {"provider": {"name": "Claude"}, "windows": [
            {"windowDurationMins": 300, "usedPercent": 12.5, "resetsAt": 1798297200},
            {"windowDurationMins": 10080, "usedPercent": 100, "resetsAt": 1798297200},
        ]})

    def test_missing_reset(self):
        quota = self.read(self.report([limit("session", 0, None)]))
        self.assertIsNone(quota["windows"][0]["resetsAt"])

    def test_unavailable(self):
        for message in ({"type": "assistant"},
                        {"type": "assistant", "usage_report": {"rate_limits": None}},
                        self.report(None), self.report([]),
                        self.report([limit("weekly_scoped", 1, None)]),
                        self.report([limit("session", "1", None)])):
            with self.subTest(message=message), self.assertRaises(bridge.QuotaUnavailable):
                self.read(message)

    def test_timeout(self):
        with self.assertRaises(bridge.QuotaUnavailable):
            self.read(timeout=0.2, prefix="exec sleep 5")


if __name__ == "__main__":
    unittest.main()
