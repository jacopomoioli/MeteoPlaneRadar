// =============================================================================
//  MeteoPlaneRadar
//  tar1090 actual range outline (data/outline.json).
//
//  tar1090 writes one point per bearing degree:
//    {"actualRange":{"last24h":{"points":[[lat,lon,alt], ...]}}}
//  The ring is drawn on the aircraft radar when the active feed is tar1090.
// =============================================================================
#include "RangeOutline.h"
#include "Config.h"
#include "FeedJobs.h"
#include "Net.h"
#include "NetSink.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>

namespace {
constexpr int MAX_POINTS = 720;              // tar1090 normally sends 360
constexpr size_t MAX_BODY = 64 * 1024;       // plenty for ~360 points
constexpr size_t URL_MAX = TAR1090_URL_MAX + 32;
constexpr unsigned long PERIOD_MS = 60000UL; // outline changes slowly
constexpr unsigned long RETRY_MS = 60000UL;

struct Point {
  float lat;
  float lon;
};

Point* s_points = nullptr;       // visible to the UI task
Point* s_scratch = nullptr;      // worker writes here
char* s_body = nullptr;          // PSRAM response buffer
int s_count = 0;
bool s_changed = false;
uint32_t s_generation = 0;
char s_currentUrl[URL_MAX] = "";
unsigned long s_dueAt = 0;

FeedJob s_job;
struct Request {
  char url[URL_MAX];
  uint32_t generation;
  bool ok;
  int count;
};
Request s_request;

bool ensureBuffers() {
  if (!s_points)
    s_points = static_cast<Point*>(
        heap_caps_calloc(MAX_POINTS, sizeof(Point), MALLOC_CAP_SPIRAM));
  if (!s_scratch)
    s_scratch = static_cast<Point*>(
        heap_caps_calloc(MAX_POINTS, sizeof(Point), MALLOC_CAP_SPIRAM));
  if (!s_body)
    s_body = static_cast<char*>(heap_caps_malloc(MAX_BODY, MALLOC_CAP_SPIRAM));
  return s_points && s_scratch && s_body;
}

bool takeChanged() {
  const bool changed = s_changed;
  s_changed = false;
  return changed;
}

bool parseOutline(const char* body, size_t len, Point* out, int* outCount) {
  // Keep only the point arrays, not the rest of the response.
  JsonDocument filter;
  filter["actualRange"]["last24h"]["points"][0][0] = true;
  filter["actualRange"]["last24h"]["points"][0][1] = true;
  filter["points"][0][0] = true;
  filter["points"][0][1] = true;

  JsonDocument doc;
  const DeserializationError err =
      deserializeJson(doc, body, len, DeserializationOption::Filter(filter));
  if (err) {
    Serial.printf("OUTLINE: JSON %s\n", err.c_str());
    return false;
  }

  JsonArrayConst points = doc["actualRange"]["last24h"]["points"].as<JsonArrayConst>();
  if (points.isNull()) points = doc["points"].as<JsonArrayConst>();
  if (points.isNull()) {
    Serial.println("OUTLINE: no points");
    return false;
  }
  if (points.size() > static_cast<size_t>(MAX_POINTS)) {
    Serial.printf("OUTLINE: %u points, limit %d\n", (unsigned)points.size(), MAX_POINTS);
    return false;
  }

  int n = 0;
  for (JsonVariantConst item : points) {
    JsonArrayConst point = item.as<JsonArrayConst>();
    if (point.isNull() || point.size() < 2) continue;
    const float lat = point[0].as<float>();
    const float lon = point[1].as<float>();
    if (!isfinite(lat) || !isfinite(lon) ||
        lat < -90.0f || lat > 90.0f || lon < -180.0f || lon > 180.0f) continue;
    out[n++] = {lat, lon};
  }
  if (n < 3) {
    Serial.printf("OUTLINE: only %d valid points\n", n);
    return false;
  }
  *outCount = n;
  return true;
}

bool fetchOutline() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("OUTLINE: no WiFi");
    return false;
  }
  if (!Net_HeapOk("OUTLINE")) {
    Serial.println("OUTLINE: low memory");
    return false;
  }
  if (!ensureBuffers()) {
    Serial.println("OUTLINE: no PSRAM");
    return false;
  }

  const bool tls = strncmp(s_request.url, "https://", 8) == 0;
  WiFiClient plainClient;
  WiFiClientSecure tlsClient;
  if (tls) {
    tlsClient.setInsecure();
    tlsClient.setHandshakeTimeout(NET_TLS_HANDSHAKE_S);
  }
  WiFiClient& client = tls ? static_cast<WiFiClient&>(tlsClient)
                           : static_cast<WiFiClient&>(plainClient);

  HTTPClient http;
  http.setConnectTimeout(6000);
  http.setTimeout(10000);
  http.setReuse(false);
  if (!http.begin(client, s_request.url)) {
    Serial.println("OUTLINE: begin failed");
    return false;
  }
  http.setUserAgent(HTTP_USER_AGENT);
  http.addHeader("Accept", "application/json");

  const int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("OUTLINE: HTTP %d\n", code);
    http.end();
    return false;
  }
  const long len = Net_ReadBody(http, reinterpret_cast<uint8_t*>(s_body), MAX_BODY,
                                "OUTLINE", nullptr);
  http.end();
  if (len <= 0) {
    Serial.println("OUTLINE: body read failed");
    return false;
  }
  return parseOutline(s_body, static_cast<size_t>(len), s_scratch, &s_request.count);
}
}  // namespace

bool RangeOutline_OutlineUrl(const char* aircraftUrl, char* out, size_t cap) {
  if (!aircraftUrl || !*aircraftUrl || !out || cap < 2) return false;
  const char* scheme = strstr(aircraftUrl, "://");
  if (!scheme) return false;
  const char* path = strchr(scheme + 3, '/');
  if (!path) return false;
  const char* slash = strrchr(path, '/');
  if (!slash) return false;

  const size_t prefixLength = static_cast<size_t>(slash - aircraftUrl) + 1;
  static constexpr char tail[] = "outline.json";
  if (prefixLength + sizeof(tail) > cap) return false;
  memcpy(out, aircraftUrl, prefixLength);
  memcpy(out + prefixLength, tail, sizeof(tail));
  return true;
}

void RangeOutline_Reset() {
  ++s_generation;
  s_count = 0;
  s_changed = true;
  s_currentUrl[0] = '\0';
  s_dueAt = 0;
}

bool RangeOutline_Tick(bool enabled, const char* aircraftUrl, bool tar1090Source) {
  char outlineUrl[URL_MAX] = "";
  if (!RangeOutline_OutlineUrl(aircraftUrl, outlineUrl, sizeof(outlineUrl)))
    outlineUrl[0] = '\0';

  if (strcmp(outlineUrl, s_currentUrl) != 0) {
    strncpy(s_currentUrl, outlineUrl, sizeof(s_currentUrl) - 1);
    s_currentUrl[sizeof(s_currentUrl) - 1] = '\0';
    ++s_generation;
    if (s_count) {
      s_count = 0;
      s_changed = true;
    }
    s_dueAt = 0;
  }

  if (!enabled || !tar1090Source || !outlineUrl[0] || s_job.busy())
    return takeChanged();

  const unsigned long now = millis();
  if (static_cast<long>(now - s_dueAt) < 0) return takeChanged();
  if (!ensureBuffers()) {
    s_dueAt = now + RETRY_MS;
    return takeChanged();
  }

  strncpy(s_request.url, outlineUrl, sizeof(s_request.url) - 1);
  s_request.url[sizeof(s_request.url) - 1] = '\0';
  s_request.generation = s_generation;
  s_request.ok = false;
  s_request.count = 0;
  const bool submitted = s_job.submit(
      [] { s_request.ok = fetchOutline(); },
      [] {
        if (s_request.generation != s_generation) return;
        if (s_request.ok && s_request.count >= 3) {
          memcpy(s_points, s_scratch, static_cast<size_t>(s_request.count) * sizeof(Point));
          s_count = s_request.count;
          s_changed = true;
          s_dueAt = millis() + PERIOD_MS;
          Serial.printf("OUTLINE: %d points\n", s_count);
        } else {
          s_dueAt = millis() + RETRY_MS;
        }
      });
  if (!submitted) s_dueAt = now + RETRY_MS;
  return takeChanged();
}

int RangeOutline_PointCount() { return s_count; }

bool RangeOutline_Point(int index, float* lat, float* lon) {
  if (index < 0 || index >= s_count || !s_points) return false;
  if (lat) *lat = s_points[index].lat;
  if (lon) *lon = s_points[index].lon;
  return true;
}
