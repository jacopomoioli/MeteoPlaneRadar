#include "ScreenChatGPT.h"
#include "Buzzer.h"
#include "FeedJobs.h"
#include "Layout.h"
#include "Net.h"
#include "Outside.h"
#include "Settings.h"
#include "TimeUtil.h"
#include "UI.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {

constexpr unsigned long POLL_MS = 60000;
constexpr unsigned long RETRY_MS = 15000;
constexpr int CX = LCD_WIDTH / 2;
constexpr int CY = 250;
constexpr int RING_WIDTH = 27;
constexpr uint16_t TRACK = 0x2105;
constexpr uint16_t WEEK_GREEN = 0x1E6F;
constexpr uint16_t FIVE_GREEN = 0x4EEB;
// Claude keeps its own hue so the active provider is obvious at a glance.
constexpr uint16_t CLAUDE_WEEK = 0xDBAA;
constexpr uint16_t CLAUDE_FIVE = 0xFC66;
constexpr uint16_t AMBER = 0xFE46;
constexpr uint16_t QUOTA_RED = 0xF9A7;
constexpr uint16_t SECONDARY = 0xBDF7;

struct QuotaWindow {
  float remaining = -1;
  time_t resetsAt = 0;
};

struct UsageSnapshot {
  char provider[20] = "";
  QuotaWindow fiveHours;
  QuotaWindow weekly;
  QuotaWindow monthly;
  int resets = -1;
  bool stale = false;
};

struct ProviderState {
  UsageSnapshot snapshot;
  QuotaWindow lastFreshFiveHours;
  bool haveSnapshot = false;
  bool lastFailed = false;
  int lastHttpStatus = 0;
  bool everAttempted = false;
  unsigned long lastAttempt = 0;
  unsigned long lastGood = 0;
};

FeedJob job;
ProviderState states[USAGE_PROVIDER_COUNT];
uint8_t activeProvider = 0xFF;
char chatGptConfigUrl[CHATGPT_QUOTA_URL_MAX + 1] = "";
char claudeConfigUrl[CLAUDE_QUOTA_URL_MAX + 1] = "";
char openCodeConfigKey[OPENCODE_API_KEY_MAX + 1] = "";
uint8_t requestProvider = USAGE_PROVIDER_CHATGPT;
static_assert(CLAUDE_QUOTA_URL_MAX == CHATGPT_QUOTA_URL_MAX, "requestUrl holds either feed URL");
char requestUrl[CHATGPT_QUOTA_URL_MAX + 1] = "";
char requestKey[OPENCODE_API_KEY_MAX + 1] = "";
int fetchStatus = 0;
UsageSnapshot result;
bool resultReady, redraw;
unsigned long lastDraw;

void setProviderName(char* dst, size_t cap, const char* name) {
  if (!name || !*name) return;
  size_t n = 0;
  for (const char* p = name; *p && n + 1 < cap; ++p) {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c < 32 || c > 126) return;
    ++n;
  }
  if (!n) return;
  n = 0;
  for (const char* p = name; *p && n + 1 < cap; ++p) dst[n++] = *p;
  dst[n] = '\0';
}

bool parseIsoTime(const char* value, time_t* out) {
  if (!value) return false;
  int y, mo, d, hh, mm, ss, used = 0;
  if (sscanf(value, "%d-%d-%dT%d:%d:%d%n", &y, &mo, &d, &hh, &mm, &ss, &used) != 6) return false;
  const char* tail = value + used;
  if (tail[0] == 'Z') {
    tail++;
  } else if (tail[0] == '.') {
    ++tail;
    while (*tail >= '0' && *tail <= '9') ++tail;
    if (*tail != 'Z') return false;
    tail++;
  } else {
    return false;
  }
  if (*tail || y < 2000 || y > 2100 || mo < 1 || mo > 12 || d < 1 || d > 31 ||
      hh < 0 || hh > 23 || mm < 0 || mm > 59 || ss < 0 || ss > 59) return false;
  if (out) *out = TimeUtil_UtcToEpoch(y, mo, d, hh, mm, ss);
  return true;
}

bool parseFeedWindow(const JsonObjectConst& row, QuotaWindow& out) {
  const JsonVariantConst usedValue = row["usedPercent"];
  if (!usedValue.is<float>()) return false;
  const float used = usedValue.as<float>();
  if (!(used >= 0 && used <= 100)) return false;
  out.remaining = 100 - used;
  const time_t reset = row["resetsAt"].as<int64_t>();
  out.resetsAt = reset > 0 ? reset : 0;
  return true;
}

bool parseBridgeFeed(const String& body, const char* providerName) {
  JsonDocument doc;
  if (body.length() > 2048 || deserializeJson(doc, body)) return false;
  const JsonArrayConst windows = doc["windows"].as<JsonArrayConst>();
  if (windows.isNull()) return false;

  setProviderName(result.provider, sizeof(result.provider), providerName);
  if (const char* name = doc["provider"]["name"].as<const char*>()) {
    setProviderName(result.provider, sizeof(result.provider), name);
  }

  bool any = false;
  for (JsonObjectConst row : windows) {
    const int duration = row["windowDurationMins"] | 0;
    QuotaWindow* window = nullptr;
    if (duration == 300) window = &result.fiveHours;
    else if (duration == 10080) window = &result.weekly;
    else if (duration == 43200) window = &result.monthly;
    if (!window || !parseFeedWindow(row, *window)) continue;
    any = true;
  }
  if (doc["availableResetCount"].is<int>()) {
    const int count = doc["availableResetCount"].as<int>();
    if (count >= 0) result.resets = count;
  }
  result.stale = doc["stale"] | false;
  return any || result.resets >= 0;
}

bool parseOpenCodeMeter(const JsonVariantConst& meter, QuotaWindow& out) {
  const JsonObjectConst row = meter.as<JsonObjectConst>();
  if (row.isNull()) return false;
  const JsonVariantConst percentValue = row["percent"];
  if (!percentValue.is<float>()) return false;
  const float used = percentValue.as<float>();
  if (!(used >= 0 && used <= 100)) return false;
  out.remaining = 100 - used;
  out.resetsAt = 0;
  const JsonVariantConst resetValue = row["resetsAt"];
  if (resetValue.is<const char*>()) {
    parseIsoTime(resetValue.as<const char*>(), &out.resetsAt);
  }
  return true;
}

bool parseOpenCodeDirect(const String& body) {
  JsonDocument doc;
  if (body.length() > 2048 || deserializeJson(doc, body)) return false;
  const JsonObjectConst usage = doc["usage"].as<JsonObjectConst>();
  if (usage.isNull()) return false;
  setProviderName(result.provider, sizeof(result.provider), "OpenCode Go");
  bool any = false;
  any |= parseOpenCodeMeter(usage["rolling"], result.fiveHours);
  any |= parseOpenCodeMeter(usage["weekly"], result.weekly);
  any |= parseOpenCodeMeter(usage["monthly"], result.monthly);
  return any;
}

void fetchUsage() {
  result = {};
  resultReady = false;
  fetchStatus = 0;
  String body;
  if (requestProvider == USAGE_PROVIDER_OPENCODE_GO) {
    if (!Net_GetString(OPENCODE_USAGE_URL, body, "AIUSAGE", true,
                       requestKey, &fetchStatus)) return;
    resultReady = parseOpenCodeDirect(body);
  } else {
    if (!Net_GetString(requestUrl, body, "AIUSAGE",
                       strncmp(requestUrl, "https://", 8) == 0, nullptr, &fetchStatus)) return;
    resultReady = parseBridgeFeed(body, requestProvider == USAGE_PROVIDER_CLAUDE ? "Claude" : "ChatGPT");
  }
}

const char* bridgeUrl(uint8_t provider) {
  return provider == USAGE_PROVIDER_CLAUDE ? Settings_ClaudeQuotaUrl() : Settings_ChatGPTQuotaUrl();
}

bool providerEnabled(uint8_t provider) {
  if (provider == USAGE_PROVIDER_CHATGPT) return Settings_UsageChatGPT();
  if (provider == USAGE_PROVIDER_OPENCODE_GO) return Settings_UsageOpenCode();
  if (provider == USAGE_PROVIDER_CLAUDE) return Settings_UsageClaude();
  return false;
}

uint8_t firstEnabledProvider() {
  for (uint8_t i = 0; i < USAGE_PROVIDER_COUNT; ++i) {
    const uint8_t provider = Settings_UsageOrder(i);
    if (providerEnabled(provider)) return provider;
  }
  return 0xFF;
}

void resetProvider(uint8_t provider) {
  if (provider >= USAGE_PROVIDER_COUNT) return;
  states[provider] = {};
  redraw = true;
}

void activateProvider(uint8_t provider) {
  if (activeProvider == provider) return;
  activeProvider = provider;
  redraw = true;
}

bool requestStillCurrent() {
  if (requestProvider == USAGE_PROVIDER_OPENCODE_GO)
    return strcmp(requestKey, Settings_OpenCodeUsageKey()) == 0;
  return strcmp(requestUrl, bridgeUrl(requestProvider)) == 0;
}

void publishUsage() {
  if (!requestStillCurrent()) return;
  ProviderState& state = states[requestProvider];
  state.lastHttpStatus = fetchStatus;
  state.lastFailed = !resultReady;
  if (resultReady) {
    const QuotaWindow& window = result.fiveHours;
    if (!result.stale && window.remaining >= 0) {
      if (state.lastFreshFiveHours.remaining >= 0) {
        const time_t previousReset = state.lastFreshFiveHours.resetsAt;
        const bool regainedQuota = window.remaining > state.lastFreshFiveHours.remaining;
        const bool expired = previousReset && Outside_TimeValid() && time(nullptr) >= previousReset;
        const bool newWindow = previousReset && window.resetsAt > previousReset &&
                               (expired || regainedQuota);
        const bool clearedWindow = expired && !window.resetsAt &&
                                   window.remaining == 100 && regainedQuota;
        if ((newWindow || clearedWindow) && Settings_BuzzerQuotaReset())
          Buzzer_Request(BuzzerSound::QuotaReset);
        if (window.remaining == 0 && state.lastFreshFiveHours.remaining > 0 && Settings_BuzzerQuotaEmpty())
          Buzzer_Request(BuzzerSound::QuotaEmpty);
      }
      state.lastFreshFiveHours = window;
    }
    state.snapshot = result;
    state.haveSnapshot = true;
    state.lastGood = millis();
  }
  redraw = true;
}

uint16_t ringColor(float remaining, uint16_t ample, uint16_t low) {
  // Keep the provider colour with ample quota, then move through low to red.
  if (remaining >= 60) return ample;
  if (remaining >= 20) return UI_Blend565(ample, low, lroundf((60 - remaining) * 15 / 40));
  return UI_Blend565(low, QUOTA_RED, lroundf((20 - remaining) * 15 / 20));
}

struct Point {
  int x, y;
};

Point ringPoint(int radius, float angle) {
  constexpr float radiansPerDegree = PI / 180.0f;
  const float a = angle * radiansPerDegree;
  return {CX + static_cast<int>(lroundf(radius * sinf(a))),
          CY - static_cast<int>(lroundf(radius * cosf(a)))};
}

void drawRingLabel(const char* label, int y, bool filled, uint16_t unfilledText = C_WHITE) {
  if (!filled) {
    const int w = Layout_TextW(label, 2) + 10;
    gfx->fillRoundRect(CX - w / 2, y - 2, w, 20, 4, TRACK);
  }
  UI_TextCentered(label, y, filled ? C_BLACK : unfilledText, 2);
}

void drawRing(int radius, const QuotaWindow& window, const char* label,
              uint16_t ample, uint16_t low) {
  const int inner = radius - RING_WIDTH;
  const float remaining = window.remaining;
  const bool full = remaining >= 100;
  const uint16_t color = ringColor(remaining < 0 ? 0 : remaining, ample, low);
  gfx->fillCircle(CX, CY, radius, full ? color : TRACK);
  gfx->fillCircle(CX, CY, inner, C_BLACK);

  if (!full && remaining > 0) {
    const float end = remaining * 3.6f;
    Point outerStart{CX, CY - radius};
    Point innerStart{CX, CY - inner};
    for (float a = 0; a < end; a += 3) {
      const float next = fminf(a + 3, end);
      const Point outerEnd = ringPoint(radius, next);
      const Point innerEnd = ringPoint(inner, next);
      gfx->fillTriangle(outerStart.x, outerStart.y, outerEnd.x, outerEnd.y,
                        innerEnd.x, innerEnd.y, color);
      gfx->fillTriangle(outerStart.x, outerStart.y, innerEnd.x, innerEnd.y,
                        innerStart.x, innerStart.y, color);
      outerStart = outerEnd;
      innerStart = innerEnd;
    }
  }

  char percent[20] = "--";
  if (remaining >= 0) snprintf(percent, sizeof(percent), "%ld%% left", lroundf(remaining));
  drawRingLabel(percent, CY - radius + 8, full, remaining == 0 ? QUOTA_RED : C_WHITE);
  drawRingLabel(label, CY + radius - 24, remaining >= 56);
}

void formatCountdown(const QuotaWindow& window, time_t now, char* text, size_t cap) {
  if (!window.resetsAt || !now) {
    strlcpy(text, "--", cap);
    return;
  }
  const uint64_t seconds = window.resetsAt > now ? static_cast<uint64_t>(window.resetsAt - now) : 0;
  const auto minutes = (seconds + 59) / 60;
  if (minutes >= 1440)
    snprintf(text, cap, "%llud %uh %um", static_cast<unsigned long long>(minutes / 1440),
             static_cast<unsigned>(minutes / 60 % 24), static_cast<unsigned>(minutes % 60));
  else if (minutes >= 60)
    snprintf(text, cap, "%uh %um", static_cast<unsigned>(minutes / 60),
             static_cast<unsigned>(minutes % 60));
  else
    snprintf(text, cap, "%um", static_cast<unsigned>(minutes));
}

}  // namespace

bool ScreenChatGPT_Tick() {
  const unsigned long now = millis();
  const char* key = Settings_OpenCodeUsageKey();
  if (strcmp(chatGptConfigUrl, Settings_ChatGPTQuotaUrl()) != 0) {
    strlcpy(chatGptConfigUrl, Settings_ChatGPTQuotaUrl(), sizeof(chatGptConfigUrl));
    resetProvider(USAGE_PROVIDER_CHATGPT);
  }
  if (strcmp(claudeConfigUrl, Settings_ClaudeQuotaUrl()) != 0) {
    strlcpy(claudeConfigUrl, Settings_ClaudeQuotaUrl(), sizeof(claudeConfigUrl));
    resetProvider(USAGE_PROVIDER_CLAUDE);
  }
  if (strcmp(openCodeConfigKey, key) != 0) {
    strlcpy(openCodeConfigKey, key, sizeof(openCodeConfigKey));
    resetProvider(USAGE_PROVIDER_OPENCODE_GO);
  }
  if (!providerEnabled(activeProvider)) {
    const uint8_t next = firstEnabledProvider();
    if (next != activeProvider) activateProvider(next);
  }
  if (activeProvider == 0xFF) {
    if (!redraw && now - lastDraw < 1000) return false;
    lastDraw = now;
    redraw = false;
    return true;
  }

  const uint8_t provider = activeProvider;
  const char* url = bridgeUrl(provider);
  ProviderState& state = states[provider];
  const bool configured = provider == USAGE_PROVIDER_OPENCODE_GO ? *key != '\0' : *url != '\0';
  const bool slowFailure = provider == USAGE_PROVIDER_OPENCODE_GO &&
                           (state.lastHttpStatus == 401 || state.lastHttpStatus == 403 ||
                            state.lastHttpStatus == 429);
  const unsigned long interval = state.lastFailed ? (slowFailure ? POLL_MS : RETRY_MS) : POLL_MS;
  if (configured && !job.busy() && WiFi.status() == WL_CONNECTED &&
      (!state.everAttempted || now - state.lastAttempt >= interval)) {
    requestProvider = provider;
    if (provider == USAGE_PROVIDER_OPENCODE_GO) {
      requestUrl[0] = '\0';
      strlcpy(requestKey, key, sizeof(requestKey));
    } else {
      strlcpy(requestUrl, url, sizeof(requestUrl));
      requestKey[0] = '\0';
    }
    if (job.submit(fetchUsage, publishUsage)) {
      state.lastAttempt = now;
      state.everAttempted = true;
    }
  }
  if (!redraw && now - lastDraw < 1000) return false;
  lastDraw = now;
  redraw = false;
  return true;
}

bool ScreenChatGPT_SwitchProvider() {
  if (activeProvider == 0xFF) {
    const uint8_t first = firstEnabledProvider();
    if (first == 0xFF) return false;
    activateProvider(first);
    return true;
  }
  uint8_t currentIndex = 0;
  bool found = false;
  for (uint8_t i = 0; i < USAGE_PROVIDER_COUNT; ++i) {
    if (Settings_UsageOrder(i) == activeProvider) {
      currentIndex = i;
      found = true;
      break;
    }
  }
  if (!found) return false;
  for (uint8_t step = 1; step < USAGE_PROVIDER_COUNT; ++step) {
    const uint8_t provider = Settings_UsageOrder((currentIndex + step) % USAGE_PROVIDER_COUNT);
    if (providerEnabled(provider) && provider != activeProvider) {
      activateProvider(provider);
      return true;
    }
  }
  return false;
}

void ScreenChatGPT_Draw() {
  Layout_Begin();
  gfx->fillScreen(C_BLACK);
  UI_DrawStatusLine(LY_STATUS);

  uint8_t provider = activeProvider;
  if (!providerEnabled(provider)) provider = firstEnabledProvider();
  const bool claude = provider == USAGE_PROVIDER_CLAUDE;
  const char* url = bridgeUrl(provider);
  const char* key = Settings_OpenCodeUsageKey();
  const ProviderState* state = provider == 0xFF ? nullptr : &states[provider];
  bool current = state && provider == activeProvider && state->haveSnapshot;
  if (current) {
    if (provider == USAGE_PROVIDER_OPENCODE_GO) current = strcmp(key, openCodeConfigKey) == 0;
    else current = strcmp(url, claude ? claudeConfigUrl : chatGptConfigUrl) == 0;
  }
  const UsageSnapshot shown = current ? state->snapshot : UsageSnapshot{};
  const char* providerName = provider == 0xFF
      ? "AI Usage"
      : (shown.provider[0]
          ? shown.provider
          : (provider == USAGE_PROVIDER_OPENCODE_GO ? "OpenCode Go" : claude ? "Claude" : "ChatGPT"));

  // Claude goes straight from orange to red: amber would look like the low
  // quota warning of the green providers.
  drawRing(194, shown.weekly, "Weekly", claude ? CLAUDE_WEEK : WEEK_GREEN, claude ? CLAUDE_WEEK : AMBER);
  drawRing(161, shown.fiveHours, "5 Hours", claude ? CLAUDE_FIVE : FIVE_GREEN, claude ? CLAUDE_FIVE : AMBER);

  const time_t now = Outside_TimeValid() ? time(nullptr) : 0;
  char line[48];
  char tail[32];
  UI_TextCentered(providerName, 144, claude ? CLAUDE_FIVE : C_WHITE, 2);
  formatCountdown(shown.fiveHours, now, line, sizeof(line));
  UI_TextCentered(line, 179, C_WHITE, Layout_TextW(line, 5) <= 232 ? 5 : 3);
  UI_TextCentered("Until 5-hour reset", 223, SECONDARY, 2);
  gfx->drawFastHLine(CX - 81, 249, 162, TRACK);
  formatCountdown(shown.weekly, now, line, sizeof(line));
  UI_TextCentered(line, 261, C_WHITE, 3);
  UI_TextCentered("Until weekly reset", 287, SECONDARY, 2);
  gfx->drawFastHLine(CX - 81, 312, 162, TRACK);

  if (provider == USAGE_PROVIDER_OPENCODE_GO || shown.monthly.remaining >= 0) {
    if (shown.monthly.remaining >= 0)
      snprintf(line, sizeof(line), "Monthly %ld%% left", lroundf(shown.monthly.remaining));
    else
      strlcpy(line, "Monthly --", sizeof(line));
    UI_TextCentered(line, 316, C_WHITE, Layout_TextW(line, 2) <= 208 ? 2 : 1);
    if (!shown.monthly.resetsAt || !now) {
      strlcpy(tail, "--", sizeof(tail));
    } else {
      const uint64_t seconds = shown.monthly.resetsAt > now
          ? static_cast<uint64_t>(shown.monthly.resetsAt - now) : 0;
      const uint64_t days = (seconds + 86399) / 86400;
      snprintf(tail, sizeof(tail), "%llu %s",
               static_cast<unsigned long long>(days), days == 1 ? "day" : "days");
    }
    snprintf(line, sizeof(line), "Resets in %s", tail);
    UI_TextCentered(line, 334, SECONDARY, 1);
  } else if (!claude) {
    if (shown.resets >= 0)
      snprintf(line, sizeof(line), "%d banked reset%s", shown.resets, shown.resets == 1 ? "" : "s");
    else
      strlcpy(line, "Banked resets: --", sizeof(line));
    UI_TextCentered(line, 322, C_WHITE, Layout_TextW(line, 2) <= 202 ? 2 : 1);
  }

  const char* status = nullptr;
  const bool lastFailed = state && state->lastFailed;
  const int lastHttpStatus = state ? state->lastHttpStatus : 0;
  const unsigned long lastGood = state ? state->lastGood : 0;
  if (provider == 0xFF) {
    status = "No AI Usage provider enabled";
  } else if (provider == USAGE_PROVIDER_OPENCODE_GO) {
    if (!*key) status = "Set API key in AI Usage tab";
    else if (WiFi.status() != WL_CONNECTED) status = current ? "Stale AI Usage data" : "Waiting for WiFi";
    else if (lastHttpStatus == 401) status = "OpenCode Go API key rejected";
    else if (lastHttpStatus == 403) status = "OpenCode Go key needs a Go plan";
    else if (lastHttpStatus == 429) status = "OpenCode Go rate limited";
    else if (!current) status = lastFailed ? "AI Usage source unavailable" : "Loading AI Usage";
    else if (lastFailed || shown.stale || millis() - lastGood > 2 * POLL_MS) status = "Stale AI Usage data";
  } else {
    if (!*url) status = "Set feed URL in AI Usage tab";
    else if (WiFi.status() != WL_CONNECTED) status = current ? "Stale AI Usage data" : "Waiting for WiFi";
    else if (!current) status = lastFailed ? "AI Usage bridge unavailable" : "Loading AI Usage";
    else if (lastFailed || shown.stale || millis() - lastGood > 2 * POLL_MS) status = "Stale AI Usage data";
  }
  if (!status && !now) status = "Waiting for clock";
  if (status) UI_TextCentered(status, 349, C_YELLOW, 1);
}
