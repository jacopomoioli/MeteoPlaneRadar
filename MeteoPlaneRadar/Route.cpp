// =============================================================================
//  MeteoPlaneRadar - trasa letu z adsb.lol (poloha + priznak verohodnosti).
//  Duvody, proc prave takhle, jsou v Route.h.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "Route.h"
#include "FeedJobs.h"
#include "Config.h"
#include "NetSink.h"
#include "RouteGeo.h"
#include "Settings.h"
#include "Status.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

static void (*s_poll)() = nullptr;
void Route_SetPollFn(void (*fn)()) { s_poll = fn; }

// --- Text sanitising --------------------------------------------------------
// adsb.lol vraci nazvy mest v Unicode - Izmir prijde jako U+0130 ("I" s teckou,
// turecke velke I) plus "zmir", tedy dva bajty tam, kde font ceka jeden.
// Vestaveny GFX font je 7bitovy, takze se ty bajty vykreslily jako dva nahodne
// glyfy a na displeji stalo neco jako "-?zmir". Vsechno se proto sklada dolu
// na ASCII: diakritika pada, pismeno pod ni zustava. Dalsi realne pripady
// z odpovedi adsb.lol: Krakow (U+0142), Malaga (U+00E1).
static const char LAT1_MAP[65]  = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";   // U+00C0..U+00FF
static const char LATA_MAP[129] = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";   // U+0100..U+017F

static void toAscii(char* dst, size_t cap, const char* src) {
  size_t o = 0;
  for (const unsigned char* p = (const unsigned char*)src; *p && o + 1 < cap; ) {
    unsigned char c = *p;
    uint32_t cp;
    if (c < 0x80)             { cp = c;                                p += 1; }
    else if ((c & 0xE0) == 0xC0 && p[1]) { cp = ((c & 0x1F) << 6) | (p[1] & 0x3F);  p += 2; }
    else if ((c & 0xF0) == 0xE0 && p[1] && p[2]) {
      cp = ((c & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);  p += 3;
    } else { p += 1; continue; }            // rozbity bajt - preskoc

    char out;
    if (cp < 0x80)                       out = (char)cp;
    else if (cp >= 0xC0 && cp <= 0xFF)   out = LAT1_MAP[cp - 0xC0];
    else if (cp >= 0x100 && cp <= 0x17F) out = LATA_MAP[cp - 0x100];
    else                                 continue;   // hadat nema cenu
    if (out < 0x20) continue;
    dst[o++] = out;
  }
  dst[o] = '\0';
}

// --- Cache ------------------------------------------------------------------
// Klicem je callsign (hex uz se sem neposila). Round-robin nahrazovani: pri
// tomhle poctu polozek stoji cokoli chytrejsiho vic, nez to usetri.
//
// Zaznam ma platnost. Bez ni by keska drzela odpoved do restartu, coz je
// spatne hned dvakrat:
//   1) Vysledek plati k POLOZE, se kterou se ptalo. Server podle ni pocital
//      "plausible" a u vicenohe trasy jsme podle ni vybrali usek. Letadlo
//      z Prahy do Dubaje pres Istanbul by po mezipristani ukazovalo porad
//      prvni usek, protoze odpoved se ulozila, kdyz bylo nad Ceskem.
//   2) Callsigny se recykluji. Zitrejsi OKL123 muze byt jiny let nez ten
//      dnesni - a prave tohle mel priznak "plausible" resit, jenze zapamatovana
//      odpoved uz zadnou kontrolu polohy neprojde.
// Cisla odpovidaji tomu, jak dlouho drzi svou kes samotne adsb.lol.
#define ROUTE_TTL_OK_MS    1200000UL   // 20 min - nalezena verohodna trasa
#define ROUTE_TTL_NONE_MS    60000UL   // 1 min  - "trasa neni"; letadlo tesne
                                       // po vzletu ji casto dostane az pozdeji

struct Entry {
  char          key[12] = "";
  RouteState    state   = ROUTE_IDLE;
  unsigned long stamp   = 0;    // millis() zapisu vysledku
  RouteInfo     info;
};
static Entry s_cache[ROUTE_CACHE_N];
static int   s_next = 0;

static char  s_wantKey[12] = "";   // co UI prave ukazuje
static float s_wantLat = 0;        // poloha letadla - server podle ni pocita
static float s_wantLon = 0;        // priznak "plausible"
static bool  s_pending = false;
static bool  s_changed = false;    // dorazil vysledek, obrazovka se ma prekreslit

static Entry* find(const char* key) {
  if (!key || !*key) return nullptr;
  for (int i = 0; i < ROUTE_CACHE_N; i++)
    if (strncmp(s_cache[i].key, key, sizeof(s_cache[i].key)) == 0) return &s_cache[i];
  return nullptr;
}

// Je zaznam uz moc stary? Odecita se v unsigned, takze prsteneni millis()
// po 49 dnech nevadi - a tenhle displej bezi nepretrzite, takze na to dojde.
// Zamerne se NEvola z find(): kdyby zaznam vyprsel pod rukama zrovna
// otevrenemu detailu, panel by zhasnul a Route_Select() by se uz nezeptal,
// protoze klic se nezmenil. Platnost se tedy resi jen pri VYBERU letadla.
static bool expired(const Entry* e) {
  if (e->state == ROUTE_WAIT || e->state == ROUTE_IDLE) return false;   // jeste se ptame
  unsigned long ttl = (e->state == ROUTE_OK) ? ROUTE_TTL_OK_MS : ROUTE_TTL_NONE_MS;
  return (millis() - e->stamp) > ttl;
}

static Entry* insert(const char* key) {
  // Nejdriv volne misto - po vyprseni nebo po neuspesnem dotazu zaznamy mizi,
  // a bylo by hloupe prepsat platnou odpoved, kdyz vedle zeje prazdny slot.
  Entry* e = nullptr;
  for (int i = 0; i < ROUTE_CACHE_N && !e; i++)
    if (!s_cache[i].key[0]) e = &s_cache[i];
  if (!e) {                       // vsechno obsazeno - round robin
    e = &s_cache[s_next];
    s_next = (s_next + 1) % ROUTE_CACHE_N;
  }
  *e = Entry();          // ne memset - Entry ma inicializatory clenu
  strncpy(e->key, key, sizeof(e->key) - 1);
  e->state = ROUTE_WAIT;
  return e;
}

// Orizne mezery z obou stran - adsb.fi doplnuje callsign na osm znaku.
static void trim(char* s) {
  int n = strlen(s);
  while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = '\0';
  int lead = 0;
  while (s[lead] == ' ' || s[lead] == '\t') lead++;
  if (lead) memmove(s, s + lead, strlen(s + lead) + 1);
}

// Callsign jde primo do cesty URL, takze do nej nesmi nic, co by ji rozbilo
// nebo prepsalo ('/', '?', '%', mezera). Realne callsigny jsou vzdy jen
// pismena a cislice; cokoli jineho znamena poskozena data a dotaz se
// neprovede vubec, misto aby se cokoli escapovalo.
static bool callsignSane(const char* s) {
  if (!s || !*s) return false;
  for (const char* p = s; *p; p++)
    if (!isalnum((unsigned char)*p)) return false;
  return true;
}

void Route_Select(const char* callsign, float lat, float lon) {
  char key[12] = "";
  if (callsign) strncpy(key, callsign, sizeof(key) - 1);
  trim(key);
  // Letadlo bez callsignu (TIS-B, MLAT, soukrome a vojenske stroje) se na
  // trasu neptame vubec. Drive se misto nej posilal ICAO hex a ten po
  // normalizaci vypada jako platny IATA let: "a31234" -> "A31234" je Aegean
  // Airlines 1234, takze letadlo nad Prahou dostalo trasu Atheny -> Istanbul.
  if (!callsignSane(key)) { Route_Clear(); return; }

  // Poloha se drzi cerstva i u uz vybraneho letadla - kdyby dotaz jeste cekal
  // na volnou pamet nebo na WiFi, odejde s tou polohou, kterou ma letadlo ve
  // chvili odeslani, ne s tou pri kliknuti.
  s_wantLat = lat;
  s_wantLon = lon;
  if (strcmp(key, s_wantKey) == 0) return;      // uz ukazujeme prave tohle

  strncpy(s_wantKey, key, sizeof(s_wantKey) - 1);

  Entry* e = find(key);
  if (e && expired(e)) { *e = Entry(); e = nullptr; }   // stara odpoved se zahodi
  if (e) {
    // Zaznam uz existuje. Kdyz je ve stavu ROUTE_WAIT, dotaz na nej se nikdy
    // neprovedl: uzivatel vybral letadlo A, pak jeste pred Route_Tick() prepnul
    // na B, ktere bylo v kesi, a tim se cekajici dotaz zahodil. Bez tohohle
    // radku by A zustalo ve WAIT navzdy a pri navratu se uz nikdy nedotazalo.
    s_pending = (e->state == ROUTE_WAIT);
    return;
  }
  insert(key);
  s_pending = true;
}

void Route_Clear() {
  s_wantKey[0] = '\0';
  s_pending = false;
}

RouteState Route_GetState() {
  Entry* e = find(s_wantKey);
  return e ? e->state : ROUTE_IDLE;
}

const RouteInfo* Route_Get() {
  Entry* e = find(s_wantKey);
  return (e && e->state == ROUTE_OK) ? &e->info : nullptr;
}

bool Route_TakeChanged() {
  bool c = s_changed;
  s_changed = false;
  return c;
}

// --- Fetching ---------------------------------------------------------------
static float haversineKm(float a, float b, float c, float d) { return RouteGeo_Km(a, b, c, d); }

// Popisek letiste: mesto ("Prague") se cte lip nez kod, ale u malych letist
// byva prazdne - pak IATA.
static void airportLabel(char* dst, size_t cap, JsonVariantConst ap) {
  const char* v = ap["location"].is<const char*>() ? ap["location"].as<const char*>() : nullptr;
  if (!v || !*v) v = ap["iata"].is<const char*>() ? ap["iata"].as<const char*>() : nullptr;
  if (!v) { dst[0] = '\0'; return; }
  toAscii(dst, cap, v);     // font neumi nic nez ASCII
}

// Jeden GET s filtrem. Vraci HTTP kod (nebo zaporny kod HTTPClient),
// pri uspechu 200 a rozparsovanym dokumentem.
static int getJson(const char* url, JsonDocument& filter, JsonDocument& doc) {
  WiFiClientSecure client; client.setInsecure();
  client.setHandshakeTimeout(NET_TLS_HANDSHAKE_S);
  HTTPClient http;
  http.setConnectTimeout(6000);
  http.setTimeout(8000);
  http.setReuse(false);
  if (!http.begin(client, url)) return -1000;
  // POZOR: setUserAgent(), NE addHeader(). ESP32 HTTPClient::addHeader() mlcky
  // zahodi Connection, Host, Accept-Encoding a prave User-Agent - vidi je jako
  // "handled by code" a nic nenahlasi. Nez se na to prislo, odchazela porad
  // vychozi "ESP32HTTPClient", adsb.lol na ni vracelo 403 "User-Agent too
  // generic" a v logu pritom svitila hlavicka, kterou nikdo neposlal.
  http.setUserAgent(HTTP_USER_AGENT);
  http.addHeader("Accept", "application/json");
  int code = http.GET();
  if (code != HTTP_CODE_OK) { http.end(); return code; }
  // Buffer the body first. http.getStream() is the RAW socket and does not
  // strip chunked encoding, so parsing straight off it would read the hex
  // block size as a value and report Ok on an empty document - the same
  // failure that silently blanked the aircraft radar.
  static uint8_t* s_buf = nullptr;
  static const size_t ROUTE_MAX = 8192;
  if (!s_buf) {
    s_buf = (uint8_t*)heap_caps_malloc(ROUTE_MAX, MALLOC_CAP_SPIRAM);
    if (!s_buf) s_buf = (uint8_t*)malloc(ROUTE_MAX);
    if (!s_buf) { http.end(); return -1002; }
  }
  long len = Net_ReadBody(http, s_buf, ROUTE_MAX, "ROUTE", s_poll);
  http.end();
  if (len <= 0) return -1001;

  DeserializationError err = deserializeJson(doc, s_buf, (size_t)len,
                                             DeserializationOption::Filter(filter));
  return err ? -1001 : HTTP_CODE_OK;
}

// =============================================================================
//  The two sources (0.9.7)
//
//  1) adsb.lol - one GET with the callsign and the aircraft's position; the
//     server says which leg it is and whether it fits ("plausible").
//  2) adsbdb.com - the other one (see Route_Tick for which goes first). Since
//     October 2026 adsb.lol's route service often answers 201 with an empty
//     body or 403, and the display then showed no route at all. adsbdb only
//     knows what the callsign usually flies, so the fit to the position is
//     checked here (RouteGeo.h).
//
//  0.9.8: whichever answered last is asked first - see Route_Tick().
// =============================================================================
enum Res : uint8_t { RES_OK, RES_NONE, RES_FAIL };

// Which source is asked first (0.9.8): the one that last worked. Kept in NVS,
// so a device whose adsb.lol has been dead for weeks does not wait for its
// error after every restart.
static FeedJob s_job;
static bool s_labelLookup;
static Entry s_result;
static float s_jobLat, s_jobLon;
static uint8_t s_first, s_used, s_nextSource;
static int s_firstCode, s_secondCode;
static bool s_askedSecond, s_deferred;
static unsigned long s_retryAt;
static Res s_outcome;

static void setCodes(RouteInfo& info, const char* from, const char* to) {
  if (*from && *to && strlen(from) <= 4 && strlen(to) <= 4 &&
      callsignSane(from) && callsignSane(to))
    snprintf(info.codes, sizeof(info.codes), "%s-%s", from, to);
}

static Res askLol(Entry* e, int* httpCode) {
  JsonDocument filter;
  filter["airport_codes"] = true;
  filter["plausible"]     = true;
  JsonObject ap = filter["_airports"].add<JsonObject>();
  ap["location"] = true;
  ap["iata"]     = true;
  ap["icao"]     = true;
  ap["lat"]      = true;
  ap["lon"]      = true;

  JsonDocument doc;
  char url[160];
  snprintf(url, sizeof(url), "%s/%s/%.4f/%.4f", ROUTE_API_BASE, e->key, s_jobLat, s_jobLon);
  const int code = getJson(url, filter, doc);
  *httpCode = code;
  if (code != HTTP_CODE_OK) {
    Serial.printf("ROUTE %s: adsb.lol failed (%d)\n", e->key, code);
    return RES_FAIL;
  }

  const char* codes = doc["airport_codes"] | "unknown";
  // Without a route the "plausible" field is missing altogether, so the
  // default has to be false - or an unknown route would pass as plausible.
  const bool plausible = doc["plausible"] | false;
  if (strcmp(codes, "unknown") == 0 || !plausible) {
    Serial.printf("ROUTE %s: adsb.lol - %s\n", e->key,
                  strcmp(codes, "unknown") == 0 ? "not in the database" : "position does not match");
    return RES_NONE;
  }
  JsonArrayConst aps = doc["_airports"].as<JsonArrayConst>();
  const int n = aps.isNull() ? 0 : (int)aps.size();
  if (n < 2) return RES_NONE;

  // A multi-leg route ("LKPR-LTFM-OMDB"): the pair of neighbouring airports
  // the aircraft is nearest to, not the first departure and the last arrival.
  int best = 0;
  if (n > 2) {
    float bestD = 1e30f;
    for (int i = 0; i + 1 < n; i++) {
      const float d = haversineKm(s_jobLat, s_jobLon, aps[i]["lat"] | 0.0f, aps[i]["lon"] | 0.0f) +
                      haversineKm(s_jobLat, s_jobLon, aps[i + 1]["lat"] | 0.0f, aps[i + 1]["lon"] | 0.0f);
      if (d < bestD) { bestD = d; best = i; }
    }
  }
  airportLabel(e->info.from, sizeof(e->info.from), aps[best]);
  airportLabel(e->info.to,   sizeof(e->info.to),   aps[best + 1]);
  setCodes(e->info, aps[best]["iata"] | "", aps[best + 1]["iata"] | "");
  if (!e->info.codes[0])
    setCodes(e->info, aps[best]["icao"] | "", aps[best + 1]["icao"] | "");
  if (!e->info.from[0] && !e->info.to[0]) return RES_NONE;
  Serial.printf("ROUTE %s: adsb.lol %s -> %s (%s, leg %d/%d)\n", e->key,
                e->info.from[0] ? e->info.from : "?", e->info.to[0] ? e->info.to : "?",
                codes, best + 1, n - 1);
  return RES_OK;
}

// adsbdb: the city, or the IATA code, or the airport's name.
static void dbLabel(char* dst, size_t cap, JsonVariantConst ap) {
  const char* v = ap["municipality"] | "";
  if (!*v) v = ap["iata_code"] | "";
  if (!*v) v = ap["name"] | "";
  toAscii(dst, cap, v);
}

static Res askDb(Entry* e, int* httpCode) {
  JsonDocument filter;
  JsonObject fr = filter["response"]["flightroute"].to<JsonObject>();
  fr["callsign_iata"] = true;
  for (const char* side : { "origin", "destination" }) {
    JsonObject o = fr[side].to<JsonObject>();
    o["municipality"] = true;
    o["iata_code"]    = true;
    o["icao_code"]    = true;
    o["name"]         = true;
    o["latitude"]     = true;
    o["longitude"]    = true;
  }
  JsonDocument doc;
  char url[160];
  snprintf(url, sizeof(url), "%s/%s", ROUTE_DB_BASE, e->key);
  const int code = getJson(url, filter, doc);
  *httpCode = code;
  if (code == 404) {                       // {"response":"unknown callsign"}
    Serial.printf("ROUTE %s: adsbdb - not in the database\n", e->key);
    return RES_NONE;
  }
  if (code != HTTP_CODE_OK) {
    Serial.printf("ROUTE %s: adsbdb failed (%d)\n", e->key, code);
    return RES_FAIL;
  }
  JsonVariantConst o = doc["response"]["flightroute"]["origin"];
  JsonVariantConst d = doc["response"]["flightroute"]["destination"];
  if (o.isNull() || d.isNull()) return RES_NONE;
  const float oLat = o["latitude"] | NAN, oLon = o["longitude"] | NAN;
  const float dLat = d["latitude"] | NAN, dLon = d["longitude"] | NAN;
  if (isnan(oLat) || isnan(oLon) || isnan(dLat) || isnan(dLon)) return RES_NONE;
  if (!RouteGeo_Plausible(s_jobLat, s_jobLon, oLat, oLon, dLat, dLon)) {
    Serial.printf("ROUTE %s: adsbdb - route does not match aircraft position\n", e->key);
    return RES_NONE;
  }
  dbLabel(e->info.from, sizeof(e->info.from), o);
  dbLabel(e->info.to,   sizeof(e->info.to),   d);
  setCodes(e->info, o["iata_code"] | "", d["iata_code"] | "");
  if (!e->info.codes[0])
    setCodes(e->info, o["icao_code"] | "", d["icao_code"] | "");
  const char* flight = doc["response"]["flightroute"]["callsign_iata"] | "";
  if (callsignSane(flight) && strlen(flight) < sizeof(e->info.flight))
    strcpy(e->info.flight, flight);
  if (!e->info.from[0] && !e->info.to[0]) return RES_NONE;
  Serial.printf("ROUTE %s: adsbdb %s -> %s\n", e->key, e->info.from, e->info.to);
  return RES_OK;
}

static Res ask(uint8_t src, Entry* e, int* code) {
  e->info = RouteInfo();
  return src == ROUTE_SRC_DB ? askDb(e, code) : askLol(e, code);
}
static const char* srcName(uint8_t src) { return src == ROUTE_SRC_DB ? "adsbdb" : "adsb.lol"; }

static void fetchRoute() {
  s_deferred = WiFi.status() != WL_CONNECTED || !Net_HeapOk("ROUTE");
  if (s_deferred) return;
  const uint8_t second = s_first == ROUTE_SRC_DB ? ROUTE_SRC_LOL : ROUTE_SRC_DB;
  s_firstCode = s_secondCode = 0;
  s_nextSource = s_used = s_first;
  s_outcome = ask(s_first, &s_result, &s_firstCode);
  s_askedSecond = s_outcome != RES_OK;
  if (!s_askedSecond) return;

  const Res alternate = ask(second, &s_result, &s_secondCode);
  if (s_outcome == RES_FAIL) {
    s_nextSource = s_used = second;
    s_outcome = alternate;
  } else if (alternate == RES_OK) {
    s_used = second;
    s_outcome = alternate;
  }
}

static void publishRoute() {
  if (s_deferred) {
    if (!strcmp(s_wantKey, s_result.key)) {
      s_pending = true;
      s_retryAt = millis() + 1000;
    }
    return;
  }
  if (!s_labelLookup && s_nextSource != s_first && Settings_RouteSrc() == s_first) {
    Settings_SetRouteSrc(s_nextSource);
    Serial.printf("ROUTE: %s is unavailable, switched to %s\n",
                  srcName(s_first), srcName(s_nextSource));
  }

  Entry* entry = find(s_result.key);
  if (!entry || entry->state != ROUTE_WAIT) return;
  if (!strcmp(s_wantKey, s_result.key)) {
    s_pending = false;
    s_changed = true;
  }
  char how[64];
  int len = snprintf(how, sizeof(how), "active %s", srcName(Settings_RouteSrc()));
  if (s_firstCode != HTTP_CODE_OK && s_firstCode != 404)
    len += snprintf(how + len, sizeof(how) - len, "; %s %d", srcName(s_first), s_firstCode);
  if (s_askedSecond && s_secondCode != HTTP_CODE_OK && s_secondCode != 404)
    snprintf(how + len, sizeof(how) - len, "; %s %d", srcName(s_first == ROUTE_SRC_DB ? ROUTE_SRC_LOL : ROUTE_SRC_DB), s_secondCode);

  if (s_outcome == RES_FAIL) {
    Status_Set(ST_ROUTE, "%s: sources unavailable (%s)", entry->key, how);
    *entry = Entry();
  } else {
    entry->info = s_result.info;
    entry->state = s_outcome == RES_OK ? ROUTE_OK : ROUTE_NONE;
    entry->stamp = millis();
    if (s_outcome == RES_OK)
      Status_Set(ST_ROUTE, "%s: %s -> %s (%s; %s)", entry->key,
                 entry->info.from, entry->info.to, srcName(s_used), how);
    else
      Status_Set(ST_ROUTE, "%s: route unknown or position mismatch (%s)", entry->key, how);
  }
}

const RouteInfo* Route_ForLabel(const char* callsign, float lat, float lon, bool fetch) {
  if (!callsignSane(callsign)) return nullptr;
  Entry* entry = find(callsign);
  if (entry && !expired(entry) && entry->state != ROUTE_WAIT)
    return entry->state == ROUTE_OK ? &entry->info : nullptr;

  static unsigned long lastLookup;
  if (!fetch || s_pending || s_job.busy() || WiFi.status() != WL_CONNECTED ||
      (lastLookup && millis() - lastLookup < 15000UL)) return nullptr;
  // Only adsbdb supplies the IATA flight identifier. Keep detail selection
  // independent so a tap during this request can queue its own lookup.
  s_result = Entry();
  strncpy(s_result.key, callsign, sizeof(s_result.key) - 1);
  s_jobLat = lat;
  s_jobLon = lon;
  s_first = ROUTE_SRC_DB;
  s_labelLookup = true;
  if (s_job.submit(fetchRoute, publishRoute)) {
    lastLookup = millis();
    if (!entry) entry = insert(callsign);
    entry->state = ROUTE_WAIT;
  }
  return nullptr;
}

void Route_Tick() {
  if (!s_pending || s_job.busy() || WiFi.status() != WL_CONNECTED) return;
  if (s_retryAt && (long)(millis() - s_retryAt) < 0) return;
  s_retryAt = 0;
  Entry* entry = find(s_wantKey);
  if (!entry) {
    s_pending = false;
    return;
  }
  s_result = *entry;
  s_jobLat = s_wantLat;
  s_jobLon = s_wantLon;
  s_first = Settings_RouteSrc();
  s_labelLookup = false;
  if (s_job.submit(fetchRoute, publishRoute)) s_pending = false;
}
