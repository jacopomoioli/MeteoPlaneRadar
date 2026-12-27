// =============================================================================
//  MeteoPlaneRadar
//  Map underlay: European country outlines, lakes, cities and airports.
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "EuBorder.h"
#include "EuAirMapData.h"
#include "EuMapData.h"
#include "CzCitiesData.h"   // Czech cities - they replace the European ones
#include "UI.h"
#include "Layout.h"
#include "Canvas16.h"   // framebuffer read-back for the label contrast
#include <array>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Decode a fixed-point vertex back into degrees.
static inline float ptLon(uint16_t v) { return EU_LON_ORIGIN + v * EU_COORD_SCALE; }
static inline float ptLat(uint16_t v) { return EU_LAT_ORIGIN + v * EU_COORD_SCALE; }

struct RingBounds {
  uint16_t west, south, east, north;
};

// Derive the bounds from the fixed-point data at compile time. The table
// lives in flash and stays in sync when the source vertices are regenerated.
static constexpr auto BORDER_BOUNDS = [] {
  std::array<RingBounds, EU_RING_COUNT> rings{};
  for (int r = 0; r < EU_RING_COUNT; ++r) {
    RingBounds bounds{UINT16_MAX, UINT16_MAX, 0, 0};
    for (uint16_t i = EU_RING_OFFSETS[r]; i < EU_RING_OFFSETS[r + 1]; ++i) {
      const uint16_t lon = EU_BORDER_PTS[i][0], lat = EU_BORDER_PTS[i][1];
      if (lon < bounds.west) bounds.west = lon;
      if (lon > bounds.east) bounds.east = lon;
      if (lat < bounds.south) bounds.south = lat;
      if (lat > bounds.north) bounds.north = lat;
    }
    rings[r] = bounds;
  }
  return rings;
}();

static void drawOutline(ProjectFn project, uint16_t color, const uint16_t (*points)[2],
                        uint16_t count, float lat0, float lat1, float lon0, float lon1) {
  float prevLon = ptLon(points[0][0]), prevLat = ptLat(points[0][1]);
  int prevX = 0, prevY = 0;
  bool prevProjected = false;
  for (uint16_t i = 1; i < count; i++) {
    const float lon = ptLon(points[i][0]), lat = ptLat(points[i][1]);

    // Keep segments whose bounds intersect the view, including lines whose
    // endpoints are outside opposite edges of the window.
    const bool visible = (lon >= lon0 || prevLon >= lon0) && (lon <= lon1 || prevLon <= lon1) &&
                         (lat >= lat0 || prevLat >= lat0) && (lat <= lat1 || prevLat <= lat1);
    if (visible) {
      if (!prevProjected) project(prevLat, prevLon, &prevX, &prevY);
      int sx, sy;
      project(lat, lon, &sx, &sy);
      gfx->drawLine(prevX, prevY, sx, sy, color);
      prevX = sx; prevY = sy;
    }

    prevLon = lon; prevLat = lat;
    prevProjected = visible;
  }
}

void EuBorder_Draw(ProjectFn project, uint16_t color,
                   float lat0, float lat1, float lon0, float lon1) {
  for (int r = 0; r < EU_RING_COUNT; r++) {
    uint16_t start = EU_RING_OFFSETS[r];
    uint16_t end   = EU_RING_OFFSETS[r + 1];   // exclusive
    if (end - start < 2) continue;

    const RingBounds& bounds = BORDER_BOUNDS[r];
    if (ptLon(bounds.east) < lon0 || ptLon(bounds.west) > lon1 ||
        ptLat(bounds.north) < lat0 || ptLat(bounds.south) > lat1) continue;

    drawOutline(project, color, EU_BORDER_PTS + start, end - start, lat0, lat1, lon0, lon1);
  }
}

void EuBorder_DrawLakes(ProjectFn project, uint16_t color,
                        float lat0, float lat1, float lon0, float lon1) {
  for (const auto& ring : EU_LAKE_RINGS) {
    if (ptLon(ring.east) < lon0 || ptLon(ring.west) > lon1 ||
        ptLat(ring.north) < lat0 || ptLat(ring.south) > lat1) continue;
    drawOutline(project, color, EU_LAKE_POINTS + ring.start, ring.count, lat0, lat1, lon0, lon1);
  }
}

// Match the curated Czech entries by location so naming differences do not
// produce duplicate labels.
static bool haveCzechCity(float lat, float lon) {
  const float TOL = 0.05f;                 // about 5 km
  for (int i = 0; i < CZ_CITY_COUNT; i++) {
    if (fabsf(CZ_CITIES[i].lat - lat) <= TOL &&
        fabsf(CZ_CITIES[i].lon - lon) <= TOL) return true;
  }
  return false;
}

// --- Label collision ---------------------------------------------------------
// At the widest ranges the labels start sitting on top of each other and the
// map turns into mush. Every label that gets drawn claims a rectangle; a later
// one that would overlap it is dropped entirely, dot and all - half a name
// under another name is worse than no name.
//
// Since 0.6.0 the rectangles are held by the shared Layout module rather than
// by a private array here. That is what stops a city label from landing on the
// clock or the altitude legend: the screen reserves its chrome before the map
// is drawn, so those rectangles are already taken by the time the first city
// asks for space.
//
// Cities are drawn tier by tier, so the bigger place always wins the spot and
// it is the small town next to it that disappears.

// --- Label colour against what is underneath (0.8.1) ------------------------
// On the weather radar the labels sit on top of the precipitation, and yellow
// rain or the pale shades of the masked composite are as bright as the white
// text - the name simply vanished. So before a label is drawn, the pixels it
// is about to cover are read back from the framebuffer: if too many of them are
// close in brightness to the intended colour, the label (and its dot) is drawn
// black instead. On the aircraft radar the map is black and nothing changes.
#define LABEL_MIN_CONTRAST 90      // luma difference that still reads, 0..255
#define LABEL_BAD_SHARE    25      // per cent of low-contrast pixels -> go black

static int luma565(uint16_t c) {
  const int r = ((c >> 11) & 0x1F) * 255 / 31;
  const int g = ((c >> 5) & 0x3F) * 255 / 63;
  const int b = (c & 0x1F) * 255 / 31;
  return (r * 77 + g * 150 + b * 29) >> 8;
}

static uint16_t contrastColour(int x, int y, int w, int h, uint16_t want) {
  uint16_t* fb = static_cast<Canvas16*>(gfx)->getFramebuffer();
  if (!fb) return want;
  const int W = gfx->width(), H = gfx->height();
  const int lw = luma565(want);
  int total = 0, bad = 0;
  for (int j = y; j < y + h; j++) {
    if (j < 0 || j >= H) continue;
    for (int i = x; i < x + w; i++) {
      if (i < 0 || i >= W) continue;
      total++;
      if (abs(luma565(fb[(int32_t)j * W + i]) - lw) < LABEL_MIN_CONTRAST) bad++;
    }
  }
  if (total && bad * 100 >= total * LABEL_BAD_SHARE) return C_BLACK;
  return want;
}

// Airports use a square marker and cities use a dot. Both layers share the
// round-screen clipping, label placement and collision checks.
static void drawMapLabel(const char* label, ProjectFn project, float lat, float lon,
                         int cx, int cy, long r2, uint16_t dotColor, uint16_t textColor,
                         bool isAirport, const EuAirport* runway = nullptr) {
  int sx, sy;
  project(lat, lon, &sx, &sy);
  const long dx = sx - cx, dy = sy - cy;
  if (dx * dx + dy * dy > r2) return;

  int x1 = sx, y1 = sy, x2 = sx, y2 = sy;
  bool showRunway = false;
  if (runway && (runway->runwayLon1 || runway->runwayLat1)) {
    project(ptLat(runway->runwayLat1), ptLon(runway->runwayLon1), &x1, &y1);
    project(ptLat(runway->runwayLat2), ptLon(runway->runwayLon2), &x2, &y2);
    showRunway = abs(x1 - x2) >= 3 || abs(y1 - y2) >= 3;
  }

  // Claim the whole runway and label together. If the runway won't fit,
  // retain the airport square wherever its smaller reservation fits.
  const int tw = Layout_TextW(label, 1), ty = sy - 4;
  int tx;
  auto claim = [&](bool bar) {
    const int left = bar ? min(sx - 5, min(x1, x2) - 2) : sx - 5;
    const int right = bar ? max(sx + 5, max(x1, x2) + 2) : sx + 5;
    const int top = bar ? min(ty - 2, min(y1, y2) - 2) : ty - 2;
    const int bottom = bar ? max(ty + 10, max(y1, y2) + 3) : ty + 10;
    tx = right + 4;
    if (Layout_Claim(left, top, tx + tw + 3 - left, bottom - top)) return true;
    tx = left - 4 - tw;
    return Layout_Claim(tx - 2, top, right + 1 - (tx - 2), bottom - top);
  };
  if (!claim(showRunway)) {
    if (!showRunway || !claim(false)) return;
    showRunway = false;
  }

  // Weather labels need contrast against the precipitation underneath.
  const uint16_t dc = contrastColour(sx - 3, sy - 3, 7, 7, dotColor);
  const uint16_t tc = contrastColour(tx, ty, tw, 8, textColor);
  if (showRunway) {
    gfx->drawLine(x1, y1, x2, y2, dotColor);
  } else if (isAirport) {
    gfx->drawRect(sx - 3, sy - 3, 7, 7, dc);
  } else {
    if (dc != dotColor) gfx->fillCircle(sx, sy, 4, dotColor);
    gfx->fillCircle(sx, sy, 3, dc);
  }
  gfx->setTextSize(1);
  if (tc != textColor) {
    gfx->setTextColor(textColor);
    static const int8_t OFF[4][2] = { {-1, 0}, {1, 0}, {0, -1}, {0, 1} };
    for (const auto& o : OFF) { gfx->setCursor(tx + o[0], ty + o[1]); gfx->print(label); }
  }
  gfx->setTextColor(tc);
  gfx->setCursor(tx, ty);
  gfx->print(label);
}

void EuBorder_DrawCities(ProjectFn project, int cx, int cy, int radius,
                         uint16_t dotColor, uint16_t textColor,
                         bool showFull, uint8_t maxTier,
                         float lat0, float lat1, float lon0, float lon1) {
  const long r2 = (long)radius * radius;

  // Larger cities get the first chance to claim a label position.
  for (uint8_t tier = 1; tier <= maxTier; tier++) {
    for (const auto& c : EU_CITIES) {
      if (c.tier != tier || c.lat < lat0 || c.lat > lat1 || c.lon < lon0 || c.lon > lon1) continue;
      // Use the curated Czech entry for places present in both datasets.
      if (c.lat >= CZ_BOX_LAT0 && c.lat <= CZ_BOX_LAT1 &&
          c.lon >= CZ_BOX_LON0 && c.lon <= CZ_BOX_LON1 &&
          haveCzechCity(c.lat, c.lon)) continue;
      drawMapLabel(showFull ? c.name : c.abbr, project, c.lat, c.lon, cx, cy, r2,
                   dotColor, textColor, false);
    }
    for (const auto& c : CZ_CITIES) {
      if (c.tier != tier || c.lat < lat0 || c.lat > lat1 || c.lon < lon0 || c.lon > lon1) continue;
      drawMapLabel(showFull ? c.name : c.abbr, project, c.lat, c.lon, cx, cy, r2,
                   dotColor, textColor, false);
    }
  }
}

void EuBorder_DrawAirports(ProjectFn project, int cx, int cy, int radius, uint8_t maxTier,
                           bool useIata, bool drawRunways, float lat0, float lat1, float lon0, float lon1,
                           bool lightMap) {
  const uint16_t airportColor = lightMap ? 0x0250 : 0x7E9F;
  const long r2 = (long)radius * radius;
  for (const auto& airport : EU_AIRPORTS) {
    if (airport.tier > maxTier) break;
    const float lat = ptLat(airport.lat), lon = ptLon(airport.lon);
    if (lat < lat0 || lat > lat1 || lon < lon0 || lon > lon1) continue;
    const char* label = useIata && airport.iata[0] ? airport.iata : airport.icao;
    drawMapLabel(label, project, lat, lon, cx, cy, r2,
                 airportColor, airportColor, true, drawRunways ? &airport : nullptr);
  }
}
