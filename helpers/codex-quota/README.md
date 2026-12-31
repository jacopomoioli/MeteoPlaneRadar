# Codex and Claude quota bridge

This helper runs on a Mac with Python 3 and the Codex CLI, the Claude Code CLI, or both. It reads the quota of the signed-in ChatGPT and Claude accounts and serves a small JSON feed for each to MeteoPlaneRadar. A CLI that is not installed is skipped. Codex App Server runs as a child process over private pipes. Only the helper's HTTP port is reachable on the network.

## Run it

From the project root, check that the CLI is signed in with ChatGPT using `codex login status`. If needed, run `codex login` to sign in.

```sh
python3 helpers/codex-quota/quota_bridge.py
curl -i http://127.0.0.1:8765/quota
```

By default the helper listens on the Mac's loopback address. For the ESP32, restart the helper with your Mac's Wi-Fi LAN address in place of the example address.

```sh
python3 helpers/codex-quota/quota_bridge.py --bind 192.168.1.20
```

The feed URLs are then `http://192.168.1.20:8765/quota` for ChatGPT and `http://192.168.1.20:8765/claude` for Claude. Any device that can reach that address and port can read the quota over plain HTTP, so use a trusted LAN. Run the helper while you want updates. Press Ctrl+C to stop it. Run with `--help` for the port, refresh interval, timeout, and Codex executable options.

## Claude

Sign the CLI in with your Claude subscription using `claude auth login` and check it with `claude auth status`. A sign-in in the Claude desktop app does not count. The helper then runs `claude -p /usage` every 180 seconds (`--claude-interval`). Claude Code answers that command itself, so it makes no model call and uses no quota, and the helper never reads your credentials. It needs a Claude Code version that returns a structured usage report, which Anthropic marks as experimental.

`GET /claude` uses the format below with the five-hour and weekly all-models limits. It adds `"provider": {"name": "Claude"}` and has no `availableResetCount`. Model-specific weekly limits are left out.

## Feed format

`GET /quota` serves the cached result. The first refresh starts immediately and the helper waits 60 seconds between refreshes by default.

```json
{
  "fetchedAt": 1798032000,
  "stale": false,
  "availableResetCount": 2,
  "windows": [
    { "windowDurationMins": 300, "usedPercent": 28, "resetsAt": 1798046400 },
    { "windowDurationMins": 10080, "usedPercent": 59, "resetsAt": 1798464000 }
  ]
}
```

All timestamps are Unix seconds. The feed includes the windows Codex reports for the account. A window's duration or reset timestamp can be `null` if Codex omits it. To display the remaining percentage, subtract `usedPercent` from 100.

`availableResetCount` is the number of earned resets Codex reports as available to use. It can be `0` and is `null` when Codex supplies no usable count. The feed only reads the count.

Until the first successful refresh, the endpoint responds with HTTP 503 and `{"error":"quota_unavailable"}`. After a successful refresh, a failed refresh keeps the last snapshot and sets `stale` to `true`. A radar client can also use its own last successful fetch time if the Mac goes offline.

In MeteoPlaneRadar's web interface, open **AI Usage**, enable **ChatGPT** or **Claude**, enter its feed URL, and enable the **AI Usage** screen under **Screens**. After the device restarts, select **AI Usage** in the **Preview** remote control or cycle to it on the display.
