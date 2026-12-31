#include "StarshipFlight.h"
#include <string.h>
#include "StarshipRecordings.h"

using namespace StarshipRecordings;

namespace {

constexpr float RAD = 0.01745329252f;
constexpr int RECORDINGS = sizeof(RECS) / sizeof(RECS[0]);
constexpr int REFERENCE = 2;               // flight 15, the full orbital profile
static_assert(REFERENCE < RECORDINGS, "Reference flight");

struct Rule {
  const char *first, *second;   // both must appear in SpaceX's description
  const char* label;
  const char* phase;
  StarshipMark mark;
};
using M = StarshipMark;
// The first match wins, so the specific rules come before the general ones.
constexpr Rule RULES[] = {
  {"Liftoff", "", "Liftoff", "Ascent", M::Liftoff},
  {"xcitement guaranteed", "", "Liftoff", "Ascent", M::Liftoff},
  {"Max Q", "", "Max Q", "Ascent", M::None},
  {"MECO", "", "Booster engine cutoff", "Stage separation", M::None},
  {"Hot-staging", "", "Hot staging", "Stage separation", M::None},
  {"boostback", "start", "Boostback burn", "Booster return", M::None},
  {"boostback", "shutdown", "Boostback shutdown", "Ship ascent", M::None},
  {"Super Heavy landing", "start", "Booster landing burn", "Booster landing", M::None},
  {"Super Heavy landing", "catch", "Booster catch", "Ship ascent", M::BoosterEnd},
  {"Super Heavy landing", "shutdown", "Booster landing", "Ship ascent", M::BoosterEnd},
  {"Starship engine cutoff", "", "Ship engine cutoff", "Coasting", M::None},
  {"insertion burn", "start", "Orbital insertion", "Entering orbit", M::Insertion},
  {"insertion burn", "shutdown", "Insertion shutdown", "In orbit", M::None},
  {"Payload deploy", "start", "Payload deploy", "Deploying payload", M::None},
  {"Payload deploy", "complete", "Deploy complete", "Coasting", M::None},
  {"relight", "", "Raptor relight", "Coasting", M::None},
  {"Hawaii", "", "Hawaii return check", "In orbit", M::None},
  {"Chile", "", "Chile return check", "In orbit", M::None},
  {"Return Check", "", "Return check", "In orbit", M::None},
  {"Deorbit", "start", "Deorbit burn", "Leaving orbit", M::Deorbit},
  {"Deorbit", "shutdown", "Deorbit shutdown", "Descent", M::None},
  {"Starship entry", "", "Atmospheric entry", "Reentry", M::Entry},
  {"transonic", "", "Transonic", "Reentry", M::None},
  {"subsonic", "", "Subsonic", "Controlled fall", M::None},
  {"anding flip", "", "Landing flip", "Landing", M::None},
  {"3 to 2", "", "3 to 2 engines", "Landing", M::None},
  {"2 to 1", "", "2 to 1 engine", "Landing", M::None},
  {"Starship landing", "catch", "Tower catch", "Caught", M::Landing},
  {"xciting landing", "", "Landing", "Mission complete", M::Landing},
  {"splashdown", "", "Splashdown", "Mission complete", M::Landing},
  {"Landing burn start", "", "Landing burn", "Landing", M::None},
  {"propellant load", "GO for", "GO for prop load", "Propellant loading", M::None},
  {"load complete", "Booster", "Booster loaded", "Propellant loading", M::None},
  {"load complete", "Ship", "Ship loaded", "Propellant loading", M::None},
  {"Ship LOX", "", "Ship oxygen", "Propellant loading", M::None},
  {"Booster LOX", "", "Booster oxygen", "Propellant loading", M::None},
  {"Ship fuel", "", "Ship methane", "Propellant loading", M::None},
  {"Booster fuel", "", "Booster methane", "Propellant loading", M::None},
  {"chill", "", "Engine chill", "Propellant loading", M::None},
  {"GO for launch", "", "GO for launch", "Ready for launch", M::None},
  {"deflector", "", "Flame deflector", "Ready for launch", M::None},
  {"diverter", "", "Flame diverter", "Ready for launch", M::None},
  {"startup", "", "Engine startup", "Engine startup", M::None},
};

template <size_t N>
void copyText(char (&out)[N], const char* text) {
  size_t length = strlen(text);
  if (length >= N) {
    length = N - 1;
    // Do not split a UTF-8 character.
    while (length && (static_cast<uint8_t>(text[length]) & 0xC0) == 0x80) --length;
  }
  memcpy(out, text, length);
  out[length] = 0;
}

float mix(float a, float b, float f) { return a + (b - a) * f; }
float clampTo(float value, float low, float high) {
  return value < low ? low : value > high ? high : value;
}

// Last sample at or before t that still has one after it.
int sampleBefore(const RecPt* samples, int count, float t) {
  int low = 0, high = count - 1;
  while (high - low > 1) {
    const int middle = (low + high) / 2;
    if (samples[middle].t <= t) low = middle; else high = middle;
  }
  return low;
}

// Monotone cubic through the samples: no overshoot below the ground.
float smoothValue(const Rec& rec, int i, float t, float RecPt::*field) {
  const RecPt* p = rec.p;
  const RecPt &a = p[i ? i - 1 : 0], &b = p[i], &c = p[i + 1], &d = p[i + 2 < rec.np ? i + 2 : rec.np - 1];
  const float h = c.t - b.t, slope = (c.*field - b.*field) / h;
  auto tangent = [&](const RecPt& from, const RecPt& to) {
    if (to.t <= from.t) return slope;
    const float other = (to.*field - from.*field) / (to.t - from.t);
    if (other * slope <= 0) return 0.0f;
    const float limit = 3 * fabsf(slope);
    return clampTo((other + slope) / 2, -limit, limit);
  };
  const float m1 = tangent(a, b), m2 = tangent(c, d);
  const float u = (t - b.t) / h, u2 = u * u, u3 = u2 * u;
  const float value = (2 * u3 - 3 * u2 + 1) * (b.*field) + (u3 - 2 * u2 + u) * h * m1 +
                      (3 * u2 - 2 * u3) * (c.*field) + (u3 - u2) * h * m2;
  return value > 0 ? value : 0;
}

uint64_t enginesAt(const RecEng* steps, int count, float t) {
  uint64_t engines = 0;
  for (int i = 0; i < count && steps[i].t <= t; ++i) engines = steps[i].m;
  return engines;
}

float levelAt(const RecLvl* levels, int count, float t) {
  if (t <= levels[0].t) return levels[0].v;
  for (int i = 1; i < count; ++i) {
    if (t < levels[i].t)
      return mix(levels[i - 1].v, levels[i].v, (t - levels[i - 1].t) / (levels[i].t - levels[i - 1].t));
  }
  return levels[count - 1].v;
}

// The moment of the reference flight that matches this one.
bool referenceTime(float met, const StarshipTimeline& timeline, float& out) {
  // A suborbital flight takes another route after engine cutoff.
  if (!timeline.find(M::Insertion) && met > 480) return false;
  static constexpr struct { StarshipMark mark; float t; } anchors[] = {
    {M::Liftoff, 0}, {M::Deorbit, 77757}, {M::Entry, 79846}, {M::Landing, 81154}
  };
  float previous = 0, reference = 0;
  bool matched = false;
  for (const auto& anchor : anchors) {
    const StarshipEvent* event = timeline.find(anchor.mark);
    if (!event || event->t < 0) {
      if (anchor.mark == M::Liftoff) continue;
      if (met > (anchor.mark == M::Deorbit ? 80000.0f : previous)) return false;
      out = reference + (met - previous);
      return true;
    }
    const float planned = event->t;
    if (fabsf(planned - anchor.t) > 900) {
      // A different profile: only the first orbits are comparable.
      if (anchor.mark != M::Deorbit || met >= planned) return false;
      out = reference + (met - previous);
      return matched;
    }
    if (met <= planned) {
      out = planned > previous
          ? reference + (met - previous) * (anchor.t - reference) / (planned - previous) : anchor.t;
      return true;
    }
    previous = planned;
    reference = anchor.t;
    matched = true;
  }
  out = reference;
  return matched;
}

}  // namespace

// --- Timeline -----------------------------------------------------------------
void StarshipTimeline::add(int32_t t, const char* description) {
  if (count >= STARSHIP_MAX_EVENTS) return;
  StarshipEvent& event = events[count++];
  event.t = t;
  for (const Rule& rule : RULES) {
    if (!strstr(description, rule.first) || !strstr(description, rule.second)) continue;
    copyText(event.label, rule.label);
    event.phase = rule.phase;
    event.mark = rule.mark;
    return;
  }
  // Unknown to this firmware: SpaceX's own words, and the phase stays as it is.
  copyText(event.label, description);
  event.phase = nullptr;
  event.mark = M::None;
}

void StarshipTimeline::sort() {
  for (int i = 1; i < count; ++i) {
    const StarshipEvent event = events[i];
    int j = i;
    for (; j > 0 && event.t < events[j - 1].t; --j) events[j] = events[j - 1];
    events[j] = event;
  }
}

const StarshipEvent* StarshipTimeline::find(StarshipMark mark) const {
  for (int i = count - 1; i >= 0; --i)
    if (events[i].mark == mark) return &events[i];
  return nullptr;
}

StarshipMoment Starship_Moment(const StarshipTimeline& timeline, const StarshipTelemetry& telemetry,
                               float met, bool over) {
  StarshipMoment moment{met < 0 ? "On the pad" : "In flight", nullptr, 0, false, 420};
  const StarshipEvent* previous = nullptr;
  for (int i = 0; i < timeline.count; ++i) {
    const StarshipEvent& event = timeline.events[i];
    if (event.t <= met) {
      previous = &event;
      if (event.phase) moment.phase = event.phase;
    } else {
      moment.next = &event;
      break;
    }
  }
  if (const auto* end = timeline.find(M::BoosterEnd)) moment.boosterEnd = end->t + 25;
  const auto* entry = timeline.find(M::Entry);
  const float entryTime = entry ? entry->t : INFINITY;
  if (met > 1500 && met < entryTime - 180 && telemetry.hasAltitude && telemetry.altitude < 118) {
    // Back in the atmosphere ahead of time: the timeline no longer applies.
    moment.offPlan = true;
    moment.next = nullptr;
    moment.phase = over ? "Flight over" : "Early reentry";
  } else if (over) {
    if (!previous || previous->mark != M::Landing) moment.phase = "Flight over";
    moment.next = nullptr;
  }
  if (moment.next) {
    const float to = moment.next->t;
    const float from = previous ? previous->t : to > 0 ? -60 : to - 600;
    moment.progress = clampTo((met - from) / (to - from), 0, 1);
  } else {
    moment.progress = over ? 1 : 0;
  }
  return moment;
}

// --- Recorded flights ---------------------------------------------------------
int Starship_RecordingCount() { return RECORDINGS; }
int Starship_RecordingFlight(int recording) { return RECS[recording].flight; }
const char* Starship_RecordingNote(int recording) { return RECS[recording].note; }
double Starship_RecordingLiftoff(int recording) { return RECS[recording].t0; }
float Starship_RecordingEnd(int recording) { return RECS[recording].end; }

void Starship_RecordingTimeline(int recording, StarshipTimeline& timeline) {
  timeline.count = 0;
  const Rec& rec = RECS[recording];
  for (int i = 0; i < rec.nev; ++i) timeline.add(rec.ev[i].t, rec.ev[i].d);
}

StarshipVector Starship_RecordingPosition(int recording, float met) {
  const Rec& rec = RECS[recording];
  met = clampTo(met, 0, rec.end);
  const int i = sampleBefore(rec.p, rec.np, met);
  const RecPt &a = rec.p[i], &b = rec.p[i + 1];
  const float f = clampTo((met - a.t) / (b.t - a.t), 0, 1);
  const StarshipVector u = Starship_Unit(a.lat, a.lon), v = Starship_Unit(b.lat, b.lon);
  const StarshipVector p{mix(u.x, v.x, f), mix(u.y, v.y, f), mix(u.z, v.z, f)};
  const float scale = 1 / sqrtf(p.x * p.x + p.y * p.y + p.z * p.z);
  return {p.x * scale, p.y * scale, p.z * scale};
}

StarshipTelemetry Starship_RecordingAt(int recording, float met) {
  const Rec& rec = RECS[recording];
  StarshipTelemetry out;
  const float t = clampTo(met, 0, rec.p[rec.np - 1].t);
  const int i = sampleBefore(rec.p, rec.np, t);
  out.altitude = smoothValue(rec, i, t, &RecPt::alt);
  out.speed = smoothValue(rec, i, t, &RecPt::spd);
  out.hasAltitude = out.hasSpeed = true;
  out.boosterEngines = enginesAt(rec.b, rec.nb, met);
  out.shipEngines = enginesAt(rec.s, rec.ns, met);
  out.hasBooster = true;
  out.hasShip = !(met > rec.ua && met < rec.ub);
  out.boosterFuel = levelAt(rec.fb, rec.nfb, met);
  out.shipFuel = levelAt(rec.fs, rec.nfs, met);
  Starship_LatLon(Starship_RecordingPosition(recording, met), out.lat, out.lon);
  out.hasPosition = true;
  return out;
}

// --- Estimates ----------------------------------------------------------------
bool Starship_EstimatePosition(float met, const StarshipTimeline& timeline, StarshipVector& out) {
  float t;
  if (!referenceTime(met, timeline, t)) return false;
  out = Starship_RecordingPosition(REFERENCE, t);
  return true;
}

void Starship_EstimateFuel(StarshipTelemetry& telemetry, float boosterSeconds, float shipSeconds) {
  // Fitted to the levels shown in the webcasts of flights 13-15.
  telemetry.boosterFuel = fmaxf(0.97f - 1.99e-4f * fmaxf(boosterSeconds - 330, 0), 0.004f);
  telemetry.shipFuel = fmaxf(0.98f - 4.65e-4f * shipSeconds, 0.012f);
  telemetry.fuelEstimated = true;
}

// --- Geometry -----------------------------------------------------------------
StarshipVector Starship_Unit(float lat, float lon) {
  const float c = cosf(lat * RAD);
  return {c * cosf(lon * RAD), c * sinf(lon * RAD), sinf(lat * RAD)};
}

void Starship_LatLon(const StarshipVector& position, float& lat, float& lon) {
  lat = asinf(clampTo(position.z, -1, 1)) / RAD;
  lon = atan2f(position.y, position.x) / RAD;
}

StarshipVector Starship_Sun(double utc) {
  const double days = utc / 86400.0 - 10957.5;   // from J2000
  const float anomaly = fmod(357.529 + 0.98560028 * days, 360) * RAD;
  const float mean = fmod(280.459 + 0.98564736 * days, 360);
  const float longitude = (mean + 1.915f * sinf(anomaly) + 0.02f * sinf(2 * anomaly)) * RAD;
  constexpr float tilt = 0.40909f;
  const float ascension = atan2f(cosf(tilt) * sinf(longitude), cosf(longitude));
  const float declination = asinf(sinf(tilt) * sinf(longitude));
  const float hour = ascension - static_cast<float>(fmod(280.46062 + 360.98564737 * days, 360)) * RAD;
  return {cosf(declination) * cosf(hour), cosf(declination) * sinf(hour), sinf(declination)};
}
