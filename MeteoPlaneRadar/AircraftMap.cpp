#include "AircraftMap.h"
#include "DisplaySync.h"
#include "FeedJobs.h"
#include "MapCache.h"
#include "MapProjection.h"
#include "Net.h"
#include "Outside.h"
#include "RadarPng.h"
#include "Settings.h"
#include <WiFi.h>
#include <ctype.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <time.h>

namespace {
constexpr int SIDE = 480, TILE = 256;
constexpr size_t PNG_CAP = 64 * 1024;
constexpr uint32_t MAX_AGE = 30 * 86400UL;
constexpr uint32_t RETRY_MS = 60000;

// Only resolved styles enter the cache. Automatic shares the two manual views.
MapKey view(int range) {
  int style = Settings_MapStyle();
  if (style == MAP_STYLE_AUTOMATIC)
    style = Settings_IsNight() ? MAP_STYLE_DARK_MATTER : MAP_STYLE_POSITRON;
  if (style > MAP_STYLE_VOYAGER) style = MAP_STYLE_DARK_MATTER;
  return {Settings_Lat(), Settings_Lon(), range, Settings_TopBearing(), style};
}

bool sameViewport(const MapKey& a, const MapKey& b) {
  return a.lat == b.lat && a.lon == b.lon && a.rangeKm == b.rangeKm &&
         a.bearing == b.bearing;
}

bool same(const MapKey& a, const MapKey& b) {
  return sameViewport(a, b) && a.style == b.style;
}

// Only complete frames are visible.
uint16_t* visible;
MapKey shown;
uint32_t savedAt;
bool changed;
FeedJob job;
uint32_t failedAt;
bool failed;

// Owned by the worker from submit to publish. One tile per submission lets
// aircraft requests run between tiles, and limits work after changing range.
MapKey request;
String requestKey;
MapProjection projection;
uint16_t* frame;
uint16_t* tile;
int rows;
int tx, ty;
uint32_t timestamp;
enum class Step { Load, Render, Complete, Failed, Rejected };
Step step;

uint16_t* pixels(int side) {
  return static_cast<uint16_t*>(heap_caps_calloc(side * side, sizeof(uint16_t), MALLOC_CAP_SPIRAM));
}

int drawRow(PNGDRAW* row) {
  if (row->iWidth != TILE || row->y != rows || rows >= TILE) return 0;
  radarPng.getLineAsRGB565(row, tile + rows * TILE, PNG_RGB565_LITTLE_ENDIAN, 0);
  ++rows;
  return 1;
}

bool download() {
  char url[128];
  const int wrapped = tx & ((1 << projection.zoom) - 1);
  const char* style = request.style == MAP_STYLE_POSITRON ? "light_nolabels" :
                      request.style == MAP_STYLE_VOYAGER ? "voyager_nolabels" : "dark_nolabels";
  snprintf(url, sizeof(url), "https://basemaps.cartocdn.com/rastertiles/%s/%d/%d/%d.png?key=",
           style, projection.zoom, wrapped, ty);
  String endpoint(url);
  endpoint.reserve(strlen(url) + 3 * requestKey.length());
  for (const char* p = requestKey.c_str(); *p; ++p) {
    const unsigned char c = *p;
    const size_t before = endpoint.length();
    const bool plain = isalnum(c) || strchr("-._~", c);
    if (plain) {
      endpoint += (char)c;
    } else {
      constexpr char hex[] = "0123456789ABCDEF";
      endpoint += '%';
      endpoint += hex[c >> 4];
      endpoint += hex[c & 15];
    }
    if (endpoint.length() != before + (plain ? 1 : 3)) return false;
  }
  auto* png = static_cast<uint8_t*>(heap_caps_malloc(PNG_CAP, MALLOC_CAP_SPIRAM));
  if (!png) return false;
  size_t len = 0;
  String etag;
  bool ok = Net_GetBinary(endpoint.c_str(), png, PNG_CAP, &len,
                          "Aircraft map", true, 5000, HTTP_USER_AGENT, &etag);
  // CARTO returns a valid HTTP 200 PNG for an invalid key, with a watermark ETag.
  if (ok && strstr(etag.c_str(), "\"wm-")) {
    Serial.println("Aircraft map: CARTO rejected the Basemaps API key");
    step = Step::Rejected;
    ok = false;
  }
  if (ok && radarPng.openRAM(png, len, drawRow) == PNG_SUCCESS) {
    rows = 0;
    ok = radarPng.getWidth() == TILE && radarPng.getHeight() == TILE &&
         radarPng.decode(nullptr, PNG_CHECK_CRC) == PNG_SUCCESS && rows == TILE;
    radarPng.close();
  } else {
    ok = false;
  }
  free(png);
  return ok;
}

bool renderTile() {
  bool loaded = false;
  for (int y = 2; y <= 478; ++y) {
    const int dy = y - 240;
    const int span = (int)sqrtf(238 * 238 - dy * dy);
    for (int x = 240 - span; x <= 240 + span; ++x) {
      int u, v;
      projection.sample(x, y, u, v);
      u -= tx * TILE;
      v -= ty * TILE;
      if ((unsigned)u >= TILE || (unsigned)v >= TILE) continue;
      // Corner tiles outside the round viewport need no request.
      if (!loaded) {
        if (!tile || !download()) return false;
        loaded = true;
      }
      frame[y * SIDE + x] = tile[v * TILE + u];
    }
  }
  return true;
}

void work() {
  if (step == Step::Load) {
    frame = pixels(SIDE);
    if (!frame) {
      step = Step::Failed;
    } else if (MapCache_Load(request, frame, timestamp)) {
      step = Step::Complete;
    } else {
      free(frame);
      frame = nullptr;
      step = Step::Render;
    }
    return;
  }
  if (!frame) frame = pixels(SIDE);
  if (!frame) {
    step = Step::Failed;
    return;
  }
  tile = pixels(TILE);
  const bool ok = renderTile();
  free(tile);
  tile = nullptr;
  if (!ok) {
    if (step != Step::Rejected) step = Step::Failed;
    return;
  }
  if (++tx > projection.right) {
    tx = projection.left;
    ++ty;
  }
  if (ty > projection.bottom) {
    timestamp = time(nullptr);
    DisplaySync::savingMap.store(true);
    const bool saved = MapCache_Save(request, frame, timestamp);
    DisplaySync::savingMap.store(false);
    DisplaySync::request();
    if (!saved)
      Serial.println("Aircraft map: using RAM only");
    step = Step::Complete;
  }
}

void publish() {
  if (step == Step::Complete) {
    // A style or key may have changed while the worker was finishing a tile.
    if (!Settings_OnlineMap() || requestKey != Settings_CartoApiKey() ||
        !same(request, view(request.rangeKm))) {
      free(frame);
      frame = nullptr;
      step = Step::Load;
      return;
    }
    free(visible);
    visible = frame;
    frame = nullptr;
    shown = request;
    savedAt = timestamp;
    changed = true;
  } else if (step == Step::Failed) {
    // Keep successfully composited tiles and resume at the failed one.
    step = Step::Render;
    failed = true;
    failedAt = millis();
  } else if (step == Step::Rejected) {
    free(frame);
    frame = nullptr;
  }
}
}  // namespace

const uint16_t* AircraftMap_Frame(int rangeKm) {
  return Settings_OnlineMap() && requestKey == Settings_CartoApiKey() &&
         sameViewport(shown, view(rangeKm)) ? visible : nullptr;
}

bool AircraftMap_IsLight(int rangeKm) {
  return shown.style != MAP_STYLE_DARK_MATTER && AircraftMap_Frame(rangeKm) != nullptr;
}

bool AircraftMap_Tick(int rangeKm) {
  if (job.busy()) return false;
  bool redraw = changed;
  changed = false;
  if (!Settings_OnlineMap() || !Settings_HasCartoApiKey()) {
    redraw |= visible != nullptr;
    if (frame) free(frame);
    if (visible) free(visible);
    frame = visible = nullptr;
    request = {};
    requestKey = "";
    return redraw;
  }
  const MapKey wanted = view(rangeKm);
  const bool keyChanged = requestKey != Settings_CartoApiKey();
  if (keyChanged || !same(request, wanted)) {
    redraw |= visible != nullptr;
    free(frame);
    frame = nullptr;
    // Retain a complete, aligned background until its replacement is ready.
    // Never show it at a different scale, location, bearing or with a new key.
    if (keyChanged || !sameViewport(shown, wanted)) {
      free(visible);
      visible = nullptr;
    }
    failed = false;
    request = wanted;
    requestKey = Settings_CartoApiKey();
    step = Step::Load;
  }
  if (step == Step::Rejected) return redraw;
  if (failed && millis() - failedAt < RETRY_MS) return redraw;
  failed = false;
  if (step == Step::Complete) {
    if (!Outside_TimeValid() || time(nullptr) < (time_t)savedAt + MAX_AGE) return redraw;
    free(visible);
    visible = nullptr;
    redraw = true;
    step = Step::Render;
  }
  if (step == Step::Render && (WiFi.status() != WL_CONNECTED || !Outside_TimeValid()))
    return redraw;
  if (step == Step::Render && !frame) {
    if (!projection.init(wanted.lat, wanted.lon, rangeKm, wanted.bearing)) {
      failed = true;
      failedAt = millis();
      return redraw;
    }
    tx = projection.left;
    ty = projection.top;
  }
  job.submit(work, publish);
  return redraw || keyChanged;
}
