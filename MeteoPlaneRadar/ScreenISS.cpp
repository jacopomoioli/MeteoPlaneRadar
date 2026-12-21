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

static void drawTrack(double now, bool backup) {
  int lastX = -1, lastY = 0;
  for (int seconds = -45 * 60; seconds <= 45 * 60; seconds += 30) {
    ISSPosition point;
    if (!ISSData_Position(now + seconds, point, backup)) {
      lastX = -1;
      continue;
    }
    int x, y;
    project(point.latitude, point.longitude, x, y);
    // Break the line at the map seam rather than connecting the two edges.
    if (lastX >= 0 && abs(x - lastX) < ISS_MAP_MAX_HALF)
      gfx->drawLine(lastX, lastY, x, y, seconds <= 0 ? PAST_TRACK : NEXT_TRACK);
    lastX = x;
    lastY = y;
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
  static bool backup, positionValid;
  const unsigned long now = millis();
  if (!positionValid || now - sampledAt >= ISS_POSITION_REFRESH_MS) {
    sampledUtc = time(nullptr);
    sampledAt = now;
    backup = ISSData_UsingBackup();
    positionValid = ISSData_Position(sampledUtc, current, backup);
  }
  if (positionValid) {
    drawTrack(sampledUtc, backup);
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
