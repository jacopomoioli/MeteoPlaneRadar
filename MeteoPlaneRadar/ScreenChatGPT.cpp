#include "ScreenChatGPT.h"
#include "Buzzer.h"
#include "FeedJobs.h"
#include "Layout.h"
#include "Net.h"
#include "Outside.h"
#include "Settings.h"
#include "UI.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include <math.h>

namespace {

constexpr unsigned long POLL_MS = 60000;
constexpr unsigned long RETRY_MS = 15000;
constexpr int CX = LCD_WIDTH / 2;
constexpr int CY = 250;
constexpr int RING_WIDTH = 27;
constexpr uint16_t TRACK = 0x2105;
constexpr uint16_t WEEK_GREEN = 0x1E6F;
constexpr uint16_t FIVE_GREEN = 0x4EEB;
constexpr uint16_t AMBER = 0xFE46;
constexpr uint16_t QUOTA_RED = 0xF9A7;
constexpr uint16_t SECONDARY = 0xBDF7;

struct QuotaWindow {
  float remaining = -1;
  time_t resetsAt = 0;
};

struct QuotaSnapshot {
  QuotaWindow fiveHours;
  QuotaWindow weekly;
  int resets = -1;
  bool stale = false;
};

FeedJob job;
char activeUrl[CHATGPT_QUOTA_URL_MAX + 1];
char requestUrl[CHATGPT_QUOTA_URL_MAX + 1];
QuotaSnapshot result, snapshot;
QuotaWindow lastFreshFiveHours;
bool resultReady, haveSnapshot, lastFailed, redraw;
unsigned long lastAttempt, lastGood, lastDraw;

void fetchQuota() {
  result = {};
  resultReady = false;
  String body;
  if (!Net_GetString(requestUrl, body, "ChatGPT quota",
                     strncmp(requestUrl, "https://", 8) == 0)) return;

  JsonDocument doc;
  if (body.length() > 2048 || deserializeJson(doc, body)) return;
  const JsonArrayConst windows = doc["windows"].as<JsonArrayConst>();
  if (windows.isNull()) return;

  for (JsonObjectConst row : windows) {
    const int duration = row["windowDurationMins"] | 0;
    QuotaWindow* window = nullptr;
    if (duration == 300) window = &result.fiveHours;
    else if (duration == 10080) window = &result.weekly;
    if (!window || !row["usedPercent"].is<float>()) continue;
    const float used = row["usedPercent"].as<float>();
    if (!(used >= 0 && used <= 100)) continue;
    window->remaining = 100 - used;
    const time_t reset = row["resetsAt"].as<int64_t>();
    window->resetsAt = reset > 0 ? reset : 0;
  }
  if (doc["availableResetCount"].is<int>()) {
    const int count = doc["availableResetCount"].as<int>();
    if (count >= 0) result.resets = count;
  }
  result.stale = doc["stale"] | false;
  resultReady = result.fiveHours.remaining >= 0 || result.weekly.remaining >= 0 || result.resets >= 0;
}

void publishQuota() {
  if (strcmp(requestUrl, Settings_ChatGPTQuotaUrl()) != 0) return;
  lastFailed = !resultReady;
  if (resultReady) {
    const QuotaWindow& window = result.fiveHours;
    if (!result.stale && window.remaining >= 0) {
      if (lastFreshFiveHours.remaining >= 0) {
        const time_t previousReset = lastFreshFiveHours.resetsAt;
        const bool regainedQuota = window.remaining > lastFreshFiveHours.remaining;
        const bool expired = previousReset && Outside_TimeValid() && time(nullptr) >= previousReset;
        const bool newWindow = previousReset && window.resetsAt > previousReset &&
                               (expired || regainedQuota);
        const bool clearedWindow = expired && !window.resetsAt &&
                                   window.remaining == 100 && regainedQuota;
        if ((newWindow || clearedWindow) && Settings_BuzzerQuotaReset())
          Buzzer_Request(BuzzerSound::QuotaReset);
        if (window.remaining == 0 && lastFreshFiveHours.remaining > 0 && Settings_BuzzerQuotaEmpty())
          Buzzer_Request(BuzzerSound::QuotaEmpty);
      }
      lastFreshFiveHours = window;
    }
    snapshot = result;
    haveSnapshot = true;
    lastGood = millis();
  }
  redraw = true;
}

uint16_t ringColor(float remaining, uint16_t green) {
  // Keep the band green with ample quota, then move through amber to red.
  if (remaining >= 60) return green;
  if (remaining >= 20) return UI_Blend565(green, AMBER, lroundf((60 - remaining) * 15 / 40));
  return UI_Blend565(AMBER, QUOTA_RED, lroundf((20 - remaining) * 15 / 20));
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

void drawRing(int radius, const QuotaWindow& window, const char* label, uint16_t green) {
  const int inner = radius - RING_WIDTH;
  const float remaining = window.remaining;
  const bool full = remaining >= 100;
  const uint16_t color = ringColor(remaining < 0 ? 0 : remaining, green);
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
  const char* url = Settings_ChatGPTQuotaUrl();
  if (strcmp(activeUrl, url) != 0) {
    strcpy(activeUrl, url);
    snapshot = {};
    lastFreshFiveHours = {};
    haveSnapshot = lastFailed = false;
    lastAttempt = now - POLL_MS;
    redraw = true;
  }
  const unsigned long interval = lastFailed ? RETRY_MS : POLL_MS;
  if (*url && !job.busy() && now - lastAttempt >= interval && WiFi.status() == WL_CONNECTED) {
    strcpy(requestUrl, url);
    if (job.submit(fetchQuota, publishQuota)) lastAttempt = now;
  }
  if (!redraw && now - lastDraw < 1000) return false;
  lastDraw = now;
  redraw = false;
  return true;
}

void ScreenChatGPT_Draw() {
  Layout_Begin();
  gfx->fillScreen(C_BLACK);
  UI_DrawStatusLine(LY_STATUS);
  const char* url = Settings_ChatGPTQuotaUrl();
  const bool current = *url && strcmp(activeUrl, url) == 0 && haveSnapshot;
  const QuotaSnapshot shown = current ? snapshot : QuotaSnapshot{};
  drawRing(194, shown.weekly, "Weekly", WEEK_GREEN);
  drawRing(161, shown.fiveHours, "5 Hours", FIVE_GREEN);

  const time_t now = Outside_TimeValid() ? time(nullptr) : 0;
  char line[32];
  UI_TextCentered("ChatGPT Usage", 144, C_WHITE, 2);
  formatCountdown(shown.fiveHours, now, line, sizeof(line));
  UI_TextCentered(line, 179, C_WHITE, Layout_TextW(line, 5) <= 232 ? 5 : 3);
  UI_TextCentered("Until 5-hour reset", 223, SECONDARY, 2);
  gfx->drawFastHLine(CX - 81, 249, 162, TRACK);
  formatCountdown(shown.weekly, now, line, sizeof(line));
  UI_TextCentered(line, 261, C_WHITE, 3);
  UI_TextCentered("Until weekly reset", 287, SECONDARY, 2);
  gfx->drawFastHLine(CX - 81, 312, 162, TRACK);
  if (shown.resets >= 0)
    snprintf(line, sizeof(line), "%d banked reset%s", shown.resets, shown.resets == 1 ? "" : "s");
  else
    strlcpy(line, "Banked resets: --", sizeof(line));
  UI_TextCentered(line, 322, C_WHITE, Layout_TextW(line, 2) <= 202 ? 2 : 1);

  const char* status = nullptr;
  if (!*url) status = "Set the quota URL in the ChatGPT tab";
  else if (WiFi.status() != WL_CONNECTED) status = current ? "Stale quota data" : "Waiting for WiFi";
  else if (!current) status = lastFailed ? "Quota bridge unavailable" : "Loading quota";
  else if (lastFailed || shown.stale || millis() - lastGood > 2 * POLL_MS) status = "Stale quota data";
  else if (!now) status = "Waiting for clock";
  if (status) UI_TextCentered(status, 349, C_YELLOW, 1);
}
