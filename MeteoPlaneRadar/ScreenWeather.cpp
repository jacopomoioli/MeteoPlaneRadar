// =============================================================================
//  MeteoPlaneRadar
//  Screen: CHMU precipitation radar (meteoradar) with a 6-frame animation.
//  Adapted for MeteoPlaneRadar (chiptron.cz) and reworked to the ROUND 480x480 display:
//    - isotropic crop (aspect 1:1 instead of the rectangular 1.5:1),
//    - the decoded image is masked to the display circle (nothing is drawn
//      outside it),
//    - all overlays (legend, animation indicator, range) repositioned so they
//      stay inside the circle.
//
//  Coordinates: Web Mercator, square crop (isotropic scale).
//  Animation: up to 6 frames (5-min step), ~2 fps, ~5 s pause between cycles.
//  New frames are fetched only while the last frame is shown (in the pause) so
//  the animation never tears. "Nacitam animaci..." is shown while downloading.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "ScreenWeather.h"
#include "FeedJobs.h"
#include "AAFont.h"
#include "CHMU.h"
#include "Settings.h"
#include "Config.h"
#include "UI.h"
#include "Layout.h"
#include "Lang.h"
#include "Status.h"
#include "RainViewer.h"
#include "RadarPng.h"
#include "Canvas16.h"
#include "Display_ST7701.h"
#include "EuBorder.h"

#include <WiFi.h>
#include <array>
#include <utility>
#include <math.h>
#include <string.h>
#include <esp_heap_caps.h>

#define ANIM_FRAMES  CHMU_ANIM_MAX   // 6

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

static String s_status = "Start...";
static bool s_wide = false;
static bool s_loading = false;
static bool s_lastFail = false;

struct Crop { int x1, y1, x2, y2; };
struct Geometry {
  int width = 600, height = 480;
  Crop crop{};
};
struct Frame {
  uint16_t* pixels = nullptr;
  int capacity = 0;
  String name;
};

static Geometry s_view;
static int s_cropColumns[LCD_WIDTH];
static size_t s_cropRowOffsets[LCD_HEIGHT];
static Frame s_frames[ANIM_FRAMES], s_spare;
static int s_frameCount;
static uint16_t* s_loadingPixels;
static String s_loadingName;
static uint16_t* s_lineBuf;
static int s_lineCap;

static FeedJob s_chmuJob;
static struct {
  double lat, lon;
  float range;
  bool fetch, wide, changedBuffers, unchanged;
  int count, savedSlot;
  Geometry view;
} s_chmu;
// Worker-owned key for the last complete decode. An unchanged directory
// can still require decoding after a failed crop or a change of view.
static struct {
  double lat, lon;
  float range;
  bool complete;
} s_decodedChmu;
static uint16_t* s_decodePixels;
static int s_dataX1, s_dataY0;
static bool s_chmuChanged;

// Animation state.
static int  s_curFrame = 0;
static bool s_gap = false;
static bool s_needRebuild = false;
static unsigned long s_lastStep = 0, s_gapStart = 0, s_lastFetch = 0;

static int clampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// --- Two sources, one screen -------------------------------------------------
// CHMU is a single national composite image that we crop; RainViewer is a tile
// service that builds a finished display-sized frame of its own. They have
// almost nothing in common, so everything below goes through these four
// accessors and the drawing code never has to know which one is active.
static bool rvMode() { return Settings_RadarSource() == RADAR_SRC_RAINVIEWER; }

static int srcCount() {
  return rvMode() ? RainViewer_Count() : (s_loading ? (s_loadingPixels ? 1 : 0) : s_frameCount);
}

static String srcTimeText(int i) {
  if (rvMode()) return RainViewer_TimeText(i);
  return CHMU_TimeTextFromName(s_loading ? s_loadingName : s_frames[i].name);
}

// How old the frame is, in minutes. CHMU frames are a fixed five minutes apart
// so the position in the animation is enough; RainViewer publishes its own
// timestamps and the spacing can vary.
static int srcMinutesAgo(int i, int n) {
  if (rvMode()) return RainViewer_MinutesAgo(i);
  return (n - 1 - i) * 5;
}

// NOTE: the weather screen is deliberately NOT rotated by the map-rotation
// setting. A precipitation composite is read as a map and the CR outline is
// what anchors it, so north stays up here. The rotation only applies to the
// aircraft radar, which is a "view from where I stand".

// --- Web Mercator ---
static float mercY(float latDeg) { float r = latDeg * 0.0174532925f; return logf(tanf(0.7853981634f + r * 0.5f)); }
static float mercTop()    { return mercY(CHMU_LAT_TOP); }
static float mercBottom() { return mercY(CHMU_LAT_BOTTOM); }
static int lonToX(const Geometry& view, float lon) { return lroundf((lon - CHMU_LON_LEFT) * (view.width - 1) / (CHMU_LON_RIGHT - CHMU_LON_LEFT)); }
static int latToY(const Geometry& view, float lat) { float yt = mercTop(), yb = mercBottom(); return lroundf((yt - mercY(lat)) * (view.height - 1) / (yt - yb)); }

// Inverse of lonToX / latToY - the map layer needs the visible window in
// degrees, and the crop is in image pixels.
static float xToLon(const Geometry& view, int x) {
  return CHMU_LON_LEFT + (float)x * (CHMU_LON_RIGHT - CHMU_LON_LEFT) / (view.width - 1);
}
static float yToLat(const Geometry& view, int y) {
  float yt = mercTop(), yb = mercBottom();
  float m = yt - (float)y * (yt - yb) / (view.height - 1);
  return (2.0f * atanf(expf(m)) - 1.5707963268f) * 57.29577951f;
}

// Round display -> isotropic (square) crop.
static const float ASPECT = (float)LCD_WIDTH / (float)LCD_HEIGHT;   // 1.0

// Range 0 = the whole country: a fixed window that ignores the user's position.
static bool isWholeCz() { return currentRange() <= 0.0f; }

// IMPORTANT: the crop is deliberately NOT clamped to the image.
//
// It used to be, and that was the bug behind "the position jumps somewhere else
// at 200 km". Clamping only moves the edge that sticks out, so the rectangle
// stops being centred on the user - while the crosshair was still drawn in the
// middle of the display. Near the edge of the CHMU coverage (Cheb, Ostrava at
// 200 km) the marker could end up tens of kilometres off. Letting the crop run
// past the image and filling those pixels with black keeps the geometry honest.
static Crop makeCrop(const Geometry& view, double lat, double lon, float radiusKm) {
  int x1, y1, x2, y2;

  if (radiusKm <= 0.0f) {          // whole country: fixed centre, fixed radius
    lat = CZ_VIEW_LAT;
    lon = CZ_VIEW_LON;
    radiusKm = CZ_VIEW_RADIUS_KM;
  }

  float degLat = radiusKm / 111.32f;
  float degLon = radiusKm * ASPECT / (111.32f * cosf(lat * 0.0174532925));
  x1 = lonToX(view, lon - degLon); x2 = lonToX(view, lon + degLon);
  y1 = latToY(view, lat + degLat); y2 = latToY(view, lat - degLat);
  if (x2 < x1) { int t = x1; x1 = x2; x2 = t; }
  if (y2 < y1) { int t = y1; y1 = y2; y2 = t; }

  return {x1, y1, x2, y2};
}
static int cropW(const Crop& c) { return c.x2 - c.x1 + 1; }
static int cropH(const Crop& c) { return c.y2 - c.y1 + 1; }

// Projection callback for the outline + cities. With CHMU it follows the crop
// of the source image; with RainViewer the module owns the projection, because
// the zoom level it picked is what decides the scale.
static void borderProject(float lat, float lon, int* sx, int* sy) {
  if (rvMode()) { RainViewer_Project(lat, lon, sx, sy); return; }
  const Crop& crop = s_view.crop;
  const int srcX = lonToX(s_view, lon), srcY = latToY(s_view, lat);
  *sx = (int)((int64_t)(srcX - crop.x1) * LCD_WIDTH  / cropW(crop));
  *sy = (int)((int64_t)(srcY - crop.y1) * LCD_HEIGHT / cropH(crop));
}

static int pngDraw(PNGDRAW* d) {
  const Crop& crop = s_chmu.view.crop;
  const int srcY = d->y;
  if (srcY < crop.y1 || srcY > crop.y2) return 1;
  radarPng.getLineAsRGB565(d, s_lineBuf, PNG_RGB565_LITTLE_ENDIAN, 0xffffffff);
  const int cw = cropW(crop);
  uint16_t* row = s_decodePixels + (int64_t)(srcY - crop.y1) * cw;
  for (int i = 0; i < cw; i++) {
    int srcX = crop.x1 + i;
    const bool have = srcX >= 0 && srcX < s_chmu.view.width && srcX <= s_dataX1 && srcY >= s_dataY0;
    row[i] = have ? s_lineBuf[srcX] : 0;
  }
  return 1;
}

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

// Reuse the nearest-neighbour mapping for every frame with this crop size.
static void updateCropMapping(int width, int height) {
  for (int x = 0; x < LCD_WIDTH; ++x)
    s_cropColumns[x] = (int)((int64_t)x * width / LCD_WIDTH);
  for (int y = 0; y < LCD_HEIGHT; ++y) {
    const size_t row = (int64_t)y * height / LCD_HEIGHT;
    s_cropRowOffsets[y] = row * width;
  }
}

static void blitCrop(uint16_t* dst, const uint16_t* pixels) {
  if (!pixels) return;
  for (int y = CY - DISP_R; y <= CY + DISP_R; ++y) {
    const int half = DISC_HALF_WIDTH[abs(y - CY)];
    const uint16_t* srcRow = pixels + s_cropRowOffsets[y];
    uint16_t* dstRow = dst + (size_t)y * LCD_WIDTH;
    for (int x = CX - half; x <= CX + half; ++x)
      dstRow[x] = srcRow[s_cropColumns[x]];
  }
}

// The renderer holds one old frame while the worker reuses the remaining
// buffers. A spare replaces that frame in the new animation, so even the
// largest view needs only one extra crop during the handoff.
static void buildChmu() {
  s_chmu.count = 0;
  s_chmu.wide = false;
  s_chmu.changedBuffers = false;
  s_chmu.unchanged = false;
  if (s_chmu.fetch) {
    const ChmuRefresh result = CHMU_FetchAnim(ANIM_FRAMES);
    if (result == ChmuRefresh::Failed) return;
    if (result == ChmuRefresh::Unchanged && s_decodedChmu.complete &&
        s_chmu.lat == s_decodedChmu.lat && s_chmu.lon == s_decodedChmu.lon &&
        s_chmu.range == s_decodedChmu.range) {
      s_chmu.unchanged = true;
      return;
    }
  }

  s_decodedChmu.complete = false;
  const int count = CHMU_AnimCount();
  if (count <= 0) return;

  if (radarPng.openRAM(CHMU_AnimData(0), CHMU_AnimSize(0), pngDraw) != PNG_SUCCESS) return;
  auto& view = s_chmu.view;
  view.width = radarPng.getWidth();
  view.height = radarPng.getHeight();
  const int pitch = view.height > 0 ? radarPng.getBufferSize() / view.height : 0;
  radarPng.close();
  if (view.width <= 0 || view.height <= 0) return;
  if (2 * (pitch + 1) > (int)PNG_MAX_BUFFERED_PIXELS) {
    s_chmu.wide = true;
    return;
  }

  if (view.width > s_lineCap) {
    free(s_lineBuf);
    s_lineBuf = (uint16_t*)malloc((size_t)view.width * sizeof(uint16_t));
    s_lineCap = s_lineBuf ? view.width : 0;
  }
  if (!s_lineBuf) return;

  int capacity = 0;
  for (float range : RANGES_KM) {
    const Crop crop = makeCrop(view, s_chmu.lat, s_chmu.lon, range);
    capacity = max(capacity, cropW(crop) * cropH(crop));
  }
  view.crop = makeCrop(view, s_chmu.lat, s_chmu.lon, s_chmu.range);
  const size_t cropBytes = (size_t)cropW(view.crop) * cropH(view.crop) * 2;
  s_dataX1 = lonToX(view, CHMU_LON_DATA_RIGHT);
  s_dataY0 = latToY(view, CHMU_LAT_DATA_TOP);

  if (s_chmu.savedSlot >= 0) std::swap(s_frames[s_chmu.savedSlot], s_spare);
  s_chmu.changedBuffers = true;
  for (int i = 0; i < count; ++i) {
    Frame& frame = s_frames[i];
    if (frame.capacity < capacity) {
      free(frame.pixels);
      frame.pixels = (uint16_t*)heap_caps_malloc((size_t)capacity * 2, MALLOC_CAP_SPIRAM);
      frame.capacity = frame.pixels ? capacity : 0;
    }
    if (!frame.pixels) break;
    s_decodePixels = frame.pixels;
    memset(s_decodePixels, 0, cropBytes);
    if (radarPng.openRAM(CHMU_AnimData(i), CHMU_AnimSize(i), pngDraw) != PNG_SUCCESS) break;
    const int decoded = radarPng.decode(nullptr, 0);
    radarPng.close();
    if (decoded != PNG_SUCCESS) break;
    frame.name = CHMU_AnimName(i);
    ++s_chmu.count;
  }
  if (s_chmu.count == count)
    s_decodedChmu = {s_chmu.lat, s_chmu.lon, s_chmu.range, true};
}

static void publishChmu() {
  const bool ok = s_chmu.count > 0 || s_chmu.unchanged;
  if (s_chmu.count > 0) {
    const int width = cropW(s_chmu.view.crop), height = cropH(s_chmu.view.crop);
    if (!s_frameCount || width != cropW(s_view.crop) || height != cropH(s_view.crop))
      updateCropMapping(width, height);
    s_view = s_chmu.view;
    s_frameCount = s_chmu.count;
  } else if (s_chmu.changedBuffers && s_chmu.savedSlot >= 0) {
    std::swap(s_frames[s_chmu.savedSlot], s_spare);
    std::swap(s_frames[0], s_frames[s_chmu.savedSlot]);
    s_frameCount = 1;
    s_curFrame = 0;
  }
  if (ok) s_curFrame = 0;
  s_loadingPixels = nullptr;
  s_loading = false;
  s_wide = s_chmu.wide;
  s_lastFail = !ok;
  s_status = (ok || s_frameCount > 0) ? T(S_OK) : T(s_wide ? S_FRAME_WIDE : S_ERROR);
  s_gap = false;
  s_lastStep = millis();
  if (s_chmu.fetch) s_lastFetch = s_lastStep;
  Status_Set(ST_RADAR, "%s: %s (%d frames)", CHMU_Masked() ? "CHMU masked" : "CHMU",
             ok ? "OK" : "error", s_frameCount);
  s_chmuChanged = true;
}

static bool queueChmu(bool fetch) {
  if (s_chmuJob.busy()) return false;
  const int slot = s_frameCount - 1;
  s_chmu.lat = Settings_Lat();
  s_chmu.lon = Settings_Lon();
  s_chmu.range = currentRange();
  s_chmu.fetch = fetch;
  s_chmu.savedSlot = slot;
  s_loadingPixels = slot >= 0 ? s_frames[slot].pixels : nullptr;
  s_loadingName = slot >= 0 ? s_frames[slot].name : String();
  if (!s_chmuJob.submit(buildChmu, publishChmu)) return false;
  s_loading = true;
  s_needRebuild = false;
  return true;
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
    borderProject(Settings_Lat(), Settings_Lon(), &px, &py);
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
  // The palette must match the source on screen - the same yellow means 40 dBZ
  // on one scale and 35 on the other - so each brings its own table and says
  // which one you are reading. RainViewer's is "Universal Blue", the only
  // scheme their API offers, from their published dBZ table; the mm/h column is
  // the Marshall-Palmer conversion (Z = 200 R^1.6) that the CHMU scale also
  // uses, so both read alike.
  if (Settings_MeteoLegend()) {
    static const uint16_t COL_CHMU[6] = { 0xA000, 0xF800, 0xFC20, 0xE6E0, 0x05E0, 0x001F };
    // Read off the CHMU scale (scl-dbzmmh.png) and checked against real
    // frames: these six colours ARE 56, 52, 44, 36, 24 and 12 dBZ. Up to 0.8.4
    // the labels said 46 / 40 / 32 / 20 for the lower four, which put light rain
    // (blue, 12 dBZ) at the 20 dBZ the storm watch triggers on. mm/h by the
    // same Marshall-Palmer conversion as before.
    static const char*    LBL_CHMU[6] = { ">56 / >100", "52 / 65", "44 / 21",
                                          "36 / 6.5", "24 / 1.2", "12 / 0.2" };
    // #ffaaff  #c10000  #ff4400  #ffaa00  #005588  #00a3e0
    static const uint16_t COL_RV[6]   = { 0xFD5F, 0xC000, 0xFA20, 0xFD40, 0x02B1, 0x051C };
    static const char*    LBL_RV[6]   = { ">55 / >100", "50 / 49", "45 / 24",
                                          "40 / 12", "30 / 2.7", "20 / 0.7" };

    const bool rv = rvMode();
    const uint16_t*    col = rv ? COL_RV : COL_CHMU;
    const char* const* lbl = rv ? LBL_RV : LBL_CHMU;

    const int lx = 30, ly = 142, boxW = 96, boxH = 22 + 6 * 13 + 2;
    gfx->fillRect(lx - 2, ly - 2, boxW, boxH, C_BLACK);   // readability backing
    gfx->setTextSize(1);
    gfx->setTextColor(rv ? C_CYAN : C_GREEN);
    // The masked composite uses the same scale; only the paler "does not reach
    // the ground" variants are extra, and those are explained in the web UI.
    gfx->setCursor(lx, ly); gfx->print(rv ? "RainViewer" : (CHMU_Masked() ? "CHMU masked" : "CHMU"));
    gfx->setTextColor(C_GRAY);
    gfx->setCursor(lx, ly + 10); gfx->print("dBZ / mm/h");
    for (int i = 0; i < 6; i++) {
      int ry = ly + 22 + i * 13;
      gfx->fillRect(lx, ry, 9, 9, col[i]);
      gfx->drawRect(lx, ry, 9, 9, C_DKGRAY);
      gfx->setTextColor(C_WHITE);
      gfx->setCursor(lx + 13, ry + 1); gfx->print(lbl[i]);
    }
  }

  // Clock + outside temperature, directly under the screen-selector dots.
  UI_DrawStatusLine(LY_STATUS);

  // Animation indicator - dots + the frame's time label. Moved down to make
  // room for the status line above it: dots at y=62, label at y=74.
  {
    int have = srcCount();
    int n = have > 0 ? have : 1;
    int minAgo = srcMinutesAgo(clampI(s_curFrame, 0, n - 1), n);
    char lbl[28];
    String hhmm = (have > 0) ? srcTimeText(clampI(s_curFrame, 0, have - 1)) : String("");
    if (minAgo <= 0) snprintf(lbl, sizeof(lbl), "%s  %s", T(S_NOW), hhmm.c_str());
    else             snprintf(lbl, sizeof(lbl), "-%d %s  %s", minAgo, T(S_MIN), hhmm.c_str());
    gfx->fillRect(CX - 70, LY_SUB, 140, 34, C_BLACK);   // backing
    int gap = 16, totalW = (n - 1) * gap, sx0 = CX - totalW / 2, dy = LY_SUB + 10;
    for (int i = 0; i < n; i++) {
      int x = sx0 + i * gap;
      if (i == clampI(s_curFrame, 0, n - 1)) gfx->fillCircle(x, dy, 4, C_YELLOW);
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
  if (isWholeCz())      snprintf(rbuf, sizeof(rbuf), "%s", T(S_WHOLE_CZ));
  else if (rvMode())    snprintf(rbuf, sizeof(rbuf), "%.0f %s",
                                 RainViewer_EffectiveRadiusKm(), T(S_KM));
  else                  snprintf(rbuf, sizeof(rbuf), "%.0f %s", currentRange(), T(S_KM));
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
  if (isWholeCz())   snprintf(out, cap, "%s", T(S_WHOLE_CZ));
  else if (rvMode()) snprintf(out, cap, "%.0f %s", RainViewer_EffectiveRadiusKm(), T(S_KM));
  else               snprintf(out, cap, "%.0f %s", currentRange(), T(S_KM));
}

void ScreenWeather_Enter() {
  // Restore the last range. Do NOT force a rebuild here: a range change already
  // sets s_needRebuild in ScreenWeather_ChangeRange(), and the very first load
  // is handled by the s_frameCount == 0 branch in Tick(). Forcing it would
  // re-decode all six PNGs on every visit to this screen.
  uint8_t saved = Settings_MeteoRange();
  if (saved >= RANGE_COUNT) saved = 1;             // guard against a stale value
  if (saved != s_rangeIdx) {                       // only when it actually differs
    s_rangeIdx = saved;
    s_needRebuild = true;
  }
  s_lastStep = millis();
  s_gap = false;
  s_curFrame = 0;
}

void ScreenWeather_ChangeRange(int dir) {
  s_rangeIdx = (s_rangeIdx + dir + RANGE_COUNT) % RANGE_COUNT;
  Settings_SetMeteoRange(s_rangeIdx);   // remember across restarts (debounced)
  s_needRebuild = true;   // re-crop the frames on the next tick
  if (rvMode()) {
    // A different range means a different zoom, so every tile has to come down
    // again. Begin() notices the change and restarts the incremental fetch.
    s_curFrame = 0;
    s_gap = false;
    RainViewer_Begin(Settings_Lat(), Settings_Lon(), currentRange(), CHMU_ANIM_MAX);
  }
}

// RainViewer fetches incrementally - one tile per call - so the loop stays
// responsive and the newest frame appears within a couple of seconds instead of
// after the whole animation has downloaded.
static bool tickRainViewer() {
  unsigned long now = millis();
  float rng = currentRange();

  RainViewer_Begin(Settings_Lat(), Settings_Lon(), rng, CHMU_ANIM_MAX);

  if (RainViewer_Busy()) {
    s_loading = true;
    return RainViewer_Step();
  }
  if (s_loading) {
    s_loading = false;
    s_lastFail = RainViewer_Failed() || RainViewer_Count() == 0;
    s_lastFetch = now;
    s_curFrame = 0;
    s_gap = false;
    s_lastStep = now;
    Status_Set(ST_RADAR, s_lastFail ? "RainViewer: error"
                                    : "RainViewer: %d frames", RainViewer_Count());
    return true;
  }

  // Nothing came back last time. RainViewer_Begin() will not re-arm on its own
  // - the view has not changed - so without this the radar stayed empty until
  // the range was changed or the device rebooted.
  if (s_lastFail && RainViewer_Count() == 0 && (now - s_lastFetch >= RADAR_RETRY_MS)) {
    RainViewer_Refresh();
    s_loading   = true;
    s_lastFetch = now;
    return true;
  }

  const int n = RainViewer_Count();
  if (n <= 0) return false;

  // Refresh only during the pause at the end of a cycle, so the animation never
  // changes under itself halfway through.
  if (s_gap && (now - s_lastFetch >= 300000UL)) {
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
  if (WiFi.status() != WL_CONNECTED) { s_status = T(S_WIFI_WAIT); return false; }
  if (rvMode()) return tickRainViewer();
  unsigned long now = millis();

  if (s_chmuChanged) {
    s_chmuChanged = false;
    return true;
  }
  if (s_chmuJob.busy()) return false;
  if (s_needRebuild && s_frameCount > 0) return queueChmu(false);
  if (s_frameCount == 0) {
    if (s_lastFail && now - s_lastFetch < RADAR_RETRY_MS) return false;
    return queueChmu(true);
  }
  if (s_gap && now - s_lastFetch >= 300000UL) return queueChmu(true);

  // Animation step.
  if (s_gap) {
    if (now - s_gapStart >= 5000UL) { s_gap = false; s_curFrame = 0; s_lastStep = now; return true; }
    return false;
  }
  if (now - s_lastStep >= 500UL) {
    s_lastStep = now;
    s_curFrame++;
    if (s_curFrame >= s_frameCount) { s_curFrame = s_frameCount - 1; s_gap = true; s_gapStart = now; }
    return true;
  }
  return false;
}

void ScreenWeather_Draw() {
  gfx->fillScreen(C_BLACK);
  Layout_Begin();

  // Chrome owns its lines before the map draws a single city label.
  Layout_ReserveBand(LY_DOTS - 6, 12);
  Layout_ReserveBand(LY_STATUS - 3, 22);
  Layout_ReserveBand(LY_SUB, 22);            // frame dots
  Layout_ReserveBand(LY_LEGEND - 2, 12);     // frame time label
  Layout_ReserveBand(LY_NOTE - 2, 12);       // loading / stale note
  Layout_ReserveBand(LY_RANGE - 4, 24);
  Layout_ReserveBand(LY_RANGE_DOTS - 6, 12);
  // The precipitation legend down the left-hand side. Not reserved when it is
  // switched off - otherwise turning it off would free the pixels but still
  // push the map labels away from them.
  if (Settings_MeteoLegend()) Layout_Reserve(28, 140, 100, 22 + 6 * 13 + 6);

  const int have = srcCount();
  if (have == 0) {
    // Nothing to show yet - the very first load, or every attempt so far has
    // failed. Once there is a frame we never come back here.
    UI_TextCentered(T(S_METEORADAR), LCD_HEIGHT / 2 - 20, C_WHITE, 2);
    const char* msg = (s_loading || RainViewer_Busy()) ? T(S_LOADING)
                    : s_wide ? T(S_FRAME_WIDE)
                             : s_status.c_str();
    UI_TextCentered(msg, LCD_HEIGHT / 2 + 6, C_YELLOW, 2);
    return;
  }

  int f = clampI(s_curFrame, 0, have - 1);
  uint16_t* dst = static_cast<Canvas16*>(gfx)->getFramebuffer();
  if (dst) {
    if (rvMode()) blitRainViewer(dst, RainViewer_Frame(f));
    else          blitCrop(dst, s_loading ? s_loadingPixels : s_frames[f].pixels);
  }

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
    if (rvMode()) {
      RainViewer_Window(&lat0, &lat1, &lon0, &lon1);
    } else {
      lat1 = yToLat(s_view, s_view.crop.y1); lat0 = yToLat(s_view, s_view.crop.y2);   // y grows south
      lon0 = xToLon(s_view, s_view.crop.x1); lon1 = xToLon(s_view, s_view.crop.x2);
    }
    float mLat = (lat1 - lat0) * 0.1f, mLon = (lon1 - lon0) * 0.1f;
    lat0 -= mLat; lat1 += mLat; lon0 -= mLon; lon1 += mLon;

    EuBorder_Draw(borderProject, C_GRAY, lat0, lat1, lon0, lon1);

    float rng = rvMode() ? RainViewer_EffectiveRadiusKm() : currentRange();
    // Careful: range 0 means the WHOLE COUNTRY, not a tiny one - comparing it
    // numerically would light up every village on the widest view of all.
    bool    showFull = !isWholeCz() && (rng <= 50.0f);
    uint8_t maxTier;
    // Tier 3 pulls in the Czech district towns, which is what makes the map
    // over the republic look like it used to. Wider views drop back to tier 2,
    // otherwise the country turns into a wall of labels.
    if      (isWholeCz())   maxTier = 2;
    else if (rng <= 100.0f) maxTier = 3;
    else                    maxTier = 2;
    EuBorder_DrawCities(borderProject, CX, CY, DISP_R, C_WHITE, C_CYAN,
                        showFull, maxTier, lat0, lat1, lon0, lon1);
  }

  // Thin ring marking the edge of the round display.
  gfx->drawCircle(CX, CY, DISP_R, C_DKGRAY);

  drawOverlay();
}
