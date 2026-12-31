#include "StarshipData.h"
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <new>
#include <sys/time.h>
#include "FeedJobs.h"
#include "Net.h"
#include "Outside.h"
#include "SrcHealth.h"

namespace {

constexpr char CALENDAR_URL[] =
  "https://ll.thespacedevs.com/2.3.0/launches/upcoming/?search=Starship&limit=4&mode=list";
constexpr char MISSION_URL[] =
  "https://content.spacex.com/api/spacex-website/missions/starship-flight-%d";
constexpr char COUNTDOWN_URL[] = "https://content.spacex.com/cms-assets/future_missions.json";
constexpr char WEBCAST_URL[] = "https://clouds.stardash.live/webcast/v1/live.json";
constexpr char POSITION_URL[] = "https://stardash.live/api/feed";

constexpr unsigned long SECOND = 1000, MINUTE = 60 * SECOND, HOUR = 60 * MINUTE;
constexpr double FOLLOW_BEFORE = 3600, FOLLOW_AFTER = 1800;   // seconds around the flight

SrcHealth s_calendar, s_mission, s_countdown, s_webcast, s_position;
StarshipLaunches s_launches, s_launchesResult;
FeedJob s_job;
bool s_ok;
// Published state, and the copy a job works on. Several kB each, so in PSRAM.
StarshipLive *s_live, *s_work;

StarshipLive* allocateLive() {
  void* memory = heap_caps_malloc(sizeof(StarshipLive), MALLOC_CAP_SPIRAM);
  return memory ? new (memory) StarshipLive : nullptr;
}

bool ready() {
  if (!s_live) s_live = allocateLive();
  if (!s_work) s_work = allocateLive();
  return s_live && s_work;
}

bool due(const SrcHealth& health) { return !health.tried || health.nextIn() == 0; }

void fetchCalendar() {
  String body;
  s_ok = Net_GetString(CALENDAR_URL, body, "Starship calendar", true) &&
         StarshipParse_Launches(body.c_str(), time(nullptr), s_launchesResult);
}

void publishCalendar() {
  if (!s_ok) {
    s_calendar.failed(5 * MINUTE, 20 * MINUTE);
    return;
  }
  s_calendar.result(true, 20 * MINUTE);
  s_launches = s_launchesResult;
  if (s_launches.flight != s_live->flight) {
    *s_live = StarshipLive();
    s_live->flight = s_launches.flight;
    s_mission.reset();
    s_countdown.reset();
    s_webcast.reset();
    s_position.reset();
  }
  // Until SpaceX's countdown is known.
  if (!s_live->missionId[0]) s_live->liftoff = s_launches.flightTime;
}

using Parser = bool (*)(const char*, StarshipLive&);

void fetchLive(const char* url, const char* tag, Parser parser) {
  String body;
  s_ok = Net_GetString(url, body, tag, true) && parser(body.c_str(), *s_work);
}

void submitLive(void (*work)(), void (*publish)()) {
  *s_work = *s_live;
  s_job.submit(work, publish);
}

// Keep the result, and return whether there was one.
bool acceptLive() {
  if (s_ok) *s_live = *s_work;
  return s_ok;
}

double sinceLiftoff() { return StarshipData_Now() - s_live->liftoff; }

unsigned long countdownInterval() {
  const double met = sinceLiftoff();
  if (met > 600) return 10 * MINUTE;
  if (met > -3600) return 10 * SECOND;
  return met > -86400 ? MINUTE : 15 * MINUTE;
}

}  // namespace

double StarshipData_Now() {
  timeval now;
  gettimeofday(&now, nullptr);
  return now.tv_sec + now.tv_usec * 1e-6;
}

void StarshipData_Tick() {
  if (s_job.busy() || WiFi.status() != WL_CONNECTED || !Outside_TimeValid() || !ready()) return;

  if (due(s_calendar)) {
    s_job.submit(fetchCalendar, publishCalendar);
    return;
  }
  if (!s_live->flight) return;

  if (due(s_mission)) {
    submitLive([] {
      char url[128];
      snprintf(url, sizeof(url), MISSION_URL, s_work->flight);
      fetchLive(url, "Starship mission", StarshipParse_Mission);
    }, [] {
      if (acceptLive()) s_mission.result(true, 6 * HOUR);
      else s_mission.failed(2 * MINUTE, 15 * MINUTE);
    });
    return;
  }
  if (s_live->missionId[0] && due(s_countdown)) {
    submitLive([] { fetchLive(COUNTDOWN_URL, "Starship countdown", StarshipParse_Countdown); },
               [] { s_countdown.result(acceptLive(), countdownInterval()); });
    return;
  }

  const double met = sinceLiftoff();
  if (met < -900 || met > 28 * 3600.0) return;
  if (due(s_webcast)) {
    submitLive([] { fetchLive(WEBCAST_URL, "Starship telemetry", StarshipParse_Webcast); }, [] {
      if (acceptLive()) s_webcast.result(true, 5 * SECOND);
      else s_webcast.failed(5 * SECOND, 2 * MINUTE);
    });
    return;
  }
  if (due(s_position)) {
    submitLive([] {
      fetchLive(POSITION_URL, "Starship position", [](const char* json, StarshipLive& live) {
        return StarshipParse_Position(json, StarshipData_Now(), live);
      });
    }, [] { s_position.result(acceptLive(), 30 * SECOND); });
  }
}

const StarshipLaunches& StarshipData_Launches() { return s_launches; }
const SrcHealth& StarshipData_Health() { return s_calendar; }

const StarshipLive* StarshipData_Live() {
  if (!s_live || !s_live->flight || !s_live->liftoff || !Outside_TimeValid()) return nullptr;
  const double met = sinceLiftoff();
  const auto* landing = s_live->timeline.find(StarshipMark::Landing);
  const double end = landing ? landing->t : 3600;
  return met > -FOLLOW_BEFORE && met < end + FOLLOW_AFTER ? s_live : nullptr;
}

const char* StarshipData_StatusText() {
  if (!s_calendar.tried) return "Not loaded yet";
  if (s_calendar.down()) return s_calendar.everOk ? "Cached launch calendar" : "Launch calendar unavailable";
  return StarshipData_Live() ? "Following a flight" : "Launch Library 2";
}
