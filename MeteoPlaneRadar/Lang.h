// English text shared by the device screens and status endpoints.
#pragma once
#include <stdint.h>

#define LANG_STRINGS(X) \
  X(S_WIFI_WAIT,        "Waiting for WiFi") \
  X(S_DOWNLOADING,      "Downloading...") \
  X(S_LOADING,          "Loading...") \
  X(S_ERROR,            "Error") \
  X(S_SRC_DOWN,         "Source unavailable") \
  X(S_OK,               "OK") \
  X(S_NO_LOCATION,      "Set your location") \
  X(S_KM,               "km") \
  X(S_SETTINGS,         "Settings") \
  X(S_BRIGHTNESS,       "Brightness") \
  X(S_NOT_CONNECTED,    "not connected") \
  X(S_TOP,              "Top") \
  X(S_UNITS_AVIA,       "Units: aviation") \
  X(S_UNITS_METRIC,     "Units: metric") \
  X(S_WEB_HINT,         "Settings in a browser:") \
  X(S_AIRCRAFT,         "Aircraft") \
  X(S_ALTITUDE,         "Altitude") \
  X(S_SPEED,            "Speed") \
  X(S_TRACK,            "Track") \
  X(S_CLIMB,            "Climb") \
  X(S_TYPE,             "Type") \
  X(S_FROM,             "From") \
  X(S_TO,               "To") \
  X(S_ROUTE_WAIT,       "looking up route") \
  X(S_SIGNAL_LOST,      "signal lost") \
  X(S_UNKNOWN,          "unknown") \
  X(S_EMERGENCY,        "EMERGENCY") \
  X(S_HIJACK,           "HIJACK") \
  X(S_RADIO_FAIL,       "RADIO FAIL") \
  X(S_METEORADAR,       "Weather radar") \
  X(S_NOW,              "now") \
  X(S_MIN,              "min") \
  X(S_WHOLE_CZ,         "whole CZ") \
  X(S_LOADING_NEWER,    "loading newer frames...") \
  X(S_OLD_DATA,         "no link, showing older data") \
  X(S_FRAME_WIDE,       "frame too wide") \
  X(S_FORECAST,         "Forecast") \
  X(S_POLLEN,           "Pollen") \
  X(S_TODAY,            "today") \
  X(S_OLD_PLANES,       "old data") \
  X(S_NO_PLANE_DATA,    "no aircraft data") \
  X(S_PAUSE,            "pause")

enum StrId : uint16_t {
#define X(id, text) id,
  LANG_STRINGS(X)
#undef X
  STR_COUNT
};

const char* T(StrId id);

// Indexing matches struct tm: Sunday and January are zero.
const char* Lang_WeekdayShort(int wday);
const char* Lang_MonthName(int mon);
