// MeteoPlaneRadar - vyvoj / development: chiptron.cz
// =============================================================================
//  MeteoPlaneRadar - meteoradar CHMU: stahovani srazkoveho kompozitu.
//  Geographic bounds and latest frame for storm monitoring.
// =============================================================================
#pragma once
#include <Arduino.h>

#define CHMU_INDEX_URL        "https://opendata.chmi.cz/meteorology/weather/radar/composite/maxz/png/"

// Geograficke ohraniceni CELEHO obrazku PNG (dle dokumentace CHMU).
//   z.d. 11,267 - 20,770 ; z.s. 48,047 - 52,167
#define CHMU_LON_LEFT   11.267f
#define CHMU_LON_RIGHT  20.770f
#define CHMU_LAT_TOP    52.167f
#define CHMU_LAT_BOTTOM 48.047f

// Ohraniceni skutecnych DAT (uzsi nez cely obrazek). Za timto rozsahem je v PNG
// vlevo? ne - nahore titulek "CZRAD - Z: MAX ..." a vpravo barevna skala/okraj.
// Tyto oblasti maskujeme na cerno, aby se nezobrazovaly jako srazky.
#define CHMU_LON_DATA_RIGHT 19.624f
#define CHMU_LAT_DATA_TOP   51.458f

#define CHMU_MAX_PNG 131072      // max velikost jednoho PNG (~15-30 kB, rezerva)

// Latest unmasked frame for storm monitoring.
bool CHMU_FetchLatest(uint8_t* buf, size_t cap, size_t* outSize, String* name);
String CHMU_TimeTextFromName(const String& name);
