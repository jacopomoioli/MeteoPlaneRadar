// =============================================================================
//  MeteoPlaneRadar
//  Screen 1: aircraft radar + aircraft detail.
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "AAFont.h"
#include "ScreenPlanes.h"
#include "AircraftMap.h"
#include "ScreenAircraftDetail.h"
#include "ADSB.h"
#include "Airline.h"
#include "Settings.h"
#include "Config.h"
#include "Route.h"
#include "AircraftLabel.h"
#include "EuBorder.h"
#include "UI.h"
#include "Canvas16.h"
#include "Layout.h"
#include "Lang.h"
#include "Status.h"
#include "Display_ST7701.h"
#include "PlaneIcon.h"
#include "Geo.h"
#include "RadarLayout.h"
#include "RangeOutline.h"

#include <WiFi.h>
#include <algorithm>
#include <math.h>
#include <string.h>   // strncpy / strcmp for the hex-based selection

// Round panel - radar centred on the middle of the screen.
// R_RADIUS = 230 px maps the selected range onto the radar circle.
#define R_CX (LCD_WIDTH / 2)
#define R_CY (LCD_HEIGHT / 2)
#define R_RADIUS 230

static constexpr uint16_t LIGHT_MAP_INK = C_DKGRAY;
static constexpr uint16_t LIGHT_MAP_RULE = 0x73AE;  // muted slate
static constexpr uint16_t LIGHT_MAP_PAPER = 0xF7BE;

// Ranges (radius in km).
static const float RANGES_KM[] = PLANE_RANGES_KM;
static const int   RANGE_COUNT = sizeof(RANGES_KM) / sizeof(RANGES_KM[0]);
static constexpr int DEFAULT_RANGE_IDX = 1;  // 25 km
static int s_rangeIdx = DEFAULT_RANGE_IDX;
static bool s_followRange = false;

static float currentRange() { return RANGES_KM[s_rangeIdx]; }

bool ScreenPlanes_LightMap() { return AircraftMap_IsLight((int)currentRange()); }

// Base poll interval by range. Larger areas return more data and are less
// time-critical, so they are polled less often - keeps us a light user of the
// free adsb.fi API.
static unsigned long basePeriodMs() {
  const uint8_t seconds = Settings_PlanePollSec();
  if (seconds) return seconds * 1000UL;
  float r = currentRange();
  if (r <= ADSB_NEAR_KM) return ADSB_PERIOD_NEAR_MS;
  if (r <= ADSB_MID_KM)  return ADSB_PERIOD_MID_MS;
  return ADSB_PERIOD_FAR_MS;
}

static unsigned long s_lastPollAt = 0;
static bool s_pollNow = true;
static bool  s_dataOk = false;
static uint8_t s_drawnPlaneMap = 0;
static uint8_t s_drawnLabels = 0;
static bool s_drawnMetric = false;
static bool s_drawnOnlineMap = false;
static bool s_drawnRangeOutline = false;
static bool s_drawnMilitary = false;
static uint16_t s_drawnAirlineLogoScale = AIRLINE_LOGO_SCALE_DEFAULT;
static uint8_t s_drawnTrailMin = 0;
static uint8_t s_drawnDensity = 0;
static bool s_hasDrawnTrail = false;
static unsigned long s_trailDrawnAt = 0;

// Screen positions from the last draw, for tap-to-select. Parallel to the
// aircraft list, so s_planeHex[i] records which aircraft the point belongs to
// and the tap resolves to an identity rather than to a slot number.
static int  s_planeX[ADSB_MAX];
static int  s_planeY[ADSB_MAX];
static char s_planeHex[ADSB_MAX][8];
static int  s_planeN = 0;

bool ScreenPlanes_DetailOpen() { return ScreenAircraftDetail_Open(); }
bool ScreenPlanes_PhotoExpanded() { return ScreenAircraftDetail_PhotoExpanded(); }

static int savedRangeIdx() {
  const int index = Settings_PlaneRange();
  return index < RANGE_COUNT ? index : DEFAULT_RANGE_IDX;
}

static void restoreFollowRange() {
  if (!s_followRange) return;
  s_followRange = false;
  s_rangeIdx = savedRangeIdx();
  ADSB_CancelRequest();
  s_pollNow = true;
}

// Convert an aircraft's lat/lon into screen coordinates (north up).
// --- Map orientation -------------------------------------------------------
// The user picks WHICH COMPASS BEARING IS AT THE TOP of the screen, i.e. the
// direction they are looking out of the window. Everything then follows:
//
//     screen angle of bearing b  =  b - topBearing      (0 = up, clockwise)
//
// So looking east (top = 90) puts north on the left, which is exactly where it
// is in reality. Setting an "amount to turn by" instead used to need the
// opposite value (360 - bearing) and felt like the map was mirrored.
//
// We do NOT rotate the display (the canvas only supports rotation 0 and turning
// the framebuffer would break touch mapping) - the PROJECTION is rotated.
// Map features use the same project(), so they rotate with the radar. Aircraft
// icons also need their heading corrected separately.
static float s_rotSin = 0.0f, s_rotCos = 1.0f;   // cached sin/cos of the angle
static uint16_t s_topDeg = 0;                    // bearing shown at the top

static void refreshRotation() {
  uint16_t deg = Settings_TopBearing();
  if (deg == s_topDeg) return;
  s_topDeg = deg;
  float r = (float)deg * 0.0174532925f;
  s_rotSin = sinf(r);
  s_rotCos = cosf(r);
}

static void project(float lat, float lon, double clat, double clon,
                    float rangeKm, int* sx, int* sy) {
  float latr = clat * 0.0174532925f;
  float dLon = lon - clon;
  if (dLon > 180.0f) dLon -= 360.0f;
  if (dLon < -180.0f) dLon += 360.0f;
  float dxKm = dLon * 111.0f * cosf(latr);
  float dyKm = (lat - clat) * 111.0f;
  // Rotate the local east/north vector so that the chosen bearing ends up at
  // the top: with top = 90 (looking east) a target due east appears up.
  float rx = dxKm * s_rotCos - dyKm * s_rotSin;
  float ry = dxKm * s_rotSin + dyKm * s_rotCos;
  float scale = (float)R_RADIUS / rangeKm;   // px per km
  *sx = R_CX + (int)(rx * scale);
  *sy = R_CY - (int)(ry * scale);
}

// Wrapper matching the ProjectFn signature (used to draw the map via EuBorder).
// Uses the current user location and the selected range.
static void cityProject(float lat, float lon, int* sx, int* sy) {
  project(lat, lon, Settings_Lat(), Settings_Lon(), currentRange(), sx, sy);
}

// --- Altitude colour bands ---
// The colour of an aircraft encodes its barometric altitude, so a glance tells
// you whether something is on approach overhead or just transiting at cruise.
// The bands are contiguous - every altitude falls into exactly one.
//
//   < 2 km   red     approach/departure, helicopters, light aircraft
//   2-6 km   orange  climb/descent, regional traffic
//   6-10 km  yellow  lower cruise levels
//   >= 10 km blue    long-haul cruise
//
// An aircraft reporting no altitude at all (altFt == 0 and not on the ground)
// is drawn grey rather than being forced into the "low" band, which would
// otherwise paint every unknown target an alarming red.
//
// 0.8.0: both the three boundaries and the four colours are settings now. The
// defaults are the values above, so the radar looks exactly as it did until
// someone changes them.
static uint16_t altColor(float altFt, bool known) {
  if (!known) return C_GRAY;
  const float m = altFt * 0.3048f;    // feet -> metres
  for (uint8_t i = 0; i < 3; i++)
    if (m < (float)Settings_AltBandM(i)) return Settings_AltColor(i);
  return Settings_AltColor(3);
}

static void drawAirlineLogo(const AirlineLogo& logo, int sx, int sy, int markerRadius,
                            bool lightMap) {
  const int width = (logo.width * s_drawnAirlineLogoScale + 50) / 100;
  const int height = (logo.height * s_drawnAirlineLogoScale + 50) / 100;
  const int y = sy - height / 2;
  const int gap = markerRadius + 4;
  int x = sx + gap;
  if (!Layout_Claim(x - 1, y - 1, width + 2, height + 2)) {
    x = sx - gap - width;
    if (!Layout_Claim(x - 1, y - 1, width + 2, height + 2)) return;
  }
  auto* frame = static_cast<Canvas16*>(gfx)->getFramebuffer();
  if (!frame) return;
  const bool transparent = s_drawnPlaneMap & PLANE_MAP_AIRLINE_TRANSPARENT;
  const bool shadow = lightMap && transparent;
  if (lightMap && !transparent)
    gfx->drawRect(x - 1, y - 1, width + 2, height + 2, LIGHT_MAP_RULE);
  // Layout_Claim keeps the entire badge inside the drawable area.
  for (int row = 0; row < height; ++row) {
    auto* out = frame + (y + row) * LCD_WIDTH + x;
    const int sourceRow = (2 * row + 1) * logo.height / (2 * height);
    for (int col = 0; col < width; ++col) {
      const int sourceCol = (2 * col + 1) * logo.width / (2 * width);
      const int i = sourceRow * logo.width + sourceCol;
      const unsigned packed = logo.alpha[i / 2];
      const unsigned alpha = (i % 2 == 0) ? (packed >> 4) : (packed & 15);
      if (shadow && alpha) {
        // The shifted shadow lands ahead of this pixel in drawing order.
        // The original logo is composited over it, with the map still visible.
        auto& shifted = out[col + LCD_WIDTH + 1];
        shifted = UI_Blend565(shifted, C_BLACK, alpha * 2 / 3);
      }
      if (alpha || !transparent) {
        out[col] = UI_Blend565(transparent ? out[col] : C_WHITE, logo.pixels[i], alpha);
      }
    }
  }
}

// --- Filters ----------------------------------------------------------------
// Set from the web UI. The point is not to hide traffic but to make a busy sky
// readable: over an approach path the interesting aircraft is the one at 2000
// ft, and at home under an airway it is the opposite.
//
// The filter applies to DRAWING only. The aircraft stays in the list, so the
// count, the emergency scan and a watched callsign all still see it - hiding an
// emergency because of an altitude filter would be a nasty surprise.
static bool passesFilter(const Aircraft& a) {
  if (Settings_OnlyWithCallsign() && !a.callsign[0]) return false;
  const uint16_t lo = Settings_AltMinFt(), hi = Settings_AltMaxFt();
  if (lo == 0 && hi >= 60000) return true;          // filter off
  if (a.altFt <= 0) return true;                    // unknown altitude - keep it
  if (a.altFt < (float)lo || a.altFt > (float)hi) return false;
  return true;
}

// Is this the aircraft the user asked to be told about? Matched against both
// the callsign and the ICAO address, because people quote whichever they have.
static bool isWatched(const Aircraft& a) {
  return ScreenAircraftDetail_IsWatched(a);
}

void ScreenPlanes_Enter() {
  ADSB_CancelRequest();
  s_rangeIdx = savedRangeIdx();
  s_followRange = false;
  s_pollNow = true;
}

// --- Aircraft-nearby alert (0.8.0) -------------------------------------------
// The screen is brought up for a few seconds with the detail of the aircraft
// that triggered it already open. The range is picked to fit that aircraft and
// is NOT remembered - when the alert ends the user's own range comes back.
static bool s_alert = false;
static bool s_alertWindow = false;
// 0.9.8: with "open the detail" switched off the alert aircraft is only marked
// - a cyan ring on the radar and its distance in the line under the clock - so
// the map stays in view. Kept apart from the selection for that reason.
static char  s_alertHex[8] = "";
// 0.9.9: "radar first, then the detail". The radar part is a quarter of the
// whole alert, at least 5 s - but never more than half of it (a 5 s alert
// would otherwise be all radar) nor more than 15 s (it is for finding the
// aircraft, not for waiting). 0 = no detail is waiting to open.
static unsigned long s_alertDetailAt = 0;
static unsigned long alertRadarMs() {
  const unsigned long total = (unsigned long)Settings_PlaneAlertSec() * 1000UL;
  unsigned long r = total / 4;
  if (r < 5000UL)    r = 5000UL;
  if (r > total / 2) r = total / 2;
  if (r > 15000UL)   r = 15000UL;
  return r;
}

void ScreenPlanes_AlertBegin(const char* hex, float distKm, bool inWindow) {
  s_alert = true;
  s_followRange = false;
  strncpy(s_alertHex, hex ? hex : "", sizeof(s_alertHex) - 1);
  s_alertHex[sizeof(s_alertHex) - 1] = '\0';
  s_alertWindow = inWindow;
  // Smallest range that shows the aircraft with a little room to spare.
  int idx = RANGE_COUNT - 1;
  for (int i = 0; i < RANGE_COUNT; i++) {
    if (RANGES_KM[i] >= distKm * 1.15f) { idx = i; break; }
  }
  s_rangeIdx = idx;
  s_pollNow = true;
  s_alertDetailAt = 0;
  if (!(hex && *hex)) return;
  const uint8_t mode = Settings_PlaneAlertMode();
  if (mode == PA_MODE_DETAIL) ScreenAircraftDetail_Select(hex);
  else if (mode == PA_MODE_RADAR_DETAIL) {
    s_alertDetailAt = millis() + alertRadarMs();
    if (s_alertDetailAt == 0) s_alertDetailAt = 1;   // 0 means "nothing waiting"
  }
}

void ScreenPlanes_AlertEnd(bool keepDetail) {
  if (!s_alert) return;
  ADSB_CancelRequest();
  s_alert = false;
  s_alertDetailAt = 0;
  s_alertHex[0] = '\0';
  if (!keepDetail) ScreenAircraftDetail_Close("alert ended");
  s_rangeIdx = savedRangeIdx();
  s_pollNow = true;
}

static bool s_aircraftChanged = false;

static void keepFollowInRange() {
  if (s_alert || !ScreenAircraftDetail_Following()) return;
  const Aircraft* aircraft = ScreenAircraftDetail_Selected();
  if (!aircraft || s_rangeIdx >= RANGE_COUNT - 1) return;
  int wanted = s_rangeIdx;
  if (ScreenAircraftDetail_Missing()) {
    // The target may have flown out of the current query radius.
    ++wanted;
  } else {
    const double lon = Settings_Lon();
    const double planeLon = lon + remainder(aircraft->lon - lon, 360.0);
    float distance;
    Geo_DistBearing(Settings_Lat(), lon, aircraft->lat, planeLon, &distance, nullptr);
    while (wanted < RANGE_COUNT - 1 && distance > RANGES_KM[wanted] * 0.85f) ++wanted;
  }
  if (wanted == s_rangeIdx) return;
  s_rangeIdx = wanted;
  s_followRange = true;
  ADSB_CancelRequest();
  s_pollNow = true;
}

static void aircraftUpdated(bool ok) {
  s_dataOk = ok;
  s_aircraftChanged = true;
  s_lastPollAt = millis();
  s_pollNow = false;

  if (!ok) return;
  ScreenAircraftDetail_PollSucceeded();
  keepFollowInRange();
}

bool ScreenPlanes_Tick() {
  const bool outlineChanged = RangeOutline_Tick(
      Settings_PlaneRangeOutline(), Settings_Tar1090Url(), ADSB_SourceIsTar1090());
  if (Settings_OnlineMap() != s_drawnOnlineMap ||
      Settings_PlaneRangeOutline() != s_drawnRangeOutline ||
      Settings_RadarDensity() != s_drawnDensity ||
      Settings_PlaneMapFlags() != s_drawnPlaneMap ||
      Settings_GetPlaneLabels() != s_drawnLabels ||
      Settings_MetricUnits() != s_drawnMetric ||
      Settings_PlaneMilitary() != s_drawnMilitary ||
      Settings_AirlineLogoScalePct() != s_drawnAirlineLogoScale ||
      Settings_PlaneTrailMin() != s_drawnTrailMin) return true;
  bool detailChanged = ScreenAircraftDetail_Tick();
  if (!ScreenAircraftDetail_Following()) restoreFollowRange();
  const bool mapChanged = !ScreenPlanes_PhotoExpanded() && AircraftMap_Tick((int)currentRange());
  if (WiFi.status() != WL_CONNECTED) {
    return mapChanged || outlineChanged ||
           (s_hasDrawnTrail && millis() - s_trailDrawnAt >= ADSB_PERIOD_NEAR_MS) || detailChanged;
  }

  // 0.9.9: the radar part of the alert is over - open the detail. An aircraft
  // that has left the data meanwhile gets none; the radar stays to the end.
  if (s_alert && s_alertDetailAt && (long)(millis() - s_alertDetailAt) >= 0) {
    s_alertDetailAt = 0;
    if (s_alertHex[0] && ADSB_FindByHex(s_alertHex) >= 0) {
      ScreenAircraftDetail_Select(s_alertHex);
      detailChanged = true;
    }
  }

  const auto period = basePeriodMs() * (s_dataOk ? 1 : 2);
  if (s_pollNow || millis() - s_lastPollAt >= period)
    ADSB_Request(Settings_Lat(), Settings_Lon(), currentRange(), aircraftUpdated);
  const bool changed = s_aircraftChanged;
  s_aircraftChanged = false;
  return mapChanged || outlineChanged || (!ScreenPlanes_PhotoExpanded() && changed) || detailChanged;
}

static const char* radarTargetAt(int x, int y) {
  if (ADSB_DataHidden()) return nullptr;
  const char* best = nullptr;
  long bestD = 30L * 30L;
  for (int i = 0; i < s_planeN; ++i) {
    if (!s_planeHex[i][0]) continue;
    long dx = s_planeX[i] - x, dy = s_planeY[i] - y;
    long d = dx * dx + dy * dy;
    if (d < bestD) {
      bestD = d;
      best = s_planeHex[i];
    }
  }
  return best;
}

bool ScreenPlanes_HandleTap(int x, int y) {
  if (ScreenAircraftDetail_HandleTap(x, y)) {
    if (ScreenAircraftDetail_Following()) keepFollowInRange();
    else restoreFollowRange();
    return true;
  }
  const char* target = radarTargetAt(x, y);
  if (!target || ADSB_FindByHex(target) < 0) return false;
  ScreenAircraftDetail_Select(target);
  return true;
}

bool ScreenPlanes_Hold(int x, int y) {
  if (ScreenPlanes_DetailOpen() || ADSB_DataStale()) return false;
  const char* target = radarTargetAt(x, y);
  if (!target || ADSB_FindByHex(target) < 0) return false;
  ScreenAircraftDetail_Select(target, true);
  keepFollowInRange();
  return true;
}

bool ScreenPlanes_SwipeDetail(int dir) {
  if (!ScreenPlanes_DetailOpen()) return false;
  if (dir == 0 || ScreenPlanes_PhotoExpanded() || ADSB_DataHidden()) return true;

  // Use only visible targets. ICAO order is stable when a feed polls and
  // reorders aircraft or two positions move past one another.
  const char* selected = ScreenAircraftDetail_SelectedHex();
  const char* adjacent = nullptr;
  const char* wrap = nullptr;
  const auto comesBefore = [dir](const char* a, const char* b) {
    return dir > 0 ? strcmp(a, b) < 0 : strcmp(a, b) > 0;
  };
  for (int i = 0; i < s_planeN; ++i) {
    const char* hex = s_planeHex[i];
    if (!*hex || strcmp(selected, hex) == 0 || ADSB_FindByHex(hex) < 0) continue;
    if (!wrap || comesBefore(hex, wrap)) wrap = hex;
    if (comesBefore(selected, hex) && (!adjacent || comesBefore(hex, adjacent))) adjacent = hex;
  }
  if (!adjacent) adjacent = wrap;
  if (adjacent) {
    ScreenAircraftDetail_Select(adjacent, ScreenAircraftDetail_Following());
    keepFollowInRange();
  }
  return true;
}

// Swipe: change the range (both directions). Re-fetch immediately at the new
// radius. Ignored while the detail panel is open (close it first).
void ScreenPlanes_ChangeRange(int dir) {
  if (ScreenPlanes_DetailOpen()) return;
  s_alert = false;                       // the user has taken over
  s_rangeIdx = (s_rangeIdx + dir + RANGE_COUNT) % RANGE_COUNT;
  Settings_SetPlaneRange(s_rangeIdx);   // remember across restarts (debounced)
  ADSB_CancelRequest();
  Serial.printf("ADSB range: %.0f km\n", currentRange());
  s_pollNow = true;
}

void ScreenPlanes_ResetRange() {
  s_alert = false;
  s_alertDetailAt = 0;
  s_alertHex[0] = '\0';
  s_followRange = false;
  s_rangeIdx = DEFAULT_RANGE_IDX;
  Settings_SetPlaneRange(s_rangeIdx);
  ADSB_CancelRequest();
  s_pollNow = true;
}

void ScreenPlanes_SourceChanged() {
  ScreenAircraftDetail_Close("aircraft source changed");
  restoreFollowRange();
  RangeOutline_Reset();
  s_dataOk = false;
  s_pollNow = true;
}

void ScreenPlanes_RangeText(char* out, size_t cap) {
  if (!out || !cap) return;
  snprintf(out, cap, "%.0f %s", currentRange(), T(S_KM));
}

// Close the detail panel (called on the long-press screen switch).
void ScreenPlanes_CloseDetail() {
  ScreenAircraftDetail_Close("long press or screen change");
  restoreFollowRange();
}

static uint16_t blendRgb565(uint16_t a, uint16_t b, unsigned weight) {
  const unsigned back = 256 - weight;
  const unsigned red = ((a >> 11) * back + (b >> 11) * weight) >> 8;
  const unsigned green = (((a >> 5) & 63) * back + ((b >> 5) & 63) * weight) >> 8;
  const unsigned blue = ((a & 31) * back + (b & 31) * weight) >> 8;
  return (red << 11) | (green << 5) | blue;
}

static void drawRadarText(const char* text, int x, int y, uint16_t color,
                          uint8_t size, bool backed, uint16_t backing = LIGHT_MAP_PAPER) {
  if (backed) {
    const int width = Layout_TextW(text, size);
    gfx->fillRect(x - 1, y - 1, width + 2, LY_CHAR_H(size) + 2, backing);
  }
  gfx->setTextSize(size);
  gfx->setTextColor(color);
  gfx->setCursor(x, y);
  gfx->print(text);
}

static void drawRadarTextCentered(const char* text, int y, uint16_t color, uint8_t size,
                                  bool lightMap) {
  drawRadarText(text, (LCD_WIDTH - Layout_TextW(text, size)) / 2, y, color, size,
                lightMap, C_BLACK);
}

static void drawTargetRing(int x, int y, int radius, int thickness, uint16_t color,
                           bool lightMap) {
  if (lightMap) {
    gfx->drawCircle(x, y, radius + 1, LIGHT_MAP_INK);
    gfx->drawCircle(x, y, radius - thickness, LIGHT_MAP_INK);
  }
  for (int i = thickness - 1; i >= 0; --i) gfx->drawCircle(x, y, radius - i, color);
}

static bool inRadar(float x, float y) {
  const float dx = x - R_CX, dy = y - R_CY;
  return dx * dx + dy * dy <= R_RADIUS * R_RADIUS;
}

// Draw a line segment clipped to the radar circle. Used by trails and the
// tar1090 range outline, both of which can extend beyond the current range.
static void drawClippedRadarLine(int fromX, int fromY, int x, int y, uint16_t color) {
  if (x == fromX && y == fromY) return;

  float start = 0.0f, end = 1.0f;
  const float dx = x - fromX, dy = y - fromY;
  if (!inRadar(fromX, fromY) || !inRadar(x, y)) {
    const float px = fromX - R_CX, py = fromY - R_CY;
    const float lengthSq = dx * dx + dy * dy;
    if (lengthSq <= 0.0f) return;
    const float dot = px * dx + py * dy;
    const float cross = px * dy - py * dx;
    const float discriminant = lengthSq * (R_RADIUS * R_RADIUS) - cross * cross;
    if (discriminant < 0.0f) return;
    const float root = sqrtf(discriminant);
    start = max(start, (-dot - root) / lengthSq);
    end = min(end, (-dot + root) / lengthSq);
    if (start > end) return;
  }
  gfx->drawLine(lroundf(fromX + start * dx), lroundf(fromY + start * dy),
                lroundf(fromX + end * dx), lroundf(fromY + end * dy), color);
}

struct TrailDraw {
  double clat, clon;
  float range;
  int x, y;
  uint16_t color;
};

static void drawTrailPoint(float lat, float lon, void* context) {
  TrailDraw& trail = *static_cast<TrailDraw*>(context);
  int x, y;
  project(lat, lon, trail.clat, trail.clon, trail.range, &x, &y);
  const int fromX = trail.x, fromY = trail.y;
  trail.x = x;
  trail.y = y;
  if (x == fromX && y == fromY) return;
  drawClippedRadarLine(fromX, fromY, x, y, trail.color);
  s_hasDrawnTrail = true;
}

static void drawRangeOutline(double clat, double clon, float range) {
  const int n = RangeOutline_PointCount();
  if (n < 3) return;
  // tar1090's default actual-range outline colour (#00596b) in RGB565: a
  // muted teal that reads as a background layer on both map styles without
  // competing with aircraft or alerts.
  static constexpr uint16_t RANGE_OUTLINE_COLOR = 0x02CD;
  int prevX = 0, prevY = 0;
  for (int i = 0; i <= n; ++i) {
    float lat, lon;
    if (!RangeOutline_Point(i % n, &lat, &lon)) return;
    int x, y;
    project(lat, lon, clat, clon, range, &x, &y);
    if (i > 0) drawClippedRadarLine(prevX, prevY, x, y, RANGE_OUTLINE_COLOR);
    prevX = x;
    prevY = y;
  }
}

void ScreenPlanes_Draw() {
  gfx->fillScreen(C_BLACK);
  Layout_Begin();
  s_drawnPlaneMap = Settings_PlaneMapFlags();
  s_drawnLabels = Settings_GetPlaneLabels();
  s_drawnMetric = Settings_MetricUnits();
  s_drawnOnlineMap = Settings_OnlineMap();
  s_drawnRangeOutline = Settings_PlaneRangeOutline();
  s_drawnMilitary = Settings_PlaneMilitary();
  s_drawnAirlineLogoScale = Settings_AirlineLogoScalePct();
  s_drawnTrailMin = Settings_PlaneTrailMin();
  s_drawnDensity = Settings_RadarDensity();
  s_hasDrawnTrail = false;
  s_trailDrawnAt = millis();
  if (ScreenAircraftDetail_DrawExpanded()) return;

  refreshRotation();           // pick up a changed rotation setting
  float range = currentRange();

  // Reserve the chrome BEFORE the map is drawn. City labels and callsigns are
  // placed by data rather than by design, so they have to lose the argument -
  // and they can only lose it if the space is already taken when they ask.
  Layout_ReserveBand(LY_DOTS - 6, 12);        // screen selector dots
  Layout_ReserveBand(LY_STATUS - 3, 22);      // clock + outside temperature
  // The alert banner is taller than the count it replaces, and the legend has
  // its boundary numbers under the colour bar - both bands are sized for the
  // taller variant so a city label can never creep into either.
  Layout_ReserveBand(LY_SUB - 6, 22);         // aircraft count / alert banner
  // The legend band goes with the legend: when it is switched off in the web
  // UI the pixels are freed for the map labels instead of staying reserved.
  if (Settings_PlaneLegend()) Layout_ReserveBand(LY_LEGEND - 2, 24);   // altitude legend + numbers
  Layout_ReserveBand(LY_RANGE - 2, 20);       // range readout
  Layout_ReserveBand(LY_RANGE_DOTS - 6, 12);  // range dots
  // 0.8.6: the open detail panel covers the middle of the map. Callsigns that
  // would end up half under it are dropped rather than peeking out at its edge.
  if (ScreenPlanes_DetailOpen())
    Layout_Reserve(R_CX - DETAIL_PW / 2, R_CY - DETAIL_PH / 2, DETAIL_PW, DETAIL_PH);

  // --- Map underlay ---
  // The map data spans the whole of Europe, so work out which slice of it can
  // actually be on screen and hand that window to EuBorder, which throws away
  // everything else before drawing. The radar circle has a radius of `range`
  // km, so the visible span is `range` in every direction; a 20% margin keeps
  // lines that only clip the edge of the view from being dropped.
  const double clat = Settings_Lat();
  const double clon = Settings_Lon();
  const float  marginKm = range * 1.2f;
  const float  dLat = marginKm / 111.0f;
  const float  dLon = marginKm / (111.0f * cosf(clat * 0.0174532925f));
  const float  lat0 = clat - dLat, lat1 = clat + dLat;
  const float  lon0 = clon - dLon, lon1 = clon + dLon;

  const auto* map = AircraftMap_Frame((int)range);
  const bool lightMap = map && ScreenPlanes_LightMap();
  if (map) {
    memcpy(static_cast<Canvas16*>(gfx)->getFramebuffer(), map,
           LCD_WIDTH * LCD_HEIGHT * sizeof(*map));
    Layout_ReserveBand(439, 12);
  } else {
    EuBorder_Draw(cityProject, C_GRAY, lat0, lat1, lon0, lon1);
  }
  const uint16_t lakeOutlineColor = lightMap ? 0x4C51 : 0x03B5;
  if (s_drawnPlaneMap & PLANE_MAP_LAKES) {
    EuBorder_DrawLakes(cityProject, lakeOutlineColor, lat0, lat1, lon0, lon1);
  }

  if (s_drawnRangeOutline && ADSB_SourceIsTar1090()) {
    drawRangeOutline(clat, clon, range);
  }

  // Range rings and centre marker.
  const uint16_t ringColor = lightMap ? LIGHT_MAP_RULE : C_DKGRAY;
  const uint16_t centerColor = lightMap ? LIGHT_MAP_INK : C_WHITE;
  gfx->drawCircle(R_CX, R_CY, LCD_WIDTH / 2 - 2, ringColor);
  gfx->drawCircle(R_CX, R_CY, LCD_WIDTH / 4, ringColor);
  gfx->drawFastHLine(R_CX - 8, R_CY, 16, centerColor);
  gfx->drawFastVLine(R_CX, R_CY - 8, 16, centerColor);

  // --- Window view (0.8.0) ---
  // The sector visible from the window, so the alert's idea of "in view" can
  // be checked against the map. Two dim rays and a dotted arc at the distance
  // set as the limit (or the edge of the radar, if that is closer).
  if (Settings_WindowOn()) {
    const float half = Settings_WindowWidth() * 0.5f;
    const float a0 = (float)Settings_WindowAz() - half;
    const float a1 = (float)Settings_WindowAz() + half;
    float rr = (float)R_RADIUS * (float)Settings_WindowKm() / range;
    if (rr > R_RADIUS) rr = R_RADIUS;
    const uint16_t wc = lightMap ? 0x036E : 0x0339;  // muted teal
    for (int e = 0; e < 2; e++) {
      const float b = ((e ? a1 : a0) - (float)s_topDeg) * 0.0174532925f;
      gfx->drawLine(R_CX, R_CY, R_CX + (int)(rr * sinf(b)), R_CY - (int)(rr * cosf(b)), wc);
    }
    for (float d = a0; d <= a1; d += 3.0f) {
      const float b = (d - (float)s_topDeg) * 0.0174532925f;
      gfx->drawPixel(R_CX + (int)(rr * sinf(b)), R_CY - (int)(rr * cosf(b)), wc);
    }
  }

  // Aircraft.
  const Aircraft* list = ADSB_List();
  const int n = ADSB_DataHidden() ? 0 : ADSB_Count();
  // The icon size multiplier from the web UI (Aircraft > Aircraft icons), in
  // fraction of the base silhouette size. 1.0 = the icons as drawn before the
  // slider existed.
  const float iconScale = Settings_PlaneIconScalePct() / 100.0f;
  // When the feed has not answered for a while, the last aircraft are
  // shown grey, and after ADSB_HIDE_MS not at all - see Config.h.
  const bool stale = ADSB_DataStale();
  s_planeN = n;

  // Resolve the selected marker by identity; the detail owns the cached data
  // and handles temporary misses from the feed.
  const int selIdx = ADSB_FindByHex(ScreenAircraftDetail_SelectedHex());

  const char* alertCode = nullptr;
  bool watchedSeen = false;
  float alertMarkKm = 0;
  bool alertMarkSeen = false;
  const bool squawkAlerts = Settings_SquawkAlert();

  enum class Priority : uint8_t { Ordinary, Selected, Watched, Alert, Emergency };
  struct Target {
    int index;
    int distanceSquared;
    int selectionRadius;
    int markerRadius;
    const char* emergency;
    Priority priority;
    bool watched, alert, military;
  };
  static Target targets[ADSB_MAX];
  static RadarLabelHistory labelHistory;
  int shown = 0;

  Layout_Reserve(R_CX - 8, R_CY - 8, 17, 17);
  // Project once, draw trails underneath, and reserve every visible marker
  // (including highlight rings) before any label can claim space.
  for (int i = 0; i < n; i++) {
    s_planeX[i] = -9999; s_planeY[i] = -9999;   // default: off-screen
    s_planeHex[i][0] = '\0';
    const Aircraft& aircraft = list[i];
    if (aircraft.onGround) continue;

    // Alerts and watched aircraft stay visible through aircraft filters.
    const char* em = squawkAlerts ? ADSB_EmergencyCode(aircraft) : nullptr;
    const bool watched = isWatched(aircraft);
    const bool alert = s_alert && s_alertHex[0] && !strcmp(aircraft.hex, s_alertHex);
    if (em && !alertCode) alertCode = em;
    if (watched) watchedSeen = true;

    if (!em && !watched && !alert && !passesFilter(aircraft)) continue;
    int sx, sy;
    project(aircraft.lat, aircraft.lon, clat, clon, range, &sx, &sy);
    if (!inRadar(sx, sy)) continue;
    // Store position *and* identity, so a tap resolves to an aircraft and not
    // to a list slot that may mean something else by the time it is used.
    s_planeX[i] = sx; s_planeY[i] = sy;
    strncpy(s_planeHex[i], aircraft.hex, sizeof(s_planeHex[i]) - 1);
    s_planeHex[i][sizeof(s_planeHex[i]) - 1] = '\0';

    const int iconRadius = (int)ceilf(PlaneIcon_Radius(aircraft.icon, aircraft.hasTrack) * iconScale);
    const int selectionRadius = max(16, iconRadius + 1);
    const bool military = s_drawnMilitary && aircraft.military && !em && !watched && !alert;
    const bool outerRing = em || watched || military;
    int markerRadius = i == selIdx ? selectionRadius : iconRadius;
    if (outerRing) markerRadius = selectionRadius + 5;
    if (alert) markerRadius = selectionRadius + 9;
    const bool outlinedRing = lightMap && (outerRing || alert || i == selIdx);
    const int reservedRadius = markerRadius + (outlinedRing ? 1 : 0);
    Priority priority = Priority::Ordinary;
    if (em) priority = Priority::Emergency;
    else if (alert) priority = Priority::Alert;
    else if (watched) priority = Priority::Watched;
    else if (i == selIdx) priority = Priority::Selected;
    const int dx = sx - R_CX, dy = sy - R_CY;
    targets[shown++] = {i, dx * dx + dy * dy, selectionRadius, markerRadius,
                        em, priority, watched, alert, military};
    Layout_Reserve(sx - reservedRadius, sy - reservedRadius,
                   2 * reservedRadius + 1, 2 * reservedRadius + 1);

    if (s_drawnTrailMin) {
      const uint16_t color = stale ? C_GRAY : altColor(aircraft.altFt, aircraft.altFt > 0.0f);
      TrailDraw trail{clat, clon, range, sx, sy, blendRgb565(C_BLACK, color, lightMap ? 128 : 160)};
      ADSB_VisitTrail(aircraft.hex, drawTrailPoint, &trail);
    }
  }

  const RadarDensityPolicy density = RadarLayout_Density(s_drawnDensity, shown);
  std::sort(targets, targets + shown, [list](const Target& a, const Target& b) {
    if (a.priority != b.priority) return a.priority > b.priority;
    if (a.distanceSquared != b.distanceSquared) return a.distanceSquared < b.distanceSquared;
    return strcmp(list[a.index].hex, list[b.index].hex) < 0;
  });

  // Draw in reverse priority order so overlapping icons leave alerts on top.
  for (int j = shown; j > 0; --j) {
    const Target& target = targets[j - 1];
    const int i = target.index;
    const int sx = s_planeX[i], sy = s_planeY[i];
    const Aircraft& aircraft = list[i];
    if (i == selIdx) drawTargetRing(sx, sy, target.selectionRadius, 1, C_WHITE, lightMap);
    if (target.alert) {
      drawTargetRing(sx, sy, target.markerRadius, 2, C_CYAN, lightMap);
      Geo_DistBearing(clat, clon, aircraft.lat, aircraft.lon, &alertMarkKm, nullptr);
      alertMarkSeen = true;
      // The detail opens in a few seconds: ask for the route now, so it is
      // there when the panel comes up. Cheap and idempotent - see Route.h.
      if (s_alertDetailAt && Settings_ShowRoute())
        Route_Select(aircraft.callsign, aircraft.lat, aircraft.lon);
    }
    if (target.emergency || target.watched || target.military) {
      const int priorityRadius = target.selectionRadius + 5;
      const uint16_t color = target.emergency ? C_RED : target.watched ? C_GREEN : C_ORANGE;
      drawTargetRing(sx, sy, priorityRadius, 2, color, lightMap);
    }
    float screenTrack = aircraft.track - (float)s_topDeg;
    while (screenTrack < 0.0f) screenTrack += 360.0f;
    PlaneIcon_Draw(sx, sy, screenTrack, aircraft.hasTrack, aircraft.icon,
                   stale ? C_GRAY : altColor(aircraft.altFt, aircraft.altFt > 0.0f), iconScale, lightMap);
  }

  // Priority targets get first pick. Limit automatic lookups to the nearest
  // candidates so a busy screen cannot cycle through the whole route cache.
  int ordinaryLabels = 0;
  int lookupCandidates = 0;
  for (int j = 0; s_drawnLabels && j < shown; ++j) {
    const Target& target = targets[j];
    const bool priority = target.priority != Priority::Ordinary;
    if (!priority && ordinaryLabels >= density.ordinaryLabels) continue;
    const Aircraft& aircraft = list[target.index];
    const RouteInfo* route = nullptr;
    if ((s_drawnLabels & (PLANE_LABEL_FLIGHT | PLANE_LABEL_ROUTE)) && aircraft.callsign[0]) {
      const bool fetch = !stale && !ScreenPlanes_DetailOpen() && !s_alertDetailAt &&
                         lookupCandidates++ < ROUTE_CACHE_N / 2;
      route = Route_ForLabel(aircraft.callsign, aircraft.lat, aircraft.lon, fetch);
    }
    const AircraftLabel label(aircraft, s_drawnLabels, s_drawnMetric, route);
    if (!label.count) continue;

    const RadarLabelAnchor anchor{s_planeX[target.index], s_planeY[target.index], target.markerRadius};
    const uint8_t previousSlot = labelHistory.PreviousSlot(aircraft.hex);
    RadarLabelPlacement placed;
    uint8_t size = priority ? 2 : density.ordinaryTextSize;
    const auto claim = [&]() {
      return RadarLayout_ClaimLabel(anchor, label.columns * LY_CHAR_W(size),
                                    label.count * (LY_CHAR_H(size) + 2) - 2,
                                    previousSlot, Layout_Claim, placed);
    };
    if (!claim()) {
      if (size == 1) continue;
      size = 1;
      if (!claim()) continue;
    }
    labelHistory.Remember(aircraft.hex, placed.slot);
    if (!priority) ++ordinaryLabels;
    const uint16_t textColor = target.emergency ? C_RED : target.watched ? C_GREEN :
                               target.alert ? C_CYAN : C_WHITE;
    for (int line = 0; line < label.count; ++line) {
      const int y = placed.y + line * (LY_CHAR_H(size) + 2);
      drawRadarText(label.lines[line], placed.x, y, lightMap && !priority ? LIGHT_MAP_INK : textColor,
                    size, lightMap, priority ? C_BLACK : LIGHT_MAP_PAPER);
    }
  }
  labelHistory.EndFrame();

  // Logos and geographic labels use the space left after the text blocks.
  if (density.showLogos && (s_drawnPlaneMap & PLANE_MAP_AIRLINE_LOGOS)) {
    for (int j = 0; j < shown; ++j) {
      const Target& target = targets[j];
      const int i = target.index;
      const AirlineOperator* airline = Airline_Find(list[i].callsign, list[i].reg);
      if (!airline) continue;
      const AirlineLogo* logo = Airline_Logo(*airline);
      if (logo) drawAirlineLogo(*logo, s_planeX[i], s_planeY[i], target.markerRadius, lightMap);
    }
  }

  const int mapRadius = LCD_WIDTH / 2 - 4;
  if (density.airportTier && (s_drawnPlaneMap & PLANE_MAP_AIRPORTS)) {
    const uint8_t airportTier = min((int)density.airportTier, range <= 25.0f ? 3 : 2);
    EuBorder_DrawAirports(cityProject, R_CX, R_CY, mapRadius, airportTier,
                          (s_drawnPlaneMap & PLANE_MAP_IATA) != 0,
                          density.showRunways && range <= 25.0f, lat0, lat1, lon0, lon1, lightMap);
  }
  if (density.cityTier && (s_drawnPlaneMap & PLANE_MAP_CITY_NAMES)) {
    const uint8_t cityTier = min((int)density.cityTier, range <= 50.0f ? 3 : 2);
    EuBorder_DrawCities(cityProject, R_CX, R_CY, mapRadius,
                        lightMap ? LIGHT_MAP_RULE : C_DKGRAY, lightMap ? LIGHT_MAP_INK : C_GRAY,
                        true, cityTier, lat0, lat1, lon0, lon1);
  }

  // Top of the screen, under the screen-selector dots at y=18:
  //   y 30..45  clock + outside temperature (size 2, the same as the range)
  //   y 52..59  aircraft count (size 1 - it is a secondary number)
  //   y 74      altitude legend
  UI_DrawStatusLine(LY_STATUS);

  // The line under the clock: normally the aircraft count, but an emergency
  // squawk takes it over. There is exactly one line for this, so the two can
  // never overlap - the alert simply outranks the count.
  char sub[40];
  if (alertCode) {
    const char* what = (strcmp(alertCode, SQUAWK_HIJACK) == 0) ? T(S_HIJACK)
                     : (strcmp(alertCode, SQUAWK_RADIO)  == 0) ? T(S_RADIO_FAIL)
                                                               : T(S_EMERGENCY);
    snprintf(sub, sizeof(sub), "%s  %s", alertCode, what);
    int tw = Layout_TextW(sub, 2);
    gfx->fillRect(LCD_WIDTH / 2 - tw / 2 - 6, LY_SUB - 4, tw + 12, 20, C_RED);
    UI_TextCentered(sub, LY_SUB - 1, C_WHITE, 2);
  } else if (alertMarkSeen && !ScreenPlanes_DetailOpen() && !stale && s_dataOk &&
             WiFi.status() == WL_CONNECTED) {
    // 0.9.8: why the screen came up, where the detail panel would have said it.
    snprintf(sub, sizeof(sub), "%s  %.1f km",
             s_alertWindow ? "in the window"
                           : "nearby", alertMarkKm);
    drawRadarTextCentered(sub, LY_SUB, C_CYAN, 1, lightMap);
  } else {
    snprintf(sub, sizeof(sub), "%s: %d %s%s", ADSB_SourceName(), shown,
             T(S_AIRCRAFT), watchedSeen ? " *" : "");
    const bool feedOk = s_dataOk && !stale && WiFi.status() == WL_CONNECTED;
    drawRadarTextCentered(sub, LY_SUB, !feedOk ? C_YELLOW : watchedSeen ? C_GREEN : C_CYAN, 1, lightMap);
  }

  // --- Altitude legend ---
  // The icon colour means nothing without a key. Four swatches in a continuous
  // bar, with the band boundaries (2 / 6 / 10 km) marked underneath. It sits
  // below the aircraft count, where the round panel still has room - the bottom
  // of the screen is already taken by the range readout.
  //
  // 0.8.7: in the units the detail uses. Metric: kilometres. Aviation: feet, in
  // thousands to fit under a 26 px swatch (2 km = 6 600 ft -> "6.6"). The
  // boundaries are stored in metres; feet are rounded to 100 ft, so a boundary
  // entered as 5 000 ft in the browser reads back as exactly "5".
  //
  // Can be switched off in the web UI, like the weather screen's scale: once
  // the bands are known by heart the bar only covers the map.
  if (Settings_PlaneLegend()) {
    const bool metric = Settings_MetricUnits();
    uint16_t cols[4];
    char bounds[3][8];                              // at the band edges
    for (int i = 0; i < 4; i++) cols[i] = Settings_AltColor(i);
    for (int i = 0; i < 3; i++) {
      const uint16_t m = Settings_AltBandM(i);
      if (metric) {
        if (m % 1000 == 0) snprintf(bounds[i], sizeof(bounds[i]), "%u", (unsigned)(m / 1000));
        else               snprintf(bounds[i], sizeof(bounds[i]), "%.1f", m / 1000.0f);
      } else {
        const unsigned ft = (unsigned)((m / 0.3048f + 50.0f) / 100.0f) * 100u;
        if (ft % 1000 == 0) snprintf(bounds[i], sizeof(bounds[i]), "%u", ft / 1000);
        else                snprintf(bounds[i], sizeof(bounds[i]), "%.1f", ft / 1000.0f);
      }
    }
    // Swatch width: 26 px, or wider when the numbers under the edges need it
    // (feet: "19.7" next to "32.8" would otherwise touch).
    int sw = 26;
    for (int i = 0; i < 3; i++) {
      const int need = Layout_TextW(bounds[i], 1) + 8;
      if (need > sw) sw = need;
    }
    const int barW = 4 * sw;
    const int lx = R_CX - barW / 2;
    const int ly = LY_LEGEND;

    // Continuous bar - the bands abut, matching the fact that the altitude
    // ranges themselves are contiguous with no gaps between them.
    if (lightMap) gfx->drawRect(lx - 1, ly - 1, barW + 2, 8, LIGHT_MAP_INK);
    for (int i = 0; i < 4; i++) {
      gfx->fillRect(lx + i * sw, ly, sw, 6, cols[i]);
    }

    // Boundary numbers, centred on each internal edge of the bar.
    const uint16_t legendText = lightMap ? LIGHT_MAP_INK : C_GRAY;
    for (int i = 0; i < 3; i++) {
      int edge = lx + (i + 1) * sw;              // border between band i and i+1
      int tw = Layout_TextW(bounds[i], 1);
      drawRadarText(bounds[i], edge - tw / 2, ly + 10, legendText, 1, lightMap);
    }
    // Unit, just past the right end of the bar.
    drawRadarText(metric ? "km" : "kft", lx + barW + 4, ly + 10, legendText, 1, lightMap);
  }

  // --- Compass marks ---
  // Bearing b appears on screen at angle (b - rotation), 0 = up, clockwise.
  // Keep the letters near the rim, outside the status and range readouts.
  {
    const int   cr = 229;
    const char* const lbl[4] = { "N", "E", "S", "W" };
    const int   brg[4] = { 0, 90, 180, 270 };
    const uint16_t compassText = lightMap ? LIGHT_MAP_INK : C_GRAY;
    for (int i = 0; i < 4; i++) {
      // Bearing b shows up at screen angle (b - topBearing).
      float a = (brg[i] - (int)s_topDeg) * 0.0174532925f;
      int cxp = R_CX + (int)(cr * sinf(a)) - 3;   // -3/-4 centres the glyph
      int cyp = R_CY - (int)(cr * cosf(a)) - 4;
      drawRadarText(lbl[i], cxp, cyp, compassText, 1, lightMap);
    }
  }

  // Range indicator at the bottom (moved up a little to leave room for the
  // southern compass mark).
  char rbuf[16];
  snprintf(rbuf, sizeof(rbuf), "%.0f km", range);
  drawRadarTextCentered(rbuf, LY_RANGE, C_YELLOW, 2, lightMap);

  int dotGap = 24;
  int totalW = (RANGE_COUNT - 1) * dotGap;
  int startX = R_CX - totalW / 2;
  int dotY = LY_RANGE_DOTS;
  for (int i = 0; i < RANGE_COUNT; i++) {
    int x = startX + i * dotGap;
    if (i == s_rangeIdx) {
      if (lightMap) gfx->fillCircle(x, dotY, 6, LIGHT_MAP_INK);
      gfx->fillCircle(x, dotY, 5, C_YELLOW);
    } else {
      gfx->drawCircle(x, dotY, 5, lightMap ? LIGHT_MAP_INK : C_GRAY);
    }
  }

  const Aircraft* detail = ScreenAircraftDetail_Selected();
  const uint16_t color = detail ? altColor(detail->altFt, detail->hasAltitude) : C_GRAY;
  ScreenAircraftDetail_Draw(color, s_topDeg, s_alert, s_alertWindow);
  if (map) {
    gfx->fillRect(129, 439, 222, 11, C_BLACK);
    UI_TextCentered("(c) OpenStreetMap contributors, CARTO", 441, C_WHITE, 1);
  }
}
