#include "Airline.h"
#include <stddef.h>

static constexpr uint16_t operatorKey(const char* code) {
  return ((code[0] - 'A') * 26 + code[1] - 'A') * 26 + code[2] - 'A';
}

#include "AirlineData.h"

static char upperAscii(char c) {
  return (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
}

static bool usesRegistration(const char* callsign, const char* registration) {
  if (!registration || !*registration) return false;
  for (; *registration; ++registration) {
    if (*registration == '-') continue;
    if (upperAscii(*callsign) != upperAscii(*registration)) return false;
    ++callsign;
  }
  return !*callsign;
}

const AirlineOperator* Airline_Find(const char* callsign, const char* registration) {
  if (!callsign) return nullptr;
  char code[3];
  for (size_t i = 0; i < sizeof(code); ++i) {
    const char c = upperAscii(callsign[i]);
    if (c < 'A' || c > 'Z') return nullptr;
    code[i] = c;
  }

  // Flight identifiers can contain letters, but must include a number. This
  // also excludes registration-only callsigns with no numeric portion.
  bool hasDigit = false;
  for (size_t i = sizeof(code); callsign[i]; ++i) {
    if (i == 8) return nullptr;  // ADS-B flight identification is at most eight characters.
    const char c = upperAscii(callsign[i]);
    if (c >= '0' && c <= '9') hasDigit = true;
    else if (c < 'A' || c > 'Z') return nullptr;
  }
  if (!hasDigit || usesRegistration(callsign, registration)) return nullptr;

  const uint16_t key = operatorKey(code);
  size_t lo = 0, hi = sizeof(AIRLINE_OPERATORS) / sizeof(AIRLINE_OPERATORS[0]);
  while (lo < hi) {
    const size_t mid = lo + (hi - lo) / 2;
    const AirlineOperator& airline = AIRLINE_OPERATORS[mid];
    if (airline.key == key) return &airline;
    if (airline.key < key) lo = mid + 1;
    else hi = mid;
  }
  return nullptr;
}

const AirlineLogo* Airline_Logo(const AirlineOperator& airline) {
  return airline.logoIndex ? &AIRLINE_LOGOS[airline.logoIndex - 1] : nullptr;
}

const char* Airline_WebGallery() {
  return AIRLINE_WEB_GALLERY;
}
