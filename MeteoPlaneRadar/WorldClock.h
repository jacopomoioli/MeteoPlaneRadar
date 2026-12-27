#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

enum class WorldClockSeason : uint8_t { Fixed, Europe, NorthAmerica, Australia, NewZealand };

struct WorldClockZone {
  const char* id;
  const char* city;
  int16_t standardMinutes; // east of UTC
  WorldClockSeason season = WorldClockSeason::Fixed;
};

extern const WorldClockZone WorldClock_Zones[];
extern const size_t WorldClock_ZoneCount;

const WorldClockZone* WorldClock_Find(const char* id);
int WorldClock_OffsetMinutes(const WorldClockZone& zone, time_t utc);
