// MeteoPlaneRadar - vyvoj / development: chiptron.cz
// =============================================================================
//  MeteoPlaneRadar - meteoradar CHMU: latest composite for storm monitoring.
// =============================================================================
#include "CHMU.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "Config.h"
#include "TimeUtil.h"
#include "Outside.h"
#include "NetSink.h"
#include <string.h>      // strstr / memcmp

static const char* NAME_PREFIX = "pacz2gmaps3.z_max3d.";

// -----------------------------------------------------------------------------
//  Spolecne pomucky
// -----------------------------------------------------------------------------
static String extractTimestamp(const String& name) {
  int start = name.indexOf(NAME_PREFIX);
  if (start < 0) return "";
  int ds = start + strlen(NAME_PREFIX);
  if ((int)name.length() < ds + 13) return "";
  if (name[ds + 8] != '.') return "";
  String date = name.substring(ds, ds + 8);
  String hhmm = name.substring(ds + 9, ds + 13);
  for (unsigned i = 0; i < date.length(); i++) if (!isDigit(date[i])) return "";
  for (unsigned i = 0; i < hhmm.length(); i++) if (!isDigit(hhmm[i])) return "";
  return date + hhmm;   // YYYYMMDDHHMM
}

// The name carries a UTC timestamp; the label wants local time. The conversion
// deliberately does NOT look at the current clock - it turns the frame's own
// date into an epoch and lets the TZ rules decide CET or CEST for THAT date.
// Reading "now" instead used to put the labels an hour out whenever NTP had not
// answered yet, because the unset clock sits in January (CET) while the frame
// is from summer (CEST).
String CHMU_TimeTextFromName(const String& name) {
  String ts = extractTimestamp(name);
  if (ts.length() < 12) return "";
  int Y  = ts.substring(0, 4).toInt();
  int Mo = ts.substring(4, 6).toInt();
  int D  = ts.substring(6, 8).toInt();
  int hh = ts.substring(8, 10).toInt();
  int mm = ts.substring(10, 12).toInt();
  if (Y < 2000 || Mo < 1 || Mo > 12 || D < 1 || D > 31) return "";

  time_t utc = TimeUtil_UtcToEpoch(Y, Mo, D, hh, mm, 0);
  struct tm lt;
  localtime_r(&utc, &lt);
  char out[6];
  snprintf(out, sizeof(out), "%02d:%02d", lt.tm_hour, lt.tm_min);
  return String(out);
}

// Stahne dany PNG do zadaneho bufferu. Vraci true a naplni *outSize.
static bool downloadNameTo(const String& name, uint8_t* buf, size_t cap, size_t* outSize) {
  *outSize = 0;
  if (!buf) return false;
  if (!Net_HeapOk("CHMU")) return false;
  String url = String(CHMU_INDEX_URL) + name;
  WiFiClientSecure client; client.setInsecure();
  client.setHandshakeTimeout(NET_TLS_HANDSHAKE_S);
  HTTPClient http;
  http.setConnectTimeout(6000);   // TCP connect only, NOT the TLS handshake
  http.setTimeout(15000);
  if (!http.begin(client, url)) return false;
  if (http.GET() != HTTP_CODE_OK) { http.end(); return false; }
  int total = http.getSize();
  if (total > (int)cap) { http.end(); return false; }
  long got = Net_ReadBody(http, buf, cap, "CHMU");
  http.end();
  if (got < 0) return false;

  // A PNG that is not a PNG means we were handed an error page or something
  // re-encoded in transit. Checking the signature here stops the decoder from
  // being fed rubbish and drawing a corrupt frame over a good radar image.
  if (got < 8 || memcmp(buf, "\x89PNG\r\n\x1a\n", 8) != 0) {
    Serial.printf("CHMU: %s is not a PNG (%ld B)\n", name.c_str(), got);
    return false;
  }
  *outSize = (size_t)got;
  return true;
}

// -----------------------------------------------------------------------------
//  Index directory listing
//
//  Scanned as it arrives, never stored. Reading it into a buffer first put a
//  ceiling on it, and the radar stopped updating the day the listing grew past
//  that. NetScanSink keeps the chunked decoding of writeToStream() and hands
//  the scan a sliding window, so nothing here grows with the listing. Windows
//  overlap, so the scan below has to tolerate seeing a name twice.
// -----------------------------------------------------------------------------

struct LatestFrame { String name, timestamp; };
static void scanTop(const char* text, void* user) {
  auto& latest = *static_cast<LatestFrame*>(user);
  const char* pos = text;
  while (true) {
    const char* idx = strstr(pos, NAME_PREFIX); if (!idx) break;
    const char* end = strstr(idx, ".png");      if (!end) break;
    String name; name.concat(idx, (size_t)(end + 4 - idx));
    String ts = extractTimestamp(name);
    if (ts > latest.timestamp) { latest.name = name; latest.timestamp = ts; }
    pos = end + 4;
  }
}

static bool scanIndex(LatestFrame& latest) {
  if (!Net_HeapOk("CHMU")) return false;
  WiFiClientSecure client; client.setInsecure();
  client.setHandshakeTimeout(NET_TLS_HANDSHAKE_S);
  HTTPClient http;
  http.setConnectTimeout(6000);
  http.setTimeout(15000);
  static const char* WANTED[] = { "Date" };
  http.collectHeaders(WANTED, 1);
  if (!http.begin(client, CHMU_INDEX_URL)) return false;
  int code = http.GET();
  if (http.hasHeader("Date")) Outside_NoteHttpDate(http.header("Date").c_str());
  if (code != HTTP_CODE_OK) { http.end(); return false; }
  long ilen = Net_ScanBody(http, scanTop, &latest, "CHMU");
  http.end();
  return ilen > 0 && latest.name.length() > 0;
}

bool CHMU_FetchLatest(uint8_t* buf, size_t cap, size_t* outSize, String* name) {
  if (outSize) *outSize = 0;
  if (WiFi.status() != WL_CONNECTED || !buf) return false;
  LatestFrame latest;
  if (!scanIndex(latest)) return false;
  size_t sz = 0;
  if (!downloadNameTo(latest.name, buf, cap, &sz)) return false;
  if (outSize) *outSize = sz;
  if (name) *name = latest.name;
  return true;
}
