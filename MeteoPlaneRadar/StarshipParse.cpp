#include "StarshipParse.h"
#include <ArduinoJson.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TimeUtil.h"

namespace {

constexpr double DAY = 86400, HOUR = 3600;
constexpr double GPS_TO_UNIX = 315964800.0 - 18;   // epoch difference less leap seconds
constexpr double PLAUSIBLE_TIME = 1e9;

// Position of each engine in StarDash's strings, as a bit of our mask.
constexpr uint8_t BOOSTER_BITS[STARSHIP_BOOSTER_ENGINES] = {
  2, 0, 1, 11, 12, 3, 4, 5, 10, 6, 7, 8, 9, 28, 29, 30, 31, 32, 13, 14, 15, 16, 17, 18, 19, 20,
  25, 26, 27, 21, 22, 23, 24
};
constexpr uint8_t SHIP_BITS[STARSHIP_SHIP_ENGINES] = {5, 3, 4, 0, 2, 1};

int64_t parseTime(const char* text) {
  int year, month, day, hour = 0, minute = 0, second = 0;
  if (sscanf(text, "%d-%d-%dT%d:%d:%d", &year, &month, &day, &hour, &minute, &second) < 3) return 0;
  return TimeUtil_UtcToEpoch(year, month, day, hour, minute, second);
}

int flightNumber(const char* name) {
  const char* flight = strstr(name, "Flight ");
  return flight ? atoi(flight + 7) : 0;
}

StarshipPrecision parsePrecision(const char* name) {
  if (!strcmp(name, "Second") || !strcmp(name, "Minute")) return StarshipPrecision::Exact;
  if (!strcmp(name, "Hour")) return StarshipPrecision::Hour;
  if (!strcmp(name, "Day") || !strcmp(name, "Morning") || !strcmp(name, "Afternoon"))
    return StarshipPrecision::Day;
  if (!strcmp(name, "Week") || !strcmp(name, "Month")) return StarshipPrecision::Month;
  return StarshipPrecision::Year;
}

// "Starship | Starlink Group 30-1 (Starship Flight 17)" -> "Starlink Group 30-1"
void missionName(const char* name, char* out, size_t cap) {
  const char* start = strstr(name, "| ");
  start = start ? start + 2 : name;
  const char* end = strstr(start, " (");
  const size_t length = end ? end - start : strlen(start);
  snprintf(out, cap, "%.*s", static_cast<int>(length), start);
}

int32_t parseOffset(const char* text) {
  int hours, minutes, seconds;
  if (sscanf(text, "%d:%d:%d", &hours, &minutes, &seconds) != 3) return -1;
  return hours * 3600 + minutes * 60 + seconds;
}

// Reads [[time, "0101..."], ...], where "." means the engines were not visible.
// Returns whether the current state is known, and the engine-seconds so far.
bool readEngines(JsonArrayConst steps, const uint8_t* bits, int count, float now,
                 uint64_t& running, float& burned) {
  running = 0;
  burned = 0;
  bool known = false;
  uint64_t beforeGap = 0;
  float since = 0, gapStart = -1;
  for (JsonArrayConst step : steps) {
    const float t = step[0] | 0.0f;
    const char* state = step[1] | ".";
    if (t > now) break;
    burned += (t - since) * __builtin_popcountll(running);
    since = t;
    if (state[0] == '.') {
      beforeGap = running;
      gapStart = t;
      running = 0;
      known = false;
      continue;
    }
    uint64_t engines = 0;
    for (int i = 0; i < count && state[i]; ++i)
      if (state[i] == '1') engines |= uint64_t{1} << bits[i];
    // The same engines after a short gap were running all along.
    if (gapStart >= 0 && engines == beforeGap && t - gapStart < 90)
      burned += (t - gapStart) * __builtin_popcountll(engines);
    gapStart = -1;
    running = engines;
    known = true;
  }
  burned += fmaxf(now - since, 0) * __builtin_popcountll(running);
  return known;
}

bool parse(JsonDocument& doc, const char* json, const JsonDocument& filter) {
  return !deserializeJson(doc, json, DeserializationOption::Filter(filter));
}

}  // namespace

bool StarshipParse_Launches(const char* json, double now, StarshipLaunches& out) {
  JsonDocument filter, doc;
  JsonObject fields = filter["results"].add<JsonObject>();
  fields["name"] = fields["net"] = true;
  fields["net_precision"]["name"] = fields["status"]["id"] = true;
  if (!parse(doc, json, filter) || !doc["results"].is<JsonArrayConst>()) return false;

  out = StarshipLaunches();
  for (JsonObjectConst row : doc["results"].as<JsonArrayConst>()) {
    const char* name = row["name"] | "";
    const int64_t time = parseTime(row["net"] | "");
    if (strncmp(name, "Starship", 8) || !time) continue;
    const auto precision = parsePrecision(row["net_precision"]["name"] | "");
    const int status = row["status"]["id"] | 0;
    // Success, failure, in flight, partial failure, payload deployed.
    const bool flown = status == 3 || status == 4 || status == 6 || status == 7 || status == 9;
    const int flight = flightNumber(name);
    if (!out.flight && flight && precision <= StarshipPrecision::Day &&
        fabs(time - now) < 10 * DAY && (!flown || now - time < 30 * HOUR)) {
      out.flight = flight;
      out.flightTime = time;
    }
    if (!out.hasNext && !flown) {
      out.hasNext = true;
      out.nextFlight = flight;
      out.nextTime = time;
      out.precision = precision;
      missionName(name, out.mission, sizeof(out.mission));
    }
  }
  return true;
}

bool StarshipParse_Mission(const char* json, StarshipLive& live) {
  JsonDocument filter, doc;
  filter["correlationId"] = true;
  for (const char* part : {"preLaunchTimeline", "postLaunchTimeline"}) {
    JsonObject entry = filter[part]["timelineEntries"].add<JsonObject>();
    entry["time"] = entry["description"] = true;
  }
  if (!parse(doc, json, filter)) return false;
  const char* id = doc["correlationId"] | "";
  if (!*id || strlen(id) >= sizeof(live.missionId)) return false;
  strcpy(live.missionId, id);

  live.timeline.count = 0;
  for (JsonObjectConst entry : doc["preLaunchTimeline"]["timelineEntries"].as<JsonArrayConst>()) {
    const int32_t t = parseOffset(entry["time"] | "");
    if (t > 0) live.timeline.add(-t, entry["description"] | "");
  }
  for (JsonObjectConst entry : doc["postLaunchTimeline"]["timelineEntries"].as<JsonArrayConst>()) {
    const int32_t t = parseOffset(entry["time"] | "");
    if (t >= 0) live.timeline.add(t, entry["description"] | "");
  }
  live.timeline.sort();
  return true;
}

bool StarshipParse_Countdown(const char* json, StarshipLive& live) {
  if (!live.missionId[0]) return false;
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  JsonObjectConst mission = doc[static_cast<const char*>(live.missionId)];
  double liftoff = mission["TZeroLaunchDate"]["Seconds"] | 0.0;
  const bool running = liftoff > PLAUSIBLE_TIME;
  if (!running) liftoff = mission["PrimaryLaunchDate"]["Seconds"] | 0.0;
  if (liftoff <= PLAUSIBLE_TIME) return false;
  live.liftoff = liftoff;
  live.held = running && (mission["TZeroPaused"] | false);
  return true;
}

bool StarshipParse_Webcast(const char* json, StarshipLive& live) {
  JsonDocument filter, doc;
  for (const char* key : {"flight", "t0", "at", "met", "ship", "boo", "eng"}) filter[key] = true;
  if (!parse(doc, json, filter) || (doc["flight"] | 0) != live.flight) return false;
  const double liftoff = doc["t0"] | 0.0;
  if (!live.liftoff && liftoff > PLAUSIBLE_TIME) live.liftoff = liftoff;

  StarshipTelemetry next;
  next.lat = live.telemetry.lat;
  next.lon = live.telemetry.lon;
  next.hasPosition = live.telemetry.hasPosition;
  // The ship has its own numbers after separation; until then they are the booster's.
  for (const char* stage : {"ship", "boo"}) {
    JsonVariantConst values = doc[stage];
    if (!next.hasAltitude && values["alt"].is<float>()) {
      next.altitude = values["alt"];
      next.hasAltitude = true;
    }
    if (!next.hasSpeed && values["spd"].is<float>()) {
      next.speed = values["spd"];
      next.hasSpeed = true;
    }
  }

  const float met = doc["met"] | 0.0f;
  JsonObjectConst engines = doc["eng"];
  uint64_t ship = 0;
  float boosterSeconds = 0, shipSeconds = 0;
  next.hasBooster = readEngines(engines["b"], BOOSTER_BITS, STARSHIP_BOOSTER_ENGINES, met,
                                next.boosterEngines, boosterSeconds);
  next.hasShip = readEngines(engines["s"], SHIP_BITS, STARSHIP_SHIP_ENGINES, met, ship, shipSeconds);
  next.shipEngines = ship;
  if (met < 0) next.hasBooster = next.hasShip = true;   // everything is off on the pad
  if (engines["b"].size() && met > -60) Starship_EstimateFuel(next, boosterSeconds, shipSeconds);
  JsonArrayConst boosterGauge = engines["bg"], shipGauge = engines["sg"];
  if (boosterGauge.size() && shipGauge.size()) {
    next.boosterFuel = boosterGauge[boosterGauge.size() - 1][1] | -1.0f;
    next.shipFuel = shipGauge[shipGauge.size() - 1][1] | -1.0f;
    next.fuelEstimated = false;
  }
  live.telemetry = next;
  live.telemetryAt = doc["at"] | 0.0;
  return true;
}

bool StarshipParse_Position(const char* json, double now, StarshipLive& live) {
  JsonDocument filter, doc;
  JsonObject fields = filter["samples"].add<JsonObject>();
  fields["name"] = fields["gps"] = fields["lat"] = fields["lon"] = true;
  if (!parse(doc, json, filter)) return false;
  for (JsonObjectConst sample : doc["samples"].as<JsonArrayConst>()) {
    const double at = (sample["gps"] | 0.0) + GPS_TO_UNIX;
    if (flightNumber(sample["name"] | "") != live.flight || now - at >= 120) continue;
    if (!sample["lat"].is<float>() || !sample["lon"].is<float>()) continue;
    live.telemetry.lat = sample["lat"];
    live.telemetry.lon = sample["lon"];
    live.telemetry.hasPosition = true;
    live.positionAt = at;
    return true;
  }
  return false;
}
