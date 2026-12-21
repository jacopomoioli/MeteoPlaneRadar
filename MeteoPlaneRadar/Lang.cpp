#include "Lang.h"

static const char* const STRINGS[STR_COUNT] = {
#define X(id, text) text,
  LANG_STRINGS(X)
#undef X
};

const char* T(StrId id) {
  return id < STR_COUNT ? STRINGS[id] : "";
}

static const char* const WEEKDAYS[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
static const char* const MONTHS[12] = { "January", "February", "March", "April", "May",
                                        "June", "July", "August", "September",
                                        "October", "November", "December" };

const char* Lang_WeekdayShort(int wday) {
  return (wday >= 0 && wday < 7) ? WEEKDAYS[wday] : "";
}

const char* Lang_MonthName(int mon) {
  return (mon >= 0 && mon < 12) ? MONTHS[mon] : "";
}
