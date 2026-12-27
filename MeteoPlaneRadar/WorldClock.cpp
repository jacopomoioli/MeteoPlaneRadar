#include "WorldClock.h"
#include "TimeUtil.h"
#include <string.h>

using Season = WorldClockSeason;

// City presets with current civil-time rules. IDs are stored in settings, so
// the list can grow or be reordered without changing saved clocks.
const WorldClockZone WorldClock_Zones[] = {
  {"Etc/UTC", "UTC", 0},
  {"Pacific/Honolulu", "Honolulu", -600},
  {"America/Anchorage", "Anchorage", -540, Season::NorthAmerica},
  {"America/Los_Angeles", "Los Angeles", -480, Season::NorthAmerica},
  {"America/Vancouver", "Vancouver", -420}, // BC adopted year-round UTC-7 in March 2026.
  {"America/Denver", "Denver", -420, Season::NorthAmerica},
  {"America/Phoenix", "Phoenix", -420},
  {"America/Chicago", "Chicago", -360, Season::NorthAmerica},
  {"America/Mexico_City", "Mexico City", -360},
  {"America/Bogota", "Bogota", -300},
  {"America/Lima", "Lima", -300},
  {"America/New_York", "New York", -300, Season::NorthAmerica},
  {"America/Toronto", "Toronto", -300, Season::NorthAmerica},
  {"America/Caracas", "Caracas", -240},
  {"America/Halifax", "Halifax", -240, Season::NorthAmerica},
  {"America/St_Johns", "St. John's", -210, Season::NorthAmerica},
  {"America/Argentina/Buenos_Aires", "Buenos Aires", -180},
  {"America/Sao_Paulo", "Sao Paulo", -180},
  {"Atlantic/Reykjavik", "Reykjavik", 0},
  {"Europe/Dublin", "Dublin", 0, Season::Europe},
  {"Europe/Lisbon", "Lisbon", 0, Season::Europe},
  {"Europe/London", "London", 0, Season::Europe},
  {"Europe/Amsterdam", "Amsterdam", 60, Season::Europe},
  {"Europe/Berlin", "Berlin", 60, Season::Europe},
  {"Europe/Madrid", "Madrid", 60, Season::Europe},
  {"Europe/Paris", "Paris", 60, Season::Europe},
  {"Europe/Prague", "Prague", 60, Season::Europe},
  {"Europe/Rome", "Rome", 60, Season::Europe},
  {"Europe/Vienna", "Vienna", 60, Season::Europe},
  {"Europe/Warsaw", "Warsaw", 60, Season::Europe},
  {"Africa/Johannesburg", "Johannesburg", 120},
  {"Europe/Athens", "Athens", 120, Season::Europe},
  {"Europe/Helsinki", "Helsinki", 120, Season::Europe},
  {"Europe/Kyiv", "Kyiv", 120, Season::Europe},
  {"Africa/Nairobi", "Nairobi", 180},
  {"Europe/Istanbul", "Istanbul", 180},
  {"Asia/Riyadh", "Riyadh", 180},
  {"Europe/Moscow", "Moscow", 180},
  {"Asia/Tehran", "Tehran", 210},
  {"Asia/Dubai", "Dubai", 240},
  {"Asia/Karachi", "Karachi", 300},
  {"Asia/Kolkata", "Kolkata", 330},
  {"Asia/Kathmandu", "Kathmandu", 345},
  {"Asia/Dhaka", "Dhaka", 360},
  {"Asia/Yangon", "Yangon", 390},
  {"Asia/Bangkok", "Bangkok", 420},
  {"Asia/Jakarta", "Jakarta", 420},
  {"Asia/Hong_Kong", "Hong Kong", 480},
  {"Asia/Manila", "Manila", 480},
  {"Asia/Shanghai", "Shanghai", 480},
  {"Asia/Singapore", "Singapore", 480},
  {"Australia/Perth", "Perth", 480},
  {"Asia/Seoul", "Seoul", 540},
  {"Asia/Tokyo", "Tokyo", 540},
  {"Australia/Adelaide", "Adelaide", 570, Season::Australia},
  {"Australia/Darwin", "Darwin", 570},
  {"Australia/Brisbane", "Brisbane", 600},
  {"Australia/Melbourne", "Melbourne", 600, Season::Australia},
  {"Australia/Sydney", "Sydney", 600, Season::Australia},
  {"Pacific/Fiji", "Fiji", 720},
  {"Pacific/Auckland", "Auckland", 720, Season::NewZealand},
};
const size_t WorldClock_ZoneCount = sizeof(WorldClock_Zones) / sizeof(*WorldClock_Zones);

const WorldClockZone* WorldClock_Find(const char* id) {
  if (!id || !*id) return nullptr;
  for (const auto& zone : WorldClock_Zones) {
    if (strcmp(zone.id, id) == 0) return &zone;
  }
  return nullptr;
}

// nth Sunday (1 or 2), or the last Sunday (0). Last-Sunday rules in this
// catalog are all in 31-day months. Convert the transition to UTC using the
// offset in effect immediately before it.
static time_t sunday(int year, int month, int nth, int hour, int beforeMinutes) {
  const int anchor = nth ? 1 + (nth - 1) * 7 : 31;
  const int weekday = ((TimeUtil_DaysFromCivil(year, month, anchor) + 4) % 7 + 7) % 7;
  const int day = anchor + (nth ? (7 - weekday) % 7 : -weekday);
  return TimeUtil_UtcToEpoch(year, month, day, hour, 0, 0) - beforeMinutes * 60;
}

int WorldClock_OffsetMinutes(const WorldClockZone& zone, time_t utc) {
  const int standard = zone.standardMinutes;
  if (zone.season == Season::Fixed) return standard;
  struct tm date;
  if (!gmtime_r(&utc, &date)) return standard;
  const int year = date.tm_year + 1900;
  const int summer = standard + 60;
  time_t start, end;
  switch (zone.season) {
    case Season::Europe:
      start = sunday(year, 3, 0, 1, 0);
      end = sunday(year, 10, 0, 1, 0);
      break;
    case Season::NorthAmerica:
      start = sunday(year, 3, 2, 2, standard);
      end = sunday(year, 11, 1, 2, summer);
      break;
    case Season::Australia:
      start = sunday(year, 10, 1, 2, standard);
      end = sunday(year, 4, 1, 3, summer);
      break;
    case Season::NewZealand:
      start = sunday(year, 9, 0, 2, standard);
      end = sunday(year, 4, 1, 3, summer);
      break;
    default:
      return standard;
  }
  // Southern summer spans New Year's Day.
  const bool daylight = start < end ? utc >= start && utc < end : utc >= start || utc < end;
  return daylight ? summer : standard;
}
