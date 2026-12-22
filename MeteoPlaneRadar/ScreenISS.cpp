#include "ScreenISS.h"
#include "ISSData.h"
#include "ISSDiagram.h"
#include "Layout.h"
#include "Outside.h"
#include "UI.h"
#include "ISSWorldLandData.h"
#include <WiFi.h>
#include <algorithm>
#include <math.h>

bool ScreenISS_Tick() {
  ISSData_Tick();
  static unsigned long lastDraw = 0;
  const unsigned long now = millis();
  if (now - lastDraw < 1000) return false;
  lastDraw = now;
  return true;
}

// Palette mirrors the airplane radar screen: dark gray map, gray past /
// white future track, cyan-framed badge on black.
static constexpr uint16_t LAND = C_DKGRAY;
static constexpr uint16_t PAST_TRACK = C_GRAY;
static constexpr uint16_t NEXT_TRACK = C_WHITE;
static constexpr int ALTITUDE_Y = 422, ALTITUDE_W = 118, ALTITUDE_H = 27;
static constexpr int ALTITUDE_X = (LCD_WIDTH - ALTITUDE_W) / 2;
static constexpr int MARKER_RADIUS = 9;

static void drawAltitude(const ISSPosition& position, int markerX, int markerY) {
  const int nearestX = std::min(std::max(markerX, ALTITUDE_X), ALTITUDE_X + ALTITUDE_W - 1);
  const int nearestY = std::min(std::max(markerY, ALTITUDE_Y), ALTITUDE_Y + ALTITUDE_H - 1);
  const int dx = markerX - nearestX, dy = markerY - nearestY;
  if (dx * dx + dy * dy <= MARKER_RADIUS * MARKER_RADIUS) return;

  char text[24];
  snprintf(text, sizeof(text), "%.0f km", position.altitudeKm);
  gfx->fillRoundRect(ALTITUDE_X, ALTITUDE_Y, ALTITUDE_W, ALTITUDE_H, 8, C_DKGRAY);
  gfx->drawRoundRect(ALTITUDE_X, ALTITUDE_Y, ALTITUDE_W, ALTITUDE_H, 8, C_CYAN);
  UI_TextCentered(text, ALTITUDE_Y + 6, C_WHITE, 2);
}

static void project(double lat, double lon, int& x, int& y) {
  constexpr int center = LCD_WIDTH / 2;
  const double mapY = ISS_MAP_TOP + (90 - lat) * (ISS_MAP_HEIGHT - 1) / 180;
  const double dy = mapY - LCD_HEIGHT / 2;
  const double half = fmin(ISS_MAP_MAX_HALF, sqrt(ISS_MAP_RADIUS * ISS_MAP_RADIUS - dy * dy));
  x = center + lround(lon * half / 180);
  y = lround(mapY);
}

static void drawMap() {
  for (int row = 0; row < ISS_MAP_HEIGHT; ++row) {
    for (uint16_t i = ISS_LAND_ROW[row]; i < ISS_LAND_ROW[row + 1]; ++i) {
      const auto& span = ISS_LAND_SPANS[i];
      gfx->drawFastHLine(span[0], ISS_MAP_TOP + row, span[1] - span[0] + 1, LAND);
    }
  }
}

static constexpr int TRACK_HALF_SECONDS = 45 * 60;
static constexpr int TRACK_STEP_SECONDS = 30;
static constexpr int TRACK_POINTS = 2 * TRACK_HALF_SECONDS / TRACK_STEP_SECONDS + 1;
struct TrackPoint { int16_t x, y; };
static TrackPoint s_track[TRACK_POINTS];

static void projectTrack(time_t utc, bool backup) {
  for (int i = 0; i < TRACK_POINTS; ++i) {
    ISSPosition point;
    int x = -1, y = 0;
    const auto sample = utc - TRACK_HALF_SECONDS + i * TRACK_STEP_SECONDS;
    if (ISSData_Position(sample, point, backup))
      project(point.latitude, point.longitude, x, y);
    s_track[i] = {static_cast<int16_t>(x), static_cast<int16_t>(y)};
  }
}

static void drawTrack() {
  for (int i = 1; i < TRACK_POINTS; ++i) {
    const auto& a = s_track[i - 1];
    const auto& b = s_track[i];
    // Skip unavailable samples and break at the map seam.
    if (a.x >= 0 && b.x >= 0 && abs(b.x - a.x) < ISS_MAP_MAX_HALF)
      gfx->drawLine(a.x, a.y, b.x, b.y, i <= TRACK_POINTS / 2 ? PAST_TRACK : NEXT_TRACK);
  }
}

void ScreenISS_Draw() {
  Layout_Begin();
  gfx->fillScreen(C_BLACK);
  UI_DrawStatusLine(LY_STATUS);
  ISSDiagram_Draw();
  drawMap();

  // UI redraws can still update the clock and docking status between fixes.
  static ISSPosition current;
  static time_t sampledUtc;
  static unsigned long sampledAt;
  static uint32_t sampledRevision;
  static bool backup, positionValid;
  const unsigned long now = millis();
  const time_t utc = time(nullptr);
  const uint32_t revision = ISSData_Revision();
  if (revision != sampledRevision ||
      (positionValid ? now - sampledAt >= ISS_POSITION_REFRESH_MS : utc != sampledUtc)) {
    sampledUtc = utc;
    sampledAt = now;
    sampledRevision = revision;
    backup = !ISSData_Position(utc, current, false);
    positionValid = !backup || ISSData_Position(utc, current, true);
    if (positionValid) projectTrack(utc, backup);
  }
  if (positionValid) {
    drawTrack();
    int x, y;
    project(current.latitude, current.longitude, x, y);
    gfx->fillCircle(x, y, MARKER_RADIUS, C_DKGRAY);
    gfx->fillCircle(x, y, 6, NEXT_TRACK);
    gfx->fillCircle(x, y, 4, C_WHITE);

    drawAltitude(current, x, y);
    if (backup) UI_TextCentered("Backup position", ALTITUDE_Y + 29, C_YELLOW, 1);
    return;
  }
  const char* status = ISSData_PositionStatus();
  if (WiFi.status() != WL_CONNECTED) status = "Waiting for WiFi";
  else if (!Outside_TimeValid()) status = "Waiting for clock";
  UI_TextCentered(status, 451, C_YELLOW, 1);
}
