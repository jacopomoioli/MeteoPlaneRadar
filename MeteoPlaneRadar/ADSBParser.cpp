// =============================================================================
//  MeteoPlaneRadar
//  ADS-B client - normalise adsb.fi and tar1090 observations.
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "ADSBParser.h"
#include "PlaneIcon.h"
#include "Geo.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// Reads a number even when the JSON holds it as a string.
static bool readFloat(JsonObjectConst o, const char* key, float* out) {
  JsonVariantConst v = o[key];
  if (v.is<float>() || v.is<double>() || v.is<int>()) {
    float f = v.as<float>();
    if (!isfinite(f)) return false;
    *out = f;
    return true;
  }
  if (v.is<const char*>()) {
    // ArduinoJson converts numeric strings itself, but that cannot tell a
    // missing value from a non-numeric one - atof("ground") used to return 0.0
    // and report success. strtof's end pointer makes the difference visible, so
    // an unexpected literal is rejected instead of becoming an altitude of 0.
    const char* str = v.as<const char*>();
    if (!str || !*str) return false;
    char* end = nullptr;
    float f = strtof(str, &end);
    if (end == str || !isfinite(f)) return false;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end) return false;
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
  o["seen_pos"]     = true;
}

void ADSB_BuildFilter(JsonDocument& filter) {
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

  // Not payload - diagnostics. adsb.fi puts its status text in "msg" ("No
  // error" on success). The filter used to drop it, so when the shape was
  // wrong the firmware could only say "no ac array" and nothing about why.
  filter["msg"] = true;
}

int ADSB_ParseAircraft(JsonArrayConst ac, bool local, double lat, double lon,
                       float radiusKm, Aircraft (&out)[ADSB_MAX]) {
  // Parse into the SCRATCH list; commit to the live list only on success.
  int n = 0;
  for (JsonObjectConst plane : ac) {
    float plat, plon;
    if (!readFloat(plane, "lat", &plat) || !readFloat(plane, "lon", &plon)) continue;
    if (!isfinite(plat) || !isfinite(plon) || fabsf(plat) > 90 || fabsf(plon) > 180) continue;
    float age = 0;
    if (!readFloat(plane, "seen_pos", &age) || age < 0) age = 0;
    if (local) {
      float distanceKm;
      if (age > TAR1090_POSITION_MAX_AGE_S) continue;
      Geo_DistBearing(lat, lon, plat, plon, &distanceKm, nullptr);
      if (distanceKm > radiusKm) continue;
    }

    // Aircraft on the ground are dropped here so they never take a slot from
    // an airborne target (near an airport they could otherwise fill ADSB_MAX).
    JsonVariantConst ab = plane["alt_baro"];
    bool ground = ab.is<const char*>() && strcmp(ab.as<const char*>(), "ground") == 0;
    if (ground) continue;

    if (n >= ADSB_MAX) break;
    out[n] = Aircraft{};
    out[n].seenPosSec = age;
    out[n].lat = plat;
    out[n].lon = plon;
    out[n].military = ((plane["dbFlags"] | 0u) & 1u) != 0;
    // Ground track - record whether it is present at all.
    out[n].hasGroundTrack = readFloat(plane, "track", &out[n].track);
    out[n].hasTrack = out[n].hasGroundTrack || readFloat(plane, "true_heading", &out[n].track);
    // Altitude (barometric), speed, climb rate.
    out[n].hasAltitude = readFloat(plane, "alt_baro", &out[n].altFt);
    out[n].hasSpeed = readFloat(plane, "gs", &out[n].gsKt);
    out[n].hasBaroRate = readFloat(plane, "baro_rate", &out[n].baroRate);
    // Aircraft type. ONLY "t" - that is the airframe type code ("A320").
    // "type" is the MESSAGE source ("adsb_icao", "mlat", "tisb_icao"), and
    // using it as a fallback is why aircraft missing from the database showed
    // "adsb_icao" in their detail panel. Left empty when adsb.fi does not
    // know the airframe; the detail panel then simply omits the row.
    const char* ty = plane["t"] | "";
    strncpy(out[n].type, ty, sizeof(out[n].type) - 1);
    out[n].type[sizeof(out[n].type) - 1] = '\0';
    // Registration, same deal - "r" is carried in this very answer, so no
    // second API is needed to put "OK-TVU" next to the type.
    const char* rg = plane["r"] | "";
    strncpy(out[n].reg, rg, sizeof(out[n].reg) - 1);
    out[n].reg[sizeof(out[n].reg) - 1] = '\0';
    // Squawk. adsb.fi sends it as a string; some feeds send a number, in
    // which case a leading zero would already be lost - pad it back so the
    // comparison against "7700" still works.
    {
      JsonVariantConst sq = plane["squawk"];
      out[n].squawk[0] = '\0';
      if (sq.is<const char*>()) {
        const char* s = sq.as<const char*>();
        if (s) { strncpy(out[n].squawk, s, sizeof(out[n].squawk) - 1);
                 out[n].squawk[sizeof(out[n].squawk) - 1] = '\0'; }
      } else if (sq.is<int>()) {
        snprintf(out[n].squawk, sizeof(out[n].squawk), "%04d", sq.as<int>());
      }
    }
    {
      const char* cat = plane["category"] | "";
      strncpy(out[n].cat, cat, sizeof(out[n].cat) - 1);
      out[n].cat[sizeof(out[n].cat) - 1] = '\0';
    }
    out[n].icon = PlaneIcon_Classify(out[n].type, out[n].cat);
    copyHex(&out[n], plane);
    copyCallsign(&out[n], plane);
    n++;
  }
  return n;
}
