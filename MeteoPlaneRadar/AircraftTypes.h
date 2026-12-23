#pragma once
#include <string.h>

// ICAO designators for common aircraft seen on the radar. Unknown codes
// still appear in the detail panel's type field.
static inline const char* AircraftType_Name(const char* code) {
  if (!code) return nullptr;
  static constexpr struct {
    char code[5];
    const char* name;
  } types[] = {
    {"A124", "Antonov An-124 Ruslan"},
    {"A19N", "Airbus A319neo"},
    {"A20N", "Airbus A320neo"},
    {"A21N", "Airbus A321neo"},
    {"A306", "Airbus A300-600"},
    {"A310", "Airbus A310"},
    {"A318", "Airbus A318"},
    {"A319", "Airbus A319"},
    {"A320", "Airbus A320"},
    {"A321", "Airbus A321"},
    {"A332", "Airbus A330-200"},
    {"A333", "Airbus A330-300"},
    {"A339", "Airbus A330-900"},
    {"A342", "Airbus A340-200"},
    {"A343", "Airbus A340-300"},
    {"A346", "Airbus A340-600"},
    {"A359", "Airbus A350-900"},
    {"A35K", "Airbus A350-1000"},
    {"A388", "Airbus A380-800"},
    {"A400", "Airbus A400M Atlas"},
    {"AT45", "ATR 42-500"},
    {"AT76", "ATR 72-600"},
    {"B38M", "Boeing 737 MAX 8"},
    {"B39M", "Boeing 737 MAX 9"},
    {"B737", "Boeing 737-700"},
    {"B738", "Boeing 737-800"},
    {"B739", "Boeing 737-900"},
    {"B744", "Boeing 747-400"},
    {"B748", "Boeing 747-8"},
    {"B752", "Boeing 757-200"},
    {"B763", "Boeing 767-300"},
    {"B772", "Boeing 777-200"},
    {"B77L", "Boeing 777-200LR"},
    {"B77W", "Boeing 777-300ER"},
    {"B788", "Boeing 787-8 Dreamliner"},
    {"B789", "Boeing 787-9 Dreamliner"},
    {"B78X", "Boeing 787-10 Dreamliner"},
    {"BCS1", "Airbus A220-100"},
    {"BCS3", "Airbus A220-300"},
    {"C130", "Lockheed C-130 Hercules"},
    {"C135", "Boeing C-135 Stratolifter"},
    {"C17", "Boeing C-17 Globemaster III"},
    {"C295", "Airbus C295"},
    {"C30J", "Lockheed Martin C-130J Super Hercules"},
    {"C56X", "Cessna Citation Excel"},
    {"C5M", "Lockheed Martin C-5M Super Galaxy"},
    {"C680", "Cessna Citation Sovereign"},
    {"CRJ2", "Bombardier CRJ200"},
    {"CRJ9", "Bombardier CRJ900"},
    {"DH8D", "De Havilland Canada Dash 8-400"},
    {"E145", "Embraer ERJ145"},
    {"E190", "Embraer E190"},
    {"E195", "Embraer E195"},
    {"E290", "Embraer E190-E2"},
    {"E295", "Embraer E195-E2"},
    {"E3TF", "Boeing E-3 Sentry"},
    {"E75L", "Embraer E175"},
    {"EUFI", "Eurofighter Typhoon"},
    {"F15", "McDonnell Douglas F-15 Eagle"},
    {"F16", "General Dynamics F-16 Fighting Falcon"},
    {"F35", "Lockheed Martin F-35 Lightning II"},
    {"GLEX", "Bombardier Global Express"},
    {"H60", "Sikorsky H-60 Black Hawk"},
    {"IL76", "Ilyushin Il-76"},
    {"K35R", "Boeing KC-135R Stratotanker"},
    {"KC30", "Airbus A330 MRTT"},
    {"KC46", "Boeing KC-46 Pegasus"},
    {"P8", "Boeing P-8 Poseidon"},
    {"PC12", "Pilatus PC-12"},
    {"RFAL", "Dassault Rafale"},
    {"TEX2", "Beechcraft T-6 Texan II"},
    {"V22", "Bell Boeing V-22 Osprey"},
  };
  unsigned lo = 0, hi = sizeof(types) / sizeof(types[0]);
  while (lo < hi) {
    const unsigned mid = lo + (hi - lo) / 2;
    const int cmp = strcmp(code, types[mid].code);
    if (cmp == 0) return types[mid].name;
    if (cmp > 0) lo = mid + 1;
    else hi = mid;
  }
  return nullptr;
}
