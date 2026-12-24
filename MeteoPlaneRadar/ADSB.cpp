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
#include "Buzzer.h"
#include "FeedJobs.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>   // strcmp / strncpy for the hex identity handling
#include <stdlib.h>   // strtof
#include "esp_heap_caps.h"   // PSRAM body buffer
#include "esp_timer.h"
#include "Outside.h"         // clock is seeded from the response header
#include "Status.h"          // one-line health note for the web status page
#include "Config.h"          // SQUAWK_*
#include "NetSink.h"        // chunked-safe body reader
#include "PlaneIcon.h"      // icon kind from the type code
#include "Geo.h"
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

// Keep spare tracks for aircraft briefly absent from a snapshot. Sample at
// most once per five seconds, even when a gesture forces an immediate fetch.
constexpr int TRAIL_TRACKS = ADSB_MAX * 2;
constexpr uint32_t TRAIL_SAMPLE_S = 5;
constexpr uint32_t TRAIL_GAP_S = 45;
constexpr int TRAIL_POINTS = PLANE_TRAIL_MAX_MIN * 60 / TRAIL_SAMPLE_S + 1;
struct TrailPoint {
  float lat, lon;
  uint32_t time;
};
struct AircraftTrail {
  char hex[8];
  uint32_t lastSeen;
  int next, count;
  TrailPoint points[TRAIL_POINTS];
};
static AircraftTrail* s_trails = nullptr;

static uint32_t trailTime() { return esp_timer_get_time() / 1000000; }

static void clearTrails() {
  free(s_trails);
  s_trails = nullptr;
}

static void recordTrails() {
  if (!Settings_PlaneTrailMin() || !s_count) return;
  if (!s_trails) {
    s_trails = static_cast<AircraftTrail*>(
        heap_caps_calloc(TRAIL_TRACKS, sizeof(AircraftTrail), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!s_trails) return;
  }
  const uint32_t now = trailTime();
  for (int i = 0; i < s_count; i++) {
    const Aircraft& a = s_list[i];
    if (!a.hex[0]) continue;
    AircraftTrail* track = nullptr;
    AircraftTrail* oldest = &s_trails[0];
    for (int j = 0; j < TRAIL_TRACKS; j++) {
      AircraftTrail& candidate = s_trails[j];
      if (!strcmp(candidate.hex, a.hex)) {
        track = &candidate;
        break;
      }
      if (!candidate.hex[0] || (oldest->hex[0] && candidate.lastSeen < oldest->lastSeen))
        oldest = &candidate;
    }
    if (!track) {
      track = oldest;
      strcpy(track->hex, a.hex);
      track->next = track->count = 0;
    } else if (now - track->lastSeen > TRAIL_GAP_S) {
      // Start a new trail after a long gap in observations.
      track->next = track->count = 0;
    }
    track->lastSeen = now;
    const int latest = (track->next + TRAIL_POINTS - 1) % TRAIL_POINTS;
    if (track->count && now - track->points[latest].time < TRAIL_SAMPLE_S) continue;
    track->points[track->next] = {a.lat, a.lon, now};
    track->next = (track->next + 1) % TRAIL_POINTS;
    if (track->count < TRAIL_POINTS) track->count++;
  }
}

void ADSB_VisitTrail(const char* hex, void (*visit)(float, float, void*), void* context) {
  const uint32_t duration = Settings_PlaneTrailMin() * 60UL;
  if (!s_trails || !duration || !hex[0]) return;
  for (int i = 0; i < TRAIL_TRACKS; i++) {
    const AircraftTrail& track = s_trails[i];
    if (strcmp(track.hex, hex)) continue;
    const uint32_t now = trailTime();
    int index = track.next;
    for (int j = 0; j < track.count; j++) {
      index = (index + TRAIL_POINTS - 1) % TRAIL_POINTS;
      const TrailPoint& point = track.points[index];
      if (now - point.time > duration) break;
      visit(point.lat, point.lon, context);
    }
    return;
  }
}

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

static void resetSnapshot() {
  ADSB_CancelRequest();
  ++s_revision;
  clearTrails();
  s_count = 0;
  s_everOk = false;
  Status_Set(ST_ADSB, "waiting for aircraft data");
}

void ADSB_ToggleSource() {
  s_source = s_source == PLANE_SRC_ADSBFI ? PLANE_SRC_TAR1090 : PLANE_SRC_ADSBFI;
  resetSnapshot();
}

bool ADSB_ApplySettings() {
  if (s_trails && !Settings_PlaneTrailMin()) clearTrails();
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

// Reads a number even when the JSON holds it as a string.
static bool readFloat(JsonObjectConst o, const char* key, float* out) {
  JsonVariantConst v = o[key];
  if (v.is<float>() || v.is<double>() || v.is<int>()) { *out = v.as<float>(); return true; }
  if (v.is<const char*>()) {
    // ArduinoJson converts numeric strings itself, but that cannot tell a
    // missing value from a non-numeric one - atof("ground") used to return 0.0
    // and report success. strtof's end pointer makes the difference visible, so
    // an unexpected literal is rejected instead of becoming an altitude of 0.
    const char* str = v.as<const char*>();
    if (!str || !*str) return false;
    char* end = nullptr;
    float f = strtof(str, &end);
    if (end == str) return false;
    *out = f;
    return true;
  }
  return false;
}

// Copies the ICAO hex address. This is the aircraft's stable identity and is
// stored for every target, even when a callsign is present - the callsign is a
// *flight* number (it changes between rotations, and two aircraft can carry the
// same one on different days), so it is no good as a key.
static void copyHex(Aircraft* a, JsonObjectConst plane) {
  const char* hex = plane["hex"] | "";
  strncpy(a->hex, hex, sizeof(a->hex) - 1);
  a->hex[sizeof(a->hex) - 1] = '\0';
}

// The callsign, and ONLY the callsign. There used to be a fallback to the hex
// address here, so that an aircraft which broadcasts no callsign (TIS-B, MLAT,
// private and military traffic) still showed something. That was wrong: the
// callsign is what gets sent to the route API, and a hex address normalises
// into a perfectly valid IATA flight number - "a31234" becomes "A31234", which
// is Aegean Airlines 1234, so an aircraft over Prague was shown as flying
// Athens - Istanbul. When there is no callsign, this stays empty and nothing
// asks about a route; whoever needs something to draw picks the fallback
// themselves (ScreenPlanes prints the hex under the icon).
static void copyCallsign(Aircraft* a, JsonObjectConst plane) {
  const char* src = plane["flight"] | "";
  while (*src == ' ' || *src == '\t') src++;   // adsb.fi pads to eight chars
  int i = 0;
  while (src[i] && i < (int)sizeof(a->callsign) - 1) { a->callsign[i] = src[i]; i++; }
  while (i > 0 && (a->callsign[i-1] == ' ' || a->callsign[i-1] == '\t')) i--;
  a->callsign[i] = '\0';
}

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

// Filter document: only the keys we actually use are kept, so the parsed
// JsonDocument stays small no matter how much adsb.fi sends. alt_baro MUST stay
// - it carries the literal "ground" used to detect aircraft on the ground.
static void fillFields(JsonObject o) {
  if (o.isNull()) return;
  o["hex"]          = true;
  o["flight"]       = true;
  o["lat"]          = true;
  o["lon"]          = true;
  o["track"]        = true;
  o["true_heading"] = true;
  o["alt_baro"]     = true;
  o["gs"]           = true;
  o["baro_rate"]    = true;
  o["t"]            = true;
  o["r"]            = true;   // registration - free, in the same answer
  o["squawk"]       = true;
  o["dbFlags"]      = true;   // bit 0 is the military classification
  o["category"]     = true;   // emitter category - icon fallback
}

static void buildFilter(JsonDocument& filter, bool local) {
  // Fill each object through a fresh reference. Copying one filter entry into
  // the other with set() looked tidier but silently produced an empty filter,
  // because adding the second key can invalidate the JsonObject handle taken
  // for the first - and an empty filter drops EVERY key, which deserializeJson
  // still reports as Ok.
  fillFields(filter["ac"].add<JsonObject>());

  // The other name this family of APIs uses for the same array. adsb.fi's v3
  // endpoint sends "ac"; ADSBexchange-derived servers send "aircraft". Taking
  // both means a rename upstream costs nothing instead of blanking the radar.
  fillFields(filter["aircraft"].add<JsonObject>());
  if (local) {
    filter["ac"][0]["seen_pos"] = true;
    filter["aircraft"][0]["seen_pos"] = true;
  }

  // Not payload - diagnostics. adsb.fi puts its status text in "msg" ("No
  // error" on success). The filter used to drop it, so when the shape was
  // wrong the firmware could only say "no ac array" and nothing about why.
  filter["msg"] = true;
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
    buildFilter(filter, local);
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

    // Parse into the SCRATCH list; commit to the live list only on success.
    int n = 0;
    for (JsonObjectConst plane : ac) {
      float plat, plon;
      if (!readFloat(plane, "lat", &plat) || !readFloat(plane, "lon", &plon)) continue;
      if (!isfinite(plat) || !isfinite(plon) || fabsf(plat) > 90 || fabsf(plon) > 180) continue;
      if (local) {
        float age, distanceKm;
        if (readFloat(plane, "seen_pos", &age) && age > TAR1090_POSITION_MAX_AGE_S) continue;
        Geo_DistBearing(lat, lon, plat, plon, &distanceKm, nullptr);
        if (distanceKm > radiusKm) continue;
      }

      // Aircraft on the ground are dropped here so they never take a slot from
      // an airborne target (near an airport they could otherwise fill ADSB_MAX).
      JsonVariantConst ab = plane["alt_baro"];
      bool ground = ab.is<const char*>() && strcmp(ab.as<const char*>(), "ground") == 0;
      if (ground) continue;

      if (n >= ADSB_MAX) break;
      s_tmp[n].lat = plat;
      s_tmp[n].lon = plon;
      s_tmp[n].onGround = false;
      s_tmp[n].military = ((plane["dbFlags"] | 0u) & 1u) != 0;
      // Ground track - record whether it is present at all.
      float tr = 0;
      if (readFloat(plane, "track", &tr) || readFloat(plane, "true_heading", &tr)) {
        s_tmp[n].track = tr;
        s_tmp[n].hasTrack = true;
      } else {
        s_tmp[n].track = 0;
        s_tmp[n].hasTrack = false;
      }
      // Altitude (barometric), speed, climb rate.
      float f = 0;
      s_tmp[n].altFt    = readFloat(plane, "alt_baro", &f) ? f : 0;
      s_tmp[n].gsKt     = readFloat(plane, "gs", &f) ? f : 0;
      s_tmp[n].baroRate = readFloat(plane, "baro_rate", &f) ? f : 0;
      // Aircraft type. ONLY "t" - that is the airframe type code ("A320").
      // "type" is the MESSAGE source ("adsb_icao", "mlat", "tisb_icao"), and
      // using it as a fallback is why aircraft missing from the database showed
      // "adsb_icao" in their detail panel. Left empty when adsb.fi does not
      // know the airframe; the detail panel then simply omits the row.
      const char* ty = plane["t"] | "";
      strncpy(s_tmp[n].type, ty, sizeof(s_tmp[n].type) - 1);
      s_tmp[n].type[sizeof(s_tmp[n].type) - 1] = '\0';
      // Registration, same deal - "r" is carried in this very answer, so no
      // second API is needed to put "OK-TVU" next to the type.
      const char* rg = plane["r"] | "";
      strncpy(s_tmp[n].reg, rg, sizeof(s_tmp[n].reg) - 1);
      s_tmp[n].reg[sizeof(s_tmp[n].reg) - 1] = '\0';
      // Squawk. adsb.fi sends it as a string; some feeds send a number, in
      // which case a leading zero would already be lost - pad it back so the
      // comparison against "7700" still works.
      {
        JsonVariantConst sq = plane["squawk"];
        s_tmp[n].squawk[0] = '\0';
        if (sq.is<const char*>()) {
          const char* s = sq.as<const char*>();
          if (s) { strncpy(s_tmp[n].squawk, s, sizeof(s_tmp[n].squawk) - 1);
                   s_tmp[n].squawk[sizeof(s_tmp[n].squawk) - 1] = '\0'; }
        } else if (sq.is<int>()) {
          snprintf(s_tmp[n].squawk, sizeof(s_tmp[n].squawk), "%04d", sq.as<int>());
        }
      }
      {
        const char* cat = plane["category"] | "";
        strncpy(s_tmp[n].cat, cat, sizeof(s_tmp[n].cat) - 1);
        s_tmp[n].cat[sizeof(s_tmp[n].cat) - 1] = '\0';
      }
      s_tmp[n].icon = PlaneIcon_Classify(s_tmp[n].type, s_tmp[n].cat);
      copyHex(&s_tmp[n], plane);
      copyCallsign(&s_tmp[n], plane);
      n++;
    }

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
      recordTrails();
      Status_Set(ST_ADSB, "OK, %d", s_count);
    } else {
      if (s_request.backoff) noteFailure(s_request.retryAfter, s_request.code);
      if (s_request.status) Status_Set(ST_ADSB, "%s", s_request.status);
    }
    s_request.done(s_request.ok);
  });
}
