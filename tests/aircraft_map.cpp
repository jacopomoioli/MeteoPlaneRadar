#include "AircraftMap.h"
#include "DisplaySync.h"
#include "FeedJobs.h"
#include "MapCache.h"
#include "MapProjection.h"
#include "Net.h"
#include "RadarPng.h"
#include "Settings.h"
#include <WiFi.h>
#include <cassert>
#include <ctime>

PNG radarPng;
static bool enabled = false, fail = false;
static uint8_t style = 0;
static bool night = false;
uint8_t Settings_MapStyle() { return style; }
bool Settings_IsNight() { return night; }
static const char* key = "";
const char* Settings_CartoApiKey() { return key; }
bool Settings_HasCartoApiKey() { return *key; }
static int bearing = 37, downloads, saves;
struct Snapshot {
  MapKey key;
  uint32_t savedAt;
  uint16_t pixels[480 * 480];
};
static Snapshot cache[2];
bool Settings_OnlineMap() { return enabled; }
double Settings_Lat() { return 45; }
double Settings_Lon() { return 179.99; }
uint16_t Settings_TopBearing() { return bearing; }
bool Outside_TimeValid() { return true; }

static FeedJob* queued = nullptr;
static bool defer = false;
bool FeedJob::submit(void (*run)(), void (*complete)()) {
  if (defer) {
    assert(!queued && !pending);
    work = run;
    publish = complete;
    pending = true;
    queued = this;
    return true;
  }
  run();
  complete();
  return true;
}

void FeedJobs_Publish() {
  assert(queued && queued->pending);
  queued->work();
  queued->pending = false;
  queued->publish();
  queued = nullptr;
}

bool Net_GetBinary(const char* url, uint8_t*, size_t, size_t* length,
                   const char*, bool verify, uint32_t, const char* agent, String* etag) {
  assert(WiFi.online && verify && agent && *agent);
  int z, x, y;
  char name[32];
  assert(sscanf(url, "https://basemaps.cartocdn.com/rastertiles/%31[^/]/%d/%d/%d.png",
                name, &z, &x, &y) == 4);
  const char* expectedStyle = style == 2 ? "voyager_nolabels" :
                              style == 1 || (style == 3 && !night) ? "light_nolabels" :
                              "dark_nolabels";
  assert(!strcmp(name, expectedStyle));
  const char* expected = !strcmp(key, "invalid") ? "invalid" : "Test_123-Key%2B%3D";
  assert(strstr(url, ".png?key=") && !strcmp(strstr(url, "?key=") + 5, expected));
  *etag = !strcmp(key, "invalid") ? "\"wm-notice-dark\"" : "\"tile\"";
  assert(x >= 0 && x < (1 << z) && y >= 0 && y < (1 << z));
  ++downloads;
  *length = 1;
  return !fail;
}

bool MapCache_Load(const MapKey& key, uint16_t* pixels, uint32_t& stamp) {
  auto& slot = cache[key.style != 0];
  if (key.rangeKm != slot.key.rangeKm || key.bearing != slot.key.bearing ||
      key.style != slot.key.style) return false;
  memcpy(pixels, slot.pixels, sizeof(slot.pixels));
  stamp = slot.savedAt;
  return true;
}

bool MapCache_Save(const MapKey& key, const uint16_t* pixels, uint32_t stamp) {
  assert(DisplaySync::needed());
  assert(DisplaySync::needed());
  ++saves;
  auto& slot = cache[key.style != 0];
  slot.key = key;
  slot.savedAt = stamp;
  memcpy(slot.pixels, pixels, sizeof(slot.pixels));
  return true;
}

int main() {
  AircraftMap_Tick(25);
  assert(!downloads && !AircraftMap_Frame(25));
  enabled = true;
  for (int i = 0; i < 12; ++i) AircraftMap_Tick(25);
  assert(!downloads && !saves && !AircraftMap_Frame(25));
  key = "invalid";
  for (int i = 0; i < 12; ++i) AircraftMap_Tick(25);
  assert(downloads == 1 && !saves && !AircraftMap_Frame(25));
  key = "Test_123-Key+=";
  fail = true;
  for (int i = 0; i < 12; ++i) AircraftMap_Tick(25);
  assert(downloads == 2 && !saves && !AircraftMap_Frame(25));
  testMillis += 60001;
  fail = false;
  for (int i = 0; i < 12; ++i) AircraftMap_Tick(25);
  auto* frame = AircraftMap_Frame(25);
  assert(frame && saves == 1 && !AircraftMap_Frame(50));
  assert(DisplaySync::needed() && !DisplaySync::needed());
  MapProjection p;
  assert(p.init(Settings_Lat(), Settings_Lon(), 25, bearing));
  for (int y = 0; y < 480; ++y) {
    for (int x = 0; x < 480; ++x) {
      int u, v;
      p.sample(x, y, u, v);
      bool inside = (x - 240)*(x - 240) + (y - 240)*(y - 240) <= 238*238;
      assert(frame[y * 480 + x] == (inside ? (v & 255)*256 + (u & 255) : 0));
    }
  }
  WiFi.online = false;
  ++bearing;
  assert(!AircraftMap_Frame(25));
  AircraftMap_Tick(25);
  --bearing;
  const uint32_t fresh = cache[0].savedAt;
  AircraftMap_Tick(25);
  assert(AircraftMap_Frame(25));
  ++bearing;
  AircraftMap_Tick(25);
  --bearing;
  cache[0].savedAt = fresh - 31 * 86400;
  AircraftMap_Tick(25);
  AircraftMap_Tick(25);
  assert(!AircraftMap_Frame(25));
  WiFi.online = true;
  for (int i = 0; i < 12; ++i) AircraftMap_Tick(25);
  assert(saves == 2 && AircraftMap_Frame(25));
  assert(!AircraftMap_IsLight(25));
  style = 1;
  const auto* dark = AircraftMap_Frame(25);
  assert(dark && AircraftMap_Tick(25));
  assert(AircraftMap_Frame(25) == dark && !AircraftMap_IsLight(25));
  for (int i = 0; i < 12; ++i) AircraftMap_Tick(25);
  assert(AircraftMap_IsLight(25) && saves == 3 && cache[1].key.style == 1);
  const int warmDownloads = downloads;
  WiFi.online = false;
  style = 3;
  AircraftMap_Tick(25);
  assert(AircraftMap_IsLight(25));
  night = true;
  assert(AircraftMap_Tick(25));
  assert(AircraftMap_Frame(25) && !AircraftMap_IsLight(25));
  night = false;
  assert(AircraftMap_Tick(25));
  assert(AircraftMap_IsLight(25) && downloads == warmDownloads);
  style = 2;
  const auto* light = AircraftMap_Frame(25);
  AircraftMap_Tick(25);
  assert(AircraftMap_Frame(25) == light && AircraftMap_IsLight(25));
  WiFi.online = true;
  for (int i = 0; i < 12; ++i) AircraftMap_Tick(25);
  assert(AircraftMap_IsLight(25) && saves == 4 && cache[1].key.style == 2);
  // Changing styles while rendering must discard the partial frame.
  style = 1;
  AircraftMap_Tick(25);
  AircraftMap_Tick(25);
  style = 0;
  AircraftMap_Tick(25);
  assert(AircraftMap_Frame(25) && !AircraftMap_IsLight(25) && saves == 4);
  // A queued cache hit for Voyager may finish after a switch to night mode.
  defer = true;
  style = 2;
  AircraftMap_Tick(25);
  style = 3;
  night = true;
  assert(!AircraftMap_Tick(25));
  FeedJobs_Publish();
  assert(AircraftMap_Frame(25) && !AircraftMap_IsLight(25));
  defer = false;
  assert(AircraftMap_Tick(25));
  assert(AircraftMap_Frame(25) && !AircraftMap_IsLight(25));
  key = "";
  assert(AircraftMap_Tick(25));
  assert(!AircraftMap_Frame(25));
  enabled = false;
  AircraftMap_Tick(25);
  assert(!AircraftMap_Frame(25));
}
