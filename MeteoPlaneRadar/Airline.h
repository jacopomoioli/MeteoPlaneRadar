#pragma once
#include <stdint.h>

struct AirlineOperator {
  const char* name;
  uint16_t key;
  uint8_t logoIndex;
};

struct AirlineLogo {
  const uint16_t* pixels;
  uint8_t width, height;
};

// Match the ICAO operator designator in a broadcast flight callsign.
const AirlineOperator* Airline_Find(const char* callsign, const char* registration);
const AirlineLogo* Airline_Logo(const AirlineOperator& airline);

// JSON catalog and PNG sprite for the web settings gallery.
const char* Airline_WebGallery();
