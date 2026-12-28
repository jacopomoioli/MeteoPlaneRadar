#include "ScreenISS.h"
#include "ISSData.h"
#include "ISSDiagram.h"
#include "Layout.h"
#include "Outside.h"
#include "Settings.h"
#include "SmoothDraw.h"
#include "UI.h"
#include "ISSWorldLandData.h"
#include <WiFi.h>
#include <algorithm>
#include <initializer_list>
#include <math.h>

bool ScreenISS_Tick() {
  ISSData_Tick();
  static unsigned long lastDraw = 0;
  const unsigned long now = millis();
  if (now - lastDraw < 1000) return false;
  lastDraw = now;
  return true;
}

// Quiet blue-gray map, so the track and the two markers stand out. The track is
// gray behind the station and white ahead, fading out at both ends.
static constexpr uint16_t LAND = 0x2989;
static constexpr uint16_t CONTROL = 0x3A09;
static constexpr uint16_t PAST_TRACK = C_GRAY;
static constexpr uint16_t NEXT_TRACK = C_WHITE;
static constexpr uint16_t USER_GREEN = 0x4EEB;
static constexpr int ALTITUDE_Y = 422, ALTITUDE_W = 96, ALTITUDE_H = 26;
static constexpr int ALTITUDE_X = (LCD_WIDTH - ALTITUDE_W) / 2;
static constexpr int MARKER_RADIUS = 9;
static constexpr int USER_MARKER_RADIUS = 7;
static constexpr int CENTER_X = LCD_WIDTH / 2;
static constexpr int EXPANDED_TOP = 108, EXPANDED_BOTTOM = 404, EXPANDED_HALF = 212;
static constexpr int BACK_BUTTON_W = 192, BACK_BUTTON_H = 44, BACK_BUTTON_Y = 56;
static constexpr int BACK_BUTTON_X = CENTER_X - BACK_BUTTON_W / 2;
static constexpr int EXPAND_X = 29, EXPAND_Y = ISS_MAP_TOP, EXPAND_W = 34, EXPAND_H = 36;
static constexpr int EXPAND_TAP_PAD = 4;
static bool s_mapExpanded = false;

void ScreenISS_Enter() {
  s_mapExpanded = false;
}

static double mapHalfWidth(double y, int maxHalf) {
  const double dy = y - LCD_HEIGHT / 2;
  return fmin(maxHalf, sqrt(ISS_MAP_RADIUS * ISS_MAP_RADIUS - dy * dy));
}

bool ScreenISS_HandleTap(int x, int y) {
  const bool onButton = s_mapExpanded
    ? x >= BACK_BUTTON_X && x < BACK_BUTTON_X + BACK_BUTTON_W &&
      y >= BACK_BUTTON_Y && y < BACK_BUTTON_Y + BACK_BUTTON_H
    : x >= EXPAND_X - EXPAND_TAP_PAD && x < EXPAND_X + EXPAND_W + EXPAND_TAP_PAD &&
      y >= EXPAND_Y - EXPAND_TAP_PAD && y < EXPAND_Y + EXPAND_H + EXPAND_TAP_PAD;
  const int top = s_mapExpanded ? EXPANDED_TOP : ISS_MAP_TOP;
  const int bottom = s_mapExpanded ? EXPANDED_BOTTOM : ALTITUDE_Y - 1;
  const int half = s_mapExpanded ? EXPANDED_HALF : ISS_MAP_MAX_HALF;
  const bool onMap = y >= top && y <= bottom && abs(x - CENTER_X) <= mapHalfWidth(y, half);
  if (!onButton && !onMap) return false;
  s_mapExpanded = !s_mapExpanded;
  return true;
}

// Map positions keep their fraction, so the ground track stays smooth when the
// map is enlarged.
static void project(double lat, double lon, float& x, float& y) {
  const double mapY = ISS_MAP_TOP + (90 - lat) * (ISS_MAP_HEIGHT - 1) / 180;
  x = CENTER_X + lon * mapHalfWidth(mapY, ISS_MAP_MAX_HALF) / 180;
  y = mapY;
}

// Expand around each row's centre so the land and markers still line up on
// the round display. Keep the cached ground track in overview coordinates.
static double expandedRowScale(double sourceY, double targetY) {
  return mapHalfWidth(targetY, EXPANDED_HALF) / mapHalfWidth(sourceY, ISS_MAP_MAX_HALF);
}

static int scaledX(int x, double scale) {
  return CENTER_X + lround((x - CENTER_X) * scale);
}

static void displayPoint(float& x, float& y) {
  if (!s_mapExpanded) return;
  const float targetY = EXPANDED_TOP + (y - ISS_MAP_TOP) *
                        (EXPANDED_BOTTOM - EXPANDED_TOP) / static_cast<float>(ISS_MAP_HEIGHT - 1);
  x = CENTER_X + (x - CENTER_X) * expandedRowScale(y, targetY);
  y = targetY;
}

static void drawMapButton() {
  if (s_mapExpanded) {
    constexpr char label[] = "Back to ISS";
    constexpr int textSize = 2, arrowW = 18, gap = 10;
    constexpr int centerY = BACK_BUTTON_Y + BACK_BUTTON_H / 2;
    const int textW = Layout_TextW(label, textSize);
    const int arrowX = CENTER_X - (arrowW + gap + textW) / 2;
    Smooth_Pill(BACK_BUTTON_X, BACK_BUTTON_Y, BACK_BUTTON_W, BACK_BUTTON_H, CONTROL);
    Smooth_Line(arrowX, centerY, arrowX + arrowW, centerY, 2, C_WHITE);
    Smooth_Line(arrowX, centerY, arrowX + 7, centerY - 7, 2, C_WHITE);
    Smooth_Line(arrowX, centerY, arrowX + 7, centerY + 7, 2, C_WHITE);
    UI_TextCenteredIn(label, arrowX + arrowW + gap, textW,
                      centerY - LY_CHAR_H(textSize) / 2, C_WHITE, textSize);
    return;
  }
  // Keep the control in the gutter, clear of the map and its markers.
  constexpr int x = EXPAND_X + EXPAND_W / 2, y = EXPAND_Y + EXPAND_H / 2;
  Smooth_Disc(x, y, 16, CONTROL);
  Smooth_Line(x - 5, y + 5, x + 5, y - 5, 1.6f, C_WHITE);
  for (int side : {-1, 1}) {
    const int cornerX = x + side * 6, cornerY = y - side * 6;
    Smooth_Line(cornerX - side * 6, cornerY, cornerX + side, cornerY, 1.6f, C_WHITE);
    Smooth_Line(cornerX, cornerY + side * 6, cornerX, cornerY - side, 1.6f, C_WHITE);
  }
}

// True when a circle of the given radius at (x, y) touches the altitude badge,
// i.e. the badge would cover the marker.
static bool circleHitsBadge(int x, int y, int radius) {
  const int nearestX = std::min(std::max(x, ALTITUDE_X), ALTITUDE_X + ALTITUDE_W - 1);
  const int nearestY = std::min(std::max(y, ALTITUDE_Y), ALTITUDE_Y + ALTITUDE_H - 1);
  const int dx = x - nearestX, dy = y - nearestY;
  return dx * dx + dy * dy <= radius * radius;
}

// The altitude badge gives way when a position marker sits on top of it - the
// ISS marker first, then the user's own green disc.
static void drawAltitude(const ISSPosition& position, int markerX, int markerY) {
  if (circleHitsBadge(markerX, markerY, MARKER_RADIUS)) return;
  if (Settings_HasLocation()) {
    float ux, uy;
    project(Settings_Lat(), Settings_Lon(), ux, uy);
    displayPoint(ux, uy);
    if (circleHitsBadge(ux, uy, USER_MARKER_RADIUS)) return;
  }

  char text[24];
  snprintf(text, sizeof(text), "%.0f km", position.altitudeKm);
  Smooth_Pill(ALTITUDE_X - 3, ALTITUDE_Y - 3, ALTITUDE_W + 6, ALTITUDE_H + 6, C_BLACK);
  Smooth_Pill(ALTITUDE_X, ALTITUDE_Y, ALTITUDE_W, ALTITUDE_H, CONTROL);
  UI_TextCentered(text, ALTITUDE_Y + 6, C_WHITE, 2);
}

// Green outline on the configured device location - the same position source
// the aircraft radar screen uses. Drawn before the track and the ISS marker,
// so when the two overlap the ISS wins; the black halo keeps the ring readable
// on the land.
static void drawUserMarker() {
  if (!Settings_HasLocation()) return;
  float x, y;
  project(Settings_Lat(), Settings_Lon(), x, y);
  displayPoint(x, y);
  Smooth_Disc(x, y, USER_MARKER_RADIUS + 1, C_BLACK);
  Smooth_Ring(x, y, USER_MARKER_RADIUS - 2, 2, USER_GREEN);
}

static void drawMap() {
  const int top = s_mapExpanded ? EXPANDED_TOP : ISS_MAP_TOP;
  const int bottom = s_mapExpanded ? EXPANDED_BOTTOM : ISS_MAP_TOP + ISS_MAP_HEIGHT - 1;
  for (int y = top; y <= bottom; ++y) {
    const int row = lround((y - top) * (ISS_MAP_HEIGHT - 1) / static_cast<double>(bottom - top));
    const double scale = s_mapExpanded ? expandedRowScale(ISS_MAP_TOP + row, y) : 1.0;
    for (uint16_t i = ISS_LAND_ROW[row]; i < ISS_LAND_ROW[row + 1]; ++i) {
      const auto& span = ISS_LAND_SPANS[i];
      const int left = scaledX(span[0], scale);
      const int right = scaledX(span[1], scale);
      gfx->drawFastHLine(left, y, right - left + 1, LAND);
    }
  }
}

static constexpr int TRACK_HALF_SECONDS = 45 * 60;
static constexpr int TRACK_STEP_SECONDS = 30;
static constexpr int TRACK_POINTS = 2 * TRACK_HALF_SECONDS / TRACK_STEP_SECONDS + 1;
struct TrackPoint { float x, y; };
static TrackPoint s_track[TRACK_POINTS];

static void projectTrack(time_t utc, bool backup) {
  for (int i = 0; i < TRACK_POINTS; ++i) {
    ISSPosition point;
    float x = -1, y = 0;
    const auto sample = utc - TRACK_HALF_SECONDS + i * TRACK_STEP_SECONDS;
    if (ISSData_Position(sample, point, backup))
      project(point.latitude, point.longitude, x, y);
    s_track[i] = {x, y};
  }
}

static void drawTrack() {
  for (int i = 1; i < TRACK_POINTS; ++i) {
    const auto& a = s_track[i - 1];
    const auto& b = s_track[i];
    // Skip unavailable samples and break at the map seam.
    if (a.x >= 0 && b.x >= 0 && fabsf(b.x - a.x) < ISS_MAP_MAX_HALF) {
      float ax = a.x, ay = a.y, bx = b.x, by = b.y;
      displayPoint(ax, ay);
      displayPoint(bx, by);
      // Full strength near the station, dim towards either end of the track.
      const int distance = abs(i - TRACK_POINTS / 2);
      const uint16_t color = i <= TRACK_POINTS / 2 ? PAST_TRACK : NEXT_TRACK;
      Smooth_Line(ax, ay, bx, by, 1.6f,
                  UI_Blend565(C_BLACK, color, 15 - 11 * distance / (TRACK_POINTS / 2 + 1)));
    }
  }
}

void ScreenISS_Draw() {
  Layout_Begin();
  gfx->fillScreen(C_BLACK);
  UI_DrawStatusLine(LY_STATUS);
  if (!s_mapExpanded) ISSDiagram_Draw();
  drawMap();
  drawMapButton();
  drawUserMarker();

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
    float x, y;
    project(current.latitude, current.longitude, x, y);
    displayPoint(x, y);
    Smooth_Disc(x, y, MARKER_RADIUS + 3, C_CYAN, 0.2f);
    Smooth_Disc(x, y, MARKER_RADIUS, C_CYAN, 0.35f);
    Smooth_Disc(x, y, 5, C_WHITE);

    drawAltitude(current, x, y);
    if (backup) UI_TextCentered("Backup position", ALTITUDE_Y + 29, C_YELLOW, 1);
    return;
  }
  const char* status = ISSData_PositionStatus();
  if (WiFi.status() != WL_CONNECTED) status = "Waiting for WiFi";
  else if (!Outside_TimeValid()) status = "Waiting for clock";
  UI_TextCentered(status, 451, C_YELLOW, 1);
}
