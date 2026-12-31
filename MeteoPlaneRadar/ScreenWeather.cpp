// =============================================================================
//  MeteoPlaneRadar
//  RainViewer precipitation radar with a round display and animated frames.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "ScreenWeather.h"
#include "Settings.h"
#include "Config.h"
#include "UI.h"
#include "Layout.h"
#include "Lang.h"
#include "Status.h"
#include "RainViewer.h"
#include "Canvas16.h"
#include "EuBorder.h"

#include <WiFi.h>
#include <array>
#include <utility>
#include <math.h>
#include <string.h>

// --- Round-display geometry ---
static const int CX     = LCD_WIDTH  / 2;   // 240
static const int CY     = LCD_HEIGHT / 2;   // 240
static const int DISP_R = LCD_WIDTH  / 2 - 2;  // 238 - pixels beyond this are masked off

// Half of each visible row, indexed by its distance from the centre.
static constexpr auto DISC_HALF_WIDTH = [] {
  std::array<uint16_t, DISP_R + 1> widths{};
  int half = DISP_R;
  for (int dy = 0; dy <= DISP_R; ++dy) {
    while (half * half + dy * dy > DISP_R * DISP_R) --half;
    widths[dy] = half;
  }
  return widths;
}();

// Ranges (radius in km, mapped onto the display height).
static const float RANGES_KM[] = METEO_RANGES_KM;
static const int   RANGE_COUNT = sizeof(RANGES_KM) / sizeof(RANGES_KM[0]);
static int s_rangeIdx = 1;
static float currentRange() { return RANGES_KM[s_rangeIdx]; }

static bool s_loading = false;
static bool s_lastFail = false;

// Animation state.
static int  s_curFrame = 0;
static bool s_gap = false;
static bool s_paused = false;
static unsigned long s_lastStep = 0, s_gapStart = 0, s_lastFetch = 0;

static constexpr int FRAME_CONTROL_W = 248;
static constexpr int FRAME_CONTROL_X = CX - FRAME_CONTROL_W / 2;
static constexpr int FRAME_CONTROL_H = LY_NOTE - LY_SUB;

static int clampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static bool isWholeItaly() { return currentRange() <= 0.0f; }

// RainViewer frames already have display dimensions. Copy each visible span.
static void blitRainViewer(uint16_t* dst, const uint16_t* pixels) {
  if (!pixels) return;
  // RainViewer omits the two rows that only touch the circle at one pixel.
  for (int y = CY - DISP_R + 1; y < CY + DISP_R; ++y) {
    const int half = DISC_HALF_WIDTH[abs(y - CY)];
    const size_t start = (size_t)y * LCD_WIDTH + CX - half;
    memcpy(dst + start, pixels + start, (2 * half + 1) * sizeof(uint16_t));
  }
}

// -----------------------------------------------------------------------------
//  Overlays (round layout).
// -----------------------------------------------------------------------------
static void drawOverlay() {
  // Crosshair on the user's position - PROJECTED, not simply the middle of the
  // screen. With the "whole country" view the user is off-centre by definition,
  // and even a circular range can end up off-centre once the crop runs past the
  // edge of the image. Drawing it in the middle regardless is what made the
  // marker point at the wrong place.
  {
    int px, py;
    RainViewer_Project(Settings_Lat(), Settings_Lon(), &px, &py);
    long ddx = px - CX, ddy = py - CY;
    if (ddx * ddx + ddy * ddy <= (long)(DISP_R - 10) * (DISP_R - 10)) {
      gfx->drawFastHLine(px - 8, py, 16, C_WHITE);
      gfx->drawFastVLine(px, py - 8, 16, C_WHITE);
    }
  }

  // Precipitation-intensity legend - dBZ / mm/h, on the left and vertically
  // centred so it stays inside the circle. Can be turned off in the web UI:
  // it covers a chunk of the map, and once you know the scale it is just in
  // the way. The band it reserves in the layout goes with it (see
  // ScreenWeather_Draw), so the city labels may then use that space.
  //
  if (Settings_MeteoLegend()) {
    // RainViewer Universal Blue, with mm/h from the Marshall-Palmer conversion.
    // #ffaaff  #c10000  #ff4400  #ffaa00  #005588  #00a3e0
    static const uint16_t COL_RV[6]   = { 0xFD5F, 0xC000, 0xFA20, 0xFD40, 0x02B1, 0x051C };
    static const char*    LBL_RV[6]   = { ">55 / >100", "50 / 49", "45 / 24",
                                          "40 / 12", "30 / 2.7", "20 / 0.7" };

    const int lx = 30, ly = 142, boxW = 96, boxH = 22 + 6 * 13 + 2;
    gfx->fillRect(lx - 2, ly - 2, boxW, boxH, C_BLACK);   // readability backing
    gfx->setTextSize(1);
    gfx->setTextColor(C_CYAN);
    gfx->setCursor(lx, ly); gfx->print("RainViewer");
    gfx->setTextColor(C_GRAY);
    gfx->setCursor(lx, ly + 10); gfx->print("dBZ / mm/h");
    for (int i = 0; i < 6; i++) {
      int ry = ly + 22 + i * 13;
      gfx->fillRect(lx, ry, 9, 9, COL_RV[i]);
      gfx->drawRect(lx, ry, 9, 9, C_DKGRAY);
      gfx->setTextColor(C_WHITE);
      gfx->setCursor(lx + 13, ry + 1); gfx->print(LBL_RV[i]);
    }
  }

  // Clock + outside temperature, directly under the screen-selector dots.
  UI_DrawStatusLine(LY_STATUS);

  // The frame dots and time label share a tap target with the play/pause hint.
  {
    const int n = RainViewer_Count();
    const int frame = clampI(s_curFrame, 0, n - 1);
    const int minAgo = RainViewer_MinutesAgo(frame);
    const String hhmm = RainViewer_TimeText(frame);
    const char* action = s_paused ? "Resume / swipe" : "Pause";
    char lbl[48];
    if (minAgo <= 0) snprintf(lbl, sizeof(lbl), "%s %s  |  %s", T(S_NOW), hhmm.c_str(), action);
    else             snprintf(lbl, sizeof(lbl), "-%d %s %s  |  %s", minAgo, T(S_MIN), hhmm.c_str(), action);
    gfx->fillRoundRect(FRAME_CONTROL_X, LY_SUB, FRAME_CONTROL_W, FRAME_CONTROL_H, 6, C_BLACK);
    gfx->drawRoundRect(FRAME_CONTROL_X, LY_SUB, FRAME_CONTROL_W, FRAME_CONTROL_H, 6, C_CYAN);
    int gap = 16, totalW = (n - 1) * gap, sx0 = CX - totalW / 2, dy = LY_SUB + 10;
    for (int i = 0; i < n; i++) {
      int x = sx0 + i * gap;
      if (i == frame) gfx->fillCircle(x, dy, 4, C_YELLOW);
      else                 gfx->drawCircle(x, dy, 4, C_GRAY);
    }
    UI_TextCenteredIn(lbl, 0, LCD_WIDTH, LY_LEGEND, C_CYAN, 1);

    // Small note under the frame indicator: a refresh in progress, or the fact
    // that the last one failed and what you are looking at is the older data.
    const char* note = s_loading  ? T(S_LOADING_NEWER)
                     : s_lastFail ? T(S_OLD_DATA)
                                  : nullptr;
    if (note) {
      gfx->fillRect(CX - 160, LY_NOTE, 320, 10, C_BLACK);
      UI_TextCenteredIn(note, 0, LCD_WIDTH, LY_NOTE, C_YELLOW, 1);
    }
  }

  // Range + indicator dots (bottom centre) with a backing.
  char rbuf[16];
  if (isWholeItaly())  snprintf(rbuf, sizeof(rbuf), "%s", T(S_WHOLE_ITALY));
  else                 snprintf(rbuf, sizeof(rbuf), "%.0f %s", RainViewer_EffectiveRadiusKm(), T(S_KM));
  gfx->fillRect(CX - 56, LY_RANGE - 4, 112, 24, C_BLACK);
  UI_TextCenteredIn(rbuf, 0, LCD_WIDTH, LY_RANGE, C_YELLOW, 2);
  int dotGap = 16, dotY = LY_RANGE_DOTS, totalW = (RANGE_COUNT - 1) * dotGap;
  int startX = CX - totalW / 2;
  for (int i = 0; i < RANGE_COUNT; i++) {
    int x = startX + i * dotGap;
    if (i == s_rangeIdx) gfx->fillCircle(x, dotY, 3, C_YELLOW);
    else                 gfx->drawCircle(x, dotY, 3, C_GRAY);
  }
}

void ScreenWeather_RangeText(char* out, size_t cap) {
  if (!out || !cap) return;
  if (isWholeItaly()) snprintf(out, cap, "%s", T(S_WHOLE_ITALY));
  else                snprintf(out, cap, "%.0f %s", RainViewer_EffectiveRadiusKm(), T(S_KM));
}

void ScreenWeather_Enter() {
  const uint8_t saved = Settings_MeteoRange();
  s_rangeIdx = saved < RANGE_COUNT ? saved : 1;
  s_lastStep = millis();
  s_gap = false;
  s_paused = false;
  s_curFrame = 0;
}

bool ScreenWeather_HandleTap(int x, int y) {
  if (x < FRAME_CONTROL_X || x >= FRAME_CONTROL_X + FRAME_CONTROL_W ||
      y < LY_SUB || y >= LY_SUB + FRAME_CONTROL_H || RainViewer_Count() == 0) return false;
  s_paused = !s_paused;
  s_gap = false;
  s_lastStep = millis();
  return true;
}

void ScreenWeather_Swipe(int dir) {
  if (!dir) return;
  if (!s_paused) {
    ScreenWeather_ChangeRange(dir);
    return;
  }
  const int count = RainViewer_Count();
  if (count > 0) s_curFrame = clampI(s_curFrame + (dir > 0 ? 1 : -1), 0, count - 1);
}

void ScreenWeather_ChangeRange(int dir) {
  s_rangeIdx = (s_rangeIdx + dir + RANGE_COUNT) % RANGE_COUNT;
  Settings_SetMeteoRange(s_rangeIdx);   // remember across restarts (debounced)
  s_curFrame = 0;
  s_gap = false;
}

// RainViewer fetches incrementally - one tile per call - so the loop stays
// responsive and the newest frame appears within a couple of seconds instead of
// after the whole animation has downloaded.
static bool tickRainViewer() {
  unsigned long now = millis();
  float rng = currentRange();

  RainViewer_Begin(Settings_Lat(), Settings_Lon(), rng, RV_ANIM_MAX);

  if (RainViewer_Busy()) {
    const bool started = !s_loading;
    s_loading = true;
    return RainViewer_Step() || started;
  }
  if (s_loading || (RainViewer_Failed() && !s_lastFail)) {
    s_loading = false;
    s_lastFail = RainViewer_Failed() || RainViewer_Count() == 0;
    s_lastFetch = now;
    if (!s_paused) s_curFrame = 0;
    s_gap = false;
    s_lastStep = now;
    Status_Set(ST_RADAR, s_lastFail ? "RainViewer: error"
                                    : "RainViewer: %d frames", RainViewer_Count());
    return true;
  }

  // Nothing came back last time. RainViewer_Begin() will not re-arm on its own
  // - the view has not changed - so without this the radar stayed empty until
  // the range was changed or the device rebooted.
  if (s_lastFail && now - s_lastFetch >= RADAR_RETRY_MS && (RainViewer_Count() == 0 || s_gap)) {
    RainViewer_Refresh();
    s_loading   = true;
    s_lastFetch = now;
    return true;
  }

  const int n = RainViewer_Count();
  if (n <= 0 || s_paused) return false;

  // Refresh only during the pause at the end of a cycle, so the animation never
  // changes under itself halfway through.
  if (s_gap && !s_lastFail && (now - s_lastFetch >= 300000UL)) {
    RainViewer_Refresh();
    s_loading = true;
    return true;
  }
  if (s_gap) {
    if (now - s_gapStart >= 5000UL) { s_gap = false; s_curFrame = 0; s_lastStep = now; return true; }
    return false;
  }
  if (now - s_lastStep >= 500UL) {
    s_lastStep = now;
    s_curFrame++;
    if (s_curFrame >= n) { s_curFrame = n - 1; s_gap = true; s_gapStart = now; }
    return true;
  }
  return false;
}

bool ScreenWeather_Tick() {
  static bool wasConnected = false;
  const bool connected = WiFi.status() == WL_CONNECTED;
  const bool changed = connected != wasConnected;
  wasConnected = connected;
  return connected ? tickRainViewer() || changed : changed;
}

void ScreenWeather_Draw() {
  gfx->fillScreen(C_BLACK);
  Layout_Begin();

  // Chrome owns its lines before the map draws a single city label.
  Layout_ReserveBand(LY_DOTS - 6, 12);
  Layout_ReserveBand(LY_STATUS - 3, 22);
  Layout_ReserveBand(LY_SUB, FRAME_CONTROL_H);
  Layout_ReserveBand(LY_NOTE - 2, 12);       // loading / stale note
  Layout_ReserveBand(LY_RANGE - 4, 24);
  Layout_ReserveBand(LY_RANGE_DOTS - 6, 12);
  // The precipitation legend down the left-hand side. Not reserved when it is
  // switched off - otherwise turning it off would free the pixels but still
  // push the map labels away from them.
  if (Settings_MeteoLegend()) Layout_Reserve(28, 140, 100, 22 + 6 * 13 + 6);

  const int have = RainViewer_Count();
  if (have == 0) {
    // Nothing to show yet - the very first load, or every attempt so far has
    // failed. Once there is a frame we never come back here.
    UI_TextCentered(T(S_METEORADAR), LCD_HEIGHT / 2 - 20, C_WHITE, 2);
    const char* msg = WiFi.status() != WL_CONNECTED ? T(S_WIFI_WAIT)
                    : s_lastFail && !s_loading ? T(S_ERROR) : T(S_LOADING);
    UI_TextCentered(msg, LCD_HEIGHT / 2 + 6, C_YELLOW, 2);
    return;
  }

  int f = clampI(s_curFrame, 0, have - 1);
  uint16_t* dst = static_cast<Canvas16*>(gfx)->getFramebuffer();
  if (dst) blitRainViewer(dst, RainViewer_Frame(f));

  // Same map data as the aircraft radar: European outlines and cities, drawn
  // through this screen's projection. The weather screen used to have its own
  // Czech-only outline, which was both redundant (the European set contains the
  // Czech border at the same fidelity) and misleading - at the widest range the
  // country hung in an empty void with no neighbours around it.
  //
  // EuBorder culls against a lat/lon window, so hand it the crop converted back
  // into degrees, with a small margin for lines that only clip the edge.
  {
    float lat0, lat1, lon0, lon1;
    RainViewer_Window(&lat0, &lat1, &lon0, &lon1);
    float mLat = (lat1 - lat0) * 0.1f, mLon = (lon1 - lon0) * 0.1f;
    lat0 -= mLat; lat1 += mLat; lon0 -= mLon; lon1 += mLon;

    EuBorder_Draw(RainViewer_Project, C_GRAY, lat0, lat1, lon0, lon1);
    // Teal, because the blue used on the aircraft radar would pass for rain.
    if (Settings_MeteoLakes())
      EuBorder_DrawLakes(RainViewer_Project, 0x2CCF, lat0, lat1, lon0, lon1);

    // Fewer places as the view widens, otherwise the map turns into a wall of
    // labels. Go by the range asked for: the effective one is slightly larger.
    const float asked = currentRange();
    const uint8_t cityTier = isWholeItaly() ? 1 : asked <= 50.0f ? 3 : 2;
    // Cities claim their space first: on this screen they matter more.
    if (Settings_MeteoCityNames())
      EuBorder_DrawCities(RainViewer_Project, CX, CY, DISP_R, C_WHITE, C_CYAN,
                          true, cityTier, lat0, lat1, lon0, lon1);
    // Smaller airports appear as the view narrows; all of Italy has no room.
    if (Settings_MeteoAirports() && !isWholeItaly()) {
      EuBorder_DrawAirports(RainViewer_Project, CX, CY, DISP_R,
                            asked <= 25.0f ? 3 : asked <= 100.0f ? 2 : 1,
                            (Settings_PlaneMapFlags() & PLANE_MAP_IATA) != 0,
                            asked <= 25.0f, lat0, lat1, lon0, lon1);
    }
  }

  // Thin ring marking the edge of the round display.
  gfx->drawCircle(CX, CY, DISP_R, C_DKGRAY);

  drawOverlay();
}
