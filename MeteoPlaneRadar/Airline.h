#pragma once
#include <stdint.h>

struct AirlineOperator {
  const char* name;  // Null when only the ICAO code and logo are known.
  uint16_t key;
  uint16_t logoIndex;
};

struct AirlineLogo {
  const uint16_t* pixels;
  const uint8_t* alpha;  // Two four-bit opacity values per byte, high nibble first.
  uint8_t width, height;
};

// Match the ICAO operator designator in a broadcast flight callsign.
const AirlineOperator* Airline_Find(const char* callsign, const char* registration);
const AirlineLogo* Airline_Logo(const AirlineOperator& airline);
