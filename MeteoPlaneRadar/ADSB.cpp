// =============================================================================
//  MeteoPlaneRadar
//  ADS-B client - fetching aircraft data from adsb.fi or tar1090.
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "ADSB.h"
#include "ADSBParser.h"
#include "AircraftTrails.h"
#include "Buzzer.h"
#include "FeedJobs.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>
#include "esp_heap_caps.h"   // PSRAM body buffer
#include "Outside.h"         // clock is seeded from the response header
#include "Status.h"          // one-line health note for the web status page
#include "Config.h"          // SQUAWK_*
#include "NetSink.h"        // chunked-safe body reader
#include "Settings.h"

static const float KM_PER_NM = 1.852f;

static Aircraft s_list[ADSB_MAX];   // last GOOD snapshot shown on screen
static int s_count = 0;
static uint32_t s_revision = 0;
static uint32_t s_requestGeneration = 0;
static FeedJob s_job;
static struct {
  double lat, lon;
  float radius;
  uint32_t generation;
  bool local;
  char url[TAR1090_URL_MAX + 1];
  void (*done)(bool);
  int count, code;
  long retryAfter;
  const char* status;
  bool backoff, ok;
} s_request;

uint32_t ADSB_Revision() { return s_revision; }
void ADSB_CancelRequest() { ++s_requestGeneration; }
// Scratch buffer we parse into. The visible list (s_list/s_count) is only
// overwritten once a fetch has fully and correctly parsed - so a truncated or
// otherwise broken JSON never blanks the radar, it just keeps the previous
// aircraft until the next good fetch.
static Aircraft s_tmp[ADSB_MAX];
static void (*s_poll)() = nullptr;

void ADSB_SetPollFn(void (*fn)()) { s_poll = fn; }

// --- Overload protection ---------------------------------------------------
static bool          s_everOk     = false;
static unsigned long s_lastOkMs   = 0;
struct RetryState {
  unsigned long blockUntil;
  bool blocked;
  uint8_t failCount;
};
static RetryState s_retry[2] = {};
static PlaneSource s_source = PLANE_SRC_ADSBFI;
static PlaneSource s_defaultSource = PLANE_SRC_ADSBFI;
static char s_tar1090Url[TAR1090_URL_MAX + 1] = "";

const char* ADSB_SourceName() { return s_source == PLANE_SRC_TAR1090 ? "tar1090" : "adsb.fi"; }
bool ADSB_SourceIsTar1090() { return s_source == PLANE_SRC_TAR1090; }

static void resetSnapshot() {
  ADSB_CancelRequest();
  ++s_revision;
  AircraftTrails_Clear();
  s_count = 0;
  s_everOk = false;
  Status_Set(ST_ADSB, "waiting for aircraft data");
}

void ADSB_ToggleSource() {
  s_source = s_source == PLANE_SRC_ADSBFI ? PLANE_SRC_TAR1090 : PLANE_SRC_ADSBFI;
  resetSnapshot();
}

bool ADSB_ApplySettings() {
  if (!Settings_PlaneTrailMin()) AircraftTrails_Clear();
  const PlaneSource previous = s_source;
  const PlaneSource configured = Settings_DefaultPlaneSource();
  if (configured != s_defaultSource) {
    s_defaultSource = configured;
    s_source = configured;
  }
  const char* url = Settings_Tar1090Url();
  const bool endpointChanged = strcmp(s_tar1090Url, url) != 0;
  if (endpointChanged) {
    strcpy(s_tar1090Url, url);
    s_retry[PLANE_SRC_TAR1090] = {};
  }
  if (s_source == previous && !(endpointChanged && s_source == PLANE_SRC_TAR1090)) return false;
  resetSnapshot();
  return true;
}

unsigned long ADSB_DataAgeMs() { return s_everOk ? millis() - s_lastOkMs : 0xFFFFFFFFUL; }
bool ADSB_DataStale()  { return ADSB_DataAgeMs() > ADSB_STALE_MS; }
bool ADSB_DataHidden() { return ADSB_DataAgeMs() > ADSB_HIDE_MS; }
unsigned long ADSB_PauseLeftMs() {
  RetryState& retry = s_retry[s_source];
  if (!retry.blocked) return 0;
  const long left = (long)(retry.blockUntil - millis());
  if (left <= 0) { retry.blocked = false; return 0; }
  return (unsigned long)left;
}

// One failed poll (after its attempts). retryAfterS > 0 = the server said so.
static void noteFailure(long retryAfterS, int code = 0) {
  RetryState& retry = s_retry[s_source];
  if (retry.failCount < 10) retry.failCount++;
  unsigned long pause = ADSB_BACKOFF_BASE_MS << (retry.failCount - 1);
  if (pause > ADSB_BACKOFF_MAX_MS) pause = ADSB_BACKOFF_MAX_MS;
  if (retryAfterS > 0) {
    if (retryAfterS > ADSB_RETRY_AFTER_MAX_S) retryAfterS = ADSB_RETRY_AFTER_MAX_S;
    if ((unsigned long)retryAfterS * 1000UL > pause) pause = (unsigned long)retryAfterS * 1000UL;
  }
  retry.blockUntil = millis() + pause;
  retry.blocked = true;
  Serial.printf("ADSB: error %d, %u consecutive failures, retry in %lu s\n",
                code, (unsigned)retry.failCount, pause / 1000UL);
  Status_Set(ST_ADSB, "error %d, retry in %lu s", code, pause / 1000UL);
}

static void noteSuccess() {
  s_everOk = true;
  s_lastOkMs = millis();
  s_retry[s_source] = {};
}
int  ADSB_Count() { return s_count; }
const Aircraft* ADSB_List() { return s_list; }

const char* ADSB_EmergencyCode(const Aircraft& a) {
  if (!a.squawk[0]) return nullptr;
  if (strcmp(a.squawk, SQUAWK_HIJACK) == 0) return SQUAWK_HIJACK;
  if (strcmp(a.squawk, SQUAWK_RADIO)  == 0) return SQUAWK_RADIO;
  if (strcmp(a.squawk, SQUAWK_EMERG)  == 0) return SQUAWK_EMERG;
  return nullptr;
}

int ADSB_FindByHex(const char* hex) {
  if (!hex || !hex[0]) return -1;
  for (int i = 0; i < s_count; i++) {
    if (strcmp(s_list[i].hex, hex) == 0) return i;
  }
  return -1;   // no longer in the data
}

static void poll() { if (s_poll) s_poll(); }

// -----------------------------------------------------------------------------
//  Body buffer (PSRAM). Reused across fetches so we do not fragment the internal
//  heap with a big String on every poll. The WHOLE HTTP body is read here before
//  parsing, so the JSON parser always sees a complete document. The old
//  "IncompleteInput" came from parsing straight off a TLS stream that ended
//  mid-object.
// -----------------------------------------------------------------------------
static char*  s_body    = nullptr;
static size_t s_bodyCap = 0;
static const size_t ADSB_MAX_BODY = 1024 * 1024;   // 1 MB hard cap
// Reserved when the server sends no Content-Length (chunked). Below the hard
// cap, above anything adsb.fi realistically returns.
static const size_t ADSB_UNKNOWN_BODY = 384 * 1024;

static bool bodyReserve(size_t need) {
  if (need <= s_bodyCap) return true;
  size_t cap = need + 2048;
  // PSRAM only. Hundreds of kB out of the internal heap would either fail
  // anyway or succeed and starve the ~45 kB every TLS handshake needs after it.
  char* nb = (char*)heap_caps_realloc(s_body, cap, MALLOC_CAP_SPIRAM);
  if (!nb) return false;
  s_body = nb; s_bodyCap = cap;
  return true;
}

// Read the whole HTTP body into s_body. Returns the byte count (>= 0), or -1 on
// a hard error: allocation, overflow, a stall, or a transfer that ended short of
// the declared length.
static long readBody(HTTPClient& http) {
  // writeToStream() decodes chunked encoding; the old hand-rolled loop over
  // getStreamPtr() did not, which is what left chunk size headers in the body.
  // Overflow and stalls are failures now, not silent truncation, so the old
  // "complete" out-param had no reachable false branch left and is gone.

  int declared = http.getSize();               // -1 when chunked / unknown
  if (declared > (int)ADSB_MAX_BODY) {
    Serial.printf("ADSB: reported %d B, limit is %u B\n",
                  declared, (unsigned)ADSB_MAX_BODY);
    return -1;
  }
  // The sink writes into a fixed buffer and cannot grow mid-transfer, so a
  // chunked response (no Content-Length) has to be given room up front. The
  // widest range offered is 100 km, where the answer runs to tens of kB; the
  // buffer sits in PSRAM and is reused across polls, so the reserve is free.
  size_t want = (declared > 0) ? (size_t)declared + 1 : ADSB_UNKNOWN_BODY;
  if (!bodyReserve(want)) return -1;

  return Net_ReadBody(http, (uint8_t*)s_body, s_bodyCap, "ADSB", s_poll);
}

static void fetchFailed(long retryAfter, int code = 0) {
  s_request.backoff = true;
  s_request.retryAfter = retryAfter;
  s_request.code = code;
}

static bool fetch(double lat, double lon, float radiusKm) {
  // No link -> keep whatever we last drew (do NOT blank the radar).
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("ADSB: no WiFi");
    s_request.status = "no WiFi";
    return false;
  }
  if (!Net_HeapOk("ADSB")) { s_request.status = "low memory"; return false; }
  long retryAfter = 0;

  const bool local = s_request.local;
  if (local && !*s_request.url) {
    s_request.status = "tar1090 endpoint is empty";
    return false;
  }
  char adsbFiUrl[128];
  if (!local) {
    snprintf(adsbFiUrl, sizeof(adsbFiUrl), "%s%.5f/lon/%.5f/dist/%.1f",
             ADSB_API_BASE, lat, lon, radiusKm / KM_PER_NM);
    Serial.printf("ADSB: %s\n", adsbFiUrl);
  }
  const char* url = local ? s_request.url : adsbFiUrl;
  const bool tls = strncmp(url, "https://", 8) == 0;

  // Up to two attempts. A single transient hiccup (dropped TLS, truncated body)
  // no longer skips a whole poll cycle; two failures fall through and the
  // previous snapshot stays on screen.
  const int MAX_ATTEMPTS = 2;
  for (int attempt = 1; attempt <= MAX_ATTEMPTS; attempt++) {
    poll();
    WiFiClient plainClient;
    WiFiClientSecure tlsClient;
    if (tls) {
      tlsClient.setInsecure();
      tlsClient.setHandshakeTimeout(NET_TLS_HANDSHAKE_S);
    }

    HTTPClient http;
    http.setConnectTimeout(8000);   // ms - TCP connect only, NOT the handshake
    http.setTimeout(12000);         // ms - per-read timeout
    http.setReuse(false);           // clean close, do not pool the socket
    if (!(tls ? http.begin(tlsClient, url) : http.begin(plainClient, url))) {
      Serial.println("ADSB: begin failed");
      if (attempt < MAX_ATTEMPTS) { delay(200); continue; }
      fetchFailed(0);
      return false;
    }
    // The response header carries the current time - that is where the clock
    // comes from, so ask HTTPClient to keep it (see Outside.h).
    static const char* WANTED[] = { "Date", "Retry-After" };
    http.collectHeaders(WANTED, 2);
    // Identify ourselves - adsb.fi's free API asks callers to be polite, and
    // adsb.lol flatly refuses a User-Agent without contact info (see Config.h).
    // One string for both, so there is one place to change.
    // It MUST go through setUserAgent(): addHeader() silently drops User-Agent
    // (along with Connection, Host and Accept-Encoding), so this used to send
    // the default "ESP32HTTPClient" no matter what was passed here.
    http.setUserAgent(HTTP_USER_AGENT);
    http.addHeader("Accept", "application/json");

    int code = http.GET();
    // Seed the clock even from a non-OK answer - the header is there either way.
    if (!local && http.hasHeader("Date")) Outside_NoteHttpDate(http.header("Date").c_str());
    if (code != HTTP_CODE_OK) {
      Serial.printf("ADSB: HTTP %d (attempt %d)\n", code, attempt);
      if (http.hasHeader("Retry-After")) retryAfter = http.header("Retry-After").toInt();
      http.end();
      // Too many requests, or the server itself in trouble: asking again 200 ms
      // later only adds to the pile. A dropped connection (code < 0) or a
      // stray 4xx is still worth the one quick retry.
      const bool overloaded = (code == 429 || code >= 500);
      if (!overloaded && attempt < MAX_ATTEMPTS) { delay(200); continue; }
      fetchFailed(retryAfter, code > 0 ? code : 0);
      return false;   // keep last good data
    }

    // Read the WHOLE body first (into PSRAM), then parse - no live-stream parse.
    long len = readBody(http);
    http.end();

    if (len < 0) {
      Serial.println("ADSB: body read failed");
      if (attempt < MAX_ATTEMPTS) { delay(200); continue; }
      fetchFailed(0, code);
      return false;
    }
    if (len < 8) {   // empty / nonsense
      Serial.printf("ADSB: short body %ld (attempt %d)\n", len, attempt);
      if (attempt < MAX_ATTEMPTS) { delay(200); continue; }
      fetchFailed(0, code);
      return false;
    }

    // Cheap shape check before the parser sees it. Catches a proxy error page,
    // a gzipped body, or chunk residue - all of which would otherwise reach
    // ArduinoJson and come back as something unhelpful.
    const char* head = s_body;
    while (*head == ' ' || *head == '\r' || *head == '\n' || *head == '\t') head++;
    if (*head != '{') {
      Serial.printf("ADSB: expected a JSON object, body[0..120]: %.120s\n", s_body);
      fetchFailed(0, code);
      s_request.status = "unexpected response";
      return false;
    }

    // Filtered parse of the complete in-memory buffer.
    JsonDocument filter;
    ADSB_BuildFilter(filter);
    JsonDocument doc;
    DeserializationError err =
        deserializeJson(doc, s_body, (size_t)len, DeserializationOption::Filter(filter));
    if (err) {
      Serial.printf("ADSB: JSON %s (attempt %d)\n", err.c_str(), attempt);
      if (attempt < MAX_ATTEMPTS) { delay(200); continue; }
      fetchFailed(0, code);
      return false;
    }

    // "ac" is what the v3 endpoint sends; "aircraft" is the same array under
    // the name the upstream format uses. Take whichever is actually there.
    // NOTE: convert straight to JsonArrayConst. Going via a JsonVariantConst
    // local reads back as null when the document is non-const, which would
    // reject every good response.
    JsonArrayConst ac = doc["ac"].as<JsonArrayConst>();
    if (ac.isNull()) ac = doc["aircraft"].as<JsonArrayConst>();

    if (ac.isNull()) {
      // Say WHAT came back, not just that it was wrong. "msg" is the server's
      // own status text; the prefix catches responses that were never the
      // shape we expected in the first place.
      const char* msg = doc["msg"] | "(no message)";
      Serial.printf("ADSB: missing aircraft array, message: %s\n", msg);
      Serial.printf("ADSB: body[0..200]: %.200s\n", s_body);
      fetchFailed(0, code);
      s_request.status = "unexpected response";
      return false;   // valid JSON but wrong shape; a retry would not help
    }

    const int n = ADSB_ParseAircraft(ac, local, lat, lon, radiusKm, s_tmp);
    s_request.count = n;
    Serial.printf("ADSB: %d aircraft (%ld bytes)\n", n, len);
    return true;
  }
  fetchFailed(retryAfter);
  return false;
}


bool ADSB_Request(double lat, double lon, float radiusKm, void (*done)(bool)) {
  if (s_job.busy()) return false;
  if (ADSB_PauseLeftMs()) {
    done(false);
    return true;
  }
  s_request = {};
  s_request.lat = lat;
  s_request.lon = lon;
  s_request.radius = radiusKm;
  s_request.generation = s_requestGeneration;
  s_request.local = s_source == PLANE_SRC_TAR1090;
  strcpy(s_request.url, s_tar1090Url);
  s_request.done = done;
  return s_job.submit([] {
    s_request.ok = fetch(s_request.lat, s_request.lon, s_request.radius);
  }, [] {
    if (s_request.generation != s_requestGeneration) return;
    if (s_request.ok) {
      if (Settings_SquawkAlert() && Settings_BuzzerSquawk()) {
        for (int i = 0; i < s_request.count; ++i) {
          const Aircraft& a = s_tmp[i];
          if (a.onGround || !a.hex[0]) continue;
          const char* code = ADSB_EmergencyCode(a);
          if (!code) continue;
          const int prev = ADSB_FindByHex(a.hex);
          const char* previousCode = prev >= 0 && !s_list[prev].onGround
                                       ? ADSB_EmergencyCode(s_list[prev]) : nullptr;
          if (!previousCode || strcmp(code, previousCode) != 0) {
            Buzzer_Request(BuzzerSound::Squawk);
            break;
          }
        }
      }
      s_count = s_request.count;
      for (int i = 0; i < s_count; ++i) s_list[i] = s_tmp[i];
      ++s_revision;
      noteSuccess();
      AircraftTrails_Record(s_list, s_count);
      Status_Set(ST_ADSB, "OK, %d", s_count);
    } else {
      if (s_request.backoff) noteFailure(s_request.retryAfter, s_request.code);
      if (s_request.status) Status_Set(ST_ADSB, "%s", s_request.status);
    }
    s_request.done(s_request.ok);
  });
}
