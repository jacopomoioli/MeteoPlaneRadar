#pragma once
#include "StarshipFlight.h"

// Readers for the Starship data sources. No networking, so the host tests can
// run them on saved responses.

enum class StarshipPrecision : uint8_t { Exact, Hour, Day, Month, Year };

struct StarshipLaunches {
  // Next launch on the calendar.
  bool hasNext = false;
  int nextFlight = 0;            // 0 when the calendar gives no flight number
  char mission[40] = "";
  int64_t nextTime = 0;
  StarshipPrecision precision = StarshipPrecision::Year;
  // Flight worth following now: about to launch, or launched recently.
  int flight = 0;
  int64_t flightTime = 0;
};

// The next launch has a calendar date, not just a month or a year.
inline bool StarshipLaunches_HasDate(const StarshipLaunches& launches) {
  return launches.hasNext && launches.precision <= StarshipPrecision::Day;
}

struct StarshipLive {
  int flight = 0;
  double liftoff = 0;            // Unix time, 0 when unknown
  bool held = false;             // countdown on hold
  char missionId[80] = "";       // SpaceX's key for the countdown
  StarshipTimeline timeline;
  StarshipTelemetry telemetry;
  double telemetryAt = 0, positionAt = 0;   // Unix time of the latest data
};

bool StarshipParse_Launches(const char* json, double now, StarshipLaunches& out);    // Launch Library 2
bool StarshipParse_Mission(const char* json, StarshipLive& live);                    // SpaceX timeline
bool StarshipParse_Countdown(const char* json, StarshipLive& live);                  // SpaceX countdown
bool StarshipParse_Webcast(const char* json, StarshipLive& live);                    // StarDash telemetry
bool StarshipParse_Position(const char* json, double now, StarshipLive& live);       // StarDash position
