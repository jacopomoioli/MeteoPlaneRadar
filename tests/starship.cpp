#include "StarshipParse.h"
#include <cassert>
#include <cstring>
#include <string>

static bool near(float a, float b, float tolerance) { return fabsf(a - b) <= tolerance; }

static void recordings() {
  assert(Starship_RecordingCount() == 3);
  for (int i = 0; i < Starship_RecordingCount(); ++i) {
    StarshipTimeline timeline;
    Starship_RecordingTimeline(i, timeline);
    assert(timeline.count > 15 && timeline.find(StarshipMark::Liftoff)->t == 0);
    for (int e = 0; e < timeline.count; ++e) {
      assert(timeline.events[e].phase);   // every recorded event has a rule
      assert(!e || timeline.events[e].t >= timeline.events[e - 1].t);
    }
    const float end = Starship_RecordingEnd(i);
    for (float met = -20; met < end + 20; met += end / 5000) {
      const auto t = Starship_RecordingAt(i, met);
      assert(t.altitude >= 0 && t.altitude < 400 && t.speed >= 0 && t.speed < 30000);
      assert(t.boosterFuel >= 0 && t.boosterFuel <= 1 && t.shipFuel >= 0 && t.shipFuel <= 1);
      assert(fabsf(t.lat) <= 90 && fabsf(t.lon) <= 180);
      const auto moment = Starship_Moment(timeline, t, met, met >= end);
      assert(moment.phase && moment.progress >= 0 && moment.progress <= 1);
    }
    const auto pad = Starship_RecordingAt(i, 0);
    assert(near(pad.lat, 26, 0.1f) && near(pad.lon, -97.16f, 0.1f) && pad.speed == 0);
    const auto climbing = Starship_RecordingAt(i, 60);
    assert(__builtin_popcountll(climbing.boosterEngines) == 33 && !climbing.shipEngines);
  }

  StarshipTimeline timeline;
  Starship_RecordingTimeline(2, timeline);
  auto moment = Starship_Moment(timeline, Starship_RecordingAt(2, 30), 30, false);
  assert(!strcmp(moment.phase, "Ascent") && !strcmp(moment.next->label, "Max Q"));
  moment = Starship_Moment(timeline, Starship_RecordingAt(2, -5), -5, false);
  assert(!strcmp(moment.phase, "On the pad") && !strcmp(moment.next->label, "Liftoff"));
  const float end = Starship_RecordingEnd(2);
  moment = Starship_Moment(timeline, Starship_RecordingAt(2, end), end, true);
  assert(!moment.next && moment.progress == 1 && !moment.offPlan);

  // Flight 14 came down well before its timeline said.
  Starship_RecordingTimeline(1, timeline);
  const float early = Starship_RecordingEnd(1) - 60;
  moment = Starship_Moment(timeline, Starship_RecordingAt(1, early), early, false);
  assert(moment.offPlan && !moment.next && !strcmp(moment.phase, "Early reentry"));
}

static void launches() {
  const char* json = R"j({"results":[
    {"name":"Falcon 9 | Starlink","net":"2027-01-01T00:00:00Z","net_precision":{"name":"Second"},"status":{"id":1}},
    {"name":"Starship | Starlink Group 30-1 (Starship Flight 17)","net":"2027-01-31T00:00:00Z",
     "net_precision":{"name":"Month"},"status":{"id":2}},
    {"name":"Starship | Starlab","net":"2029-12-31T00:00:00Z","net_precision":{"name":"Year"},"status":{"id":2}}]})j";
  StarshipLaunches out;
  assert(StarshipParse_Launches(json, 1801000000, out));
  assert(out.hasNext && out.nextFlight == 17 && !strcmp(out.mission, "Starlink Group 30-1"));
  assert(out.nextTime == 1801353600 && out.precision == StarshipPrecision::Month && !out.flight);
  assert(!StarshipLaunches_HasDate(out));   // only a month is known

  // A flight under way is followed, and the calendar moves on to the next one.
  const char* flying = R"j({"results":[
    {"name":"Starship | Flight 17","net":"2027-01-31T12:30:00Z","net_precision":{"name":"Second"},"status":{"id":6}},
    {"name":"Starship | Flight 18","net":"2027-03-01T00:00:00Z","net_precision":{"name":"Quarter 1"},"status":{"id":2}}]})j";
  assert(StarshipParse_Launches(flying, 1801398600 + 3600, out));
  assert(out.flight == 17 && out.flightTime == 1801398600 && out.nextFlight == 18);
  assert(out.precision == StarshipPrecision::Year);
  assert(!StarshipLaunches_HasDate(out));
  assert(StarshipParse_Launches(R"j({"results":[{"name":"Starship | Flight 18","net":"2027-03-01T00:00:00Z","net_precision":{"name":"Day"},"status":{"id":2}}]})j", 0, out));
  assert(StarshipLaunches_HasDate(out));
  assert(StarshipParse_Launches(flying, 1801398600 + 31 * 3600, out) && !out.flight);
  assert(StarshipParse_Launches(R"j({"results":[]})j", 0, out) && !out.hasNext && !StarshipLaunches_HasDate(out));
  assert(!StarshipParse_Launches(R"j({"detail":"Request was throttled."})j", 0, out));
  assert(!StarshipParse_Launches("<html>", 0, out));
}

static void live() {
  StarshipLive live;
  live.flight = 17;
  assert(!StarshipParse_Countdown(R"j({"":{"TZeroLaunchDate":{"Seconds":1801398600}}})j", live));
  assert(StarshipParse_Mission(R"j({"correlationId":"ABC",
    "preLaunchTimeline":{"timelineEntries":[{"time":"00:00:30","description":"SpaceX flight director verifies GO for launch"},
      {"time":"00:35:33","description":"Booster LOX (liquid oxygen) load underway"}]},
    "postLaunchTimeline":{"timelineEntries":[{"time":"00:00:00","description":"Liftoff"},
      {"time":"00:02:26","description":"Super Heavy boostback burn start"},
      {"time":"00:03:00","description":"Something nobody has seen before, with a long text"},
      {"time":"bad","description":"Ignored"}]}})j", live));
  assert(live.timeline.count == 5 && live.timeline.events[0].t == -2133);
  assert(!strcmp(live.timeline.events[1].label, "GO for launch"));
  const auto& unknown = live.timeline.events[4];
  assert(!unknown.phase && strlen(unknown.label) == sizeof(unknown.label) - 1);
  assert(!StarshipParse_Mission(R"j({"correlationId":""})j", live));

  assert(StarshipParse_Countdown(R"j({"ABC":{"TZeroLaunchDate":{"Seconds":1801398600},"TZeroPaused":true}})j", live));
  assert(live.liftoff == 1801398600 && live.held);
  assert(StarshipParse_Countdown(R"j({"ABC":{"TZeroLaunchDate":null,"PrimaryLaunchDate":{"Seconds":1801398000},"TZeroPaused":true}})j", live));
  assert(live.liftoff == 1801398000 && !live.held);
  assert(!StarshipParse_Countdown(R"j({"XYZ":{}})j", live));

  const std::string all(33, '1'), none(33, '0');
  const std::string webcast = R"j({"flight":17,"t0":1801398600,"at":1801398760.5,"met":160,
    "ship":{"spd":5000,"alt":null},"boo":{"spd":4000,"alt":65.5},
    "eng":{"b":[[-10,"."],[-3,")j" + none + R"j("],[-1,")j" + all + R"j("],[100,"."],[110,")j" + all + R"j("],[140,")j" + none + R"j("]],
           "s":[[145,"111111"]]}})j";
  assert(StarshipParse_Webcast(webcast.c_str(), live));
  const auto& t = live.telemetry;
  assert(t.altitude == 65.5f && t.speed == 5000 && t.hasBooster && !t.boosterEngines);
  assert(t.hasShip && t.shipEngines == 0x3F && t.fuelEstimated);
  // 141 s with all booster engines, counted across the gap, and 15 s of six ship engines.
  assert(near(t.boosterFuel, 0.97f - 1.99e-4f * (141 * 33 - 330), 0.001f));
  assert(near(t.shipFuel, 0.98f - 4.65e-4f * 90, 0.001f));
  live.flight = 18;
  assert(!StarshipParse_Webcast(webcast.c_str(), live));   // still last flight's data
  live.flight = 17;

  const char* feed = R"j({"samples":[{"name":"Starship Flight 17","gps":1485433800,"lat":10.5,"lon":-20.25}]})j";
  const double at = 1485433800 + 315964800.0 - 18;
  assert(!StarshipParse_Position(feed, at + 500, live) && !live.telemetry.hasPosition);
  assert(StarshipParse_Position(feed, at + 5, live));
  assert(live.telemetry.hasPosition && live.telemetry.lat == 10.5f && live.positionAt == at);
}

static void estimates() {
  StarshipTimeline timeline;
  Starship_RecordingTimeline(2, timeline);
  StarshipVector estimated;
  float lat, lon;
  for (float met : {60.0f, 5000.0f, 40000.0f, 80500.0f}) {
    assert(Starship_EstimatePosition(met, timeline, estimated));
    Starship_LatLon(estimated, lat, lon);
    const auto recorded = Starship_RecordingAt(2, met);
    assert(near(lat, recorded.lat, 0.5f) && near(remainderf(lon - recorded.lon, 360), 0, 0.5f));
  }
  // A suborbital flight leaves the reference track once its engines stop.
  Starship_RecordingTimeline(0, timeline);
  assert(Starship_EstimatePosition(200, timeline, estimated));
  assert(!Starship_EstimatePosition(2000, timeline, estimated));

  // June solstice noon over Greenwich, and the March equinox.
  Starship_LatLon(Starship_Sun(1813665600), lat, lon);
  assert(near(lat, 23.4f, 0.3f) && near(lon, 0, 2));
  Starship_LatLon(Starship_Sun(1805574000), lat, lon);
  assert(near(lat, 0, 0.6f));
}

int main() {
  recordings();
  launches();
  live();
  estimates();
}
