// =============================================================================
//  MeteoPlaneRadar
//  Interface language (Czech / English / Slovak) - one table, two spellings.
//
//  The display and the web need DIFFERENT Czech. The built-in GFX font is 7-bit
//  ASCII, so anything drawn on the panel has to be written without diacritics
//  ("Predpoved"); a browser has no such problem and gets the real thing
//  ("Predpoved" with the accents). Keeping both in one table means a string can
//  never be updated in one place and forgotten in the other.
//
//  English needs only one spelling, so it is stored once and used for both.
//  Slovak (0.8.6) has both spellings like Czech.
//
//  The web PAGE does its own translation in JavaScript - it ships both
//  languages and picks one from the config. Only the strings that C code has to
//  produce (captive portal labels, JSON status text) live here.
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
// =============================================================================
#pragma once
#include <Arduino.h>

#define LANG_CZ 0
#define LANG_EN 1
#define LANG_SK 2   // 0.8.6
#define LANG_N  3

// X(id, czech for the DISPLAY (ASCII only), czech for the WEB (UTF-8), english,
//    slovak ASCII, slovak UTF-8)
//
// One list, three columns - the enum and every table below are generated from
// it, so they cannot drift apart.
#define LANG_STRINGS(X) \
  X(S_WIFI_WAIT,     "Cekam na WiFi",      "Čekám na WiFi",      "Waiting for WiFi", "Cakam na WiFi", "Čakám na WiFi") \
  X(S_DOWNLOADING,   "Stahuji...",         "Stahuji...",         "Downloading...", "Stahujem...", "Sťahujem...") \
  X(S_LOADING,       "Nacitam...",         "Načítám...",         "Loading...", "Nacitavam...", "Načítavam...") \
  X(S_ERROR,         "Chyba",              "Chyba",              "Error", "Chyba", "Chyba") \
  X(S_SRC_DOWN,      "Zdroj nedostupny",   "Zdroj nedostupný",   "Source unavailable", "Zdroj nedostupny", "Zdroj nedostupný") \
  X(S_OK,            "OK",                 "OK",                 "OK", "OK", "OK") \
  X(S_NO_LOCATION,   "Nastav polohu",      "Nastavte polohu",    "Set your location", "Nastavte polohu", "Nastavte polohu") \
  X(S_KM,            "km",                 "km",                 "km", "km", "km") \
  X(S_SETTINGS,      "Nastaveni",          "Nastavení",          "Settings", "Nastavenia", "Nastavenia") \
  X(S_BRIGHTNESS,    "Jas",                "Jas",                "Brightness", "Jas", "Jas") \
  X(S_NOT_CONNECTED, "nepripojeno",        "nepřipojeno",        "not connected", "nepripojene", "nepripojené") \
  X(S_TOP,           "Nahore",             "Nahoře",             "Top", "Hore", "Hore") \
  X(S_UNITS_AVIA,    "Jednotky: letecke",  "Jednotky: letecké",  "Units: aviation", "Jednotky: letecke", "Jednotky: letecké") \
  X(S_UNITS_METRIC,  "Jednotky: metricke", "Jednotky: metrické", "Units: metric", "Jednotky: metricke", "Jednotky: metrické") \
  X(S_WEB_HINT,      "Nastaveni v prohlizeci:", "Nastavení v prohlížeči:", "Settings in a browser:", "Nastavenia v prehliadaci:", "Nastavenia v prehliadači:") \
  X(S_AIRCRAFT,      "Letadel",            "Letadel",            "Aircraft", "Lietadiel", "Lietadiel") \
  X(S_ALTITUDE,      "Vyska",              "Výška",              "Altitude", "Vyska", "Výška") \
  X(S_SPEED,         "Rychlost",           "Rychlost",           "Speed", "Rychlost", "Rýchlosť") \
  X(S_TRACK,         "Kurz",               "Kurz",               "Track", "Kurz", "Kurz") \
  X(S_CLIMB,         "Stoupani",           "Stoupání",           "Climb", "Stupanie", "Stúpanie") \
  X(S_TYPE,          "Typ",                "Typ",                "Type", "Typ", "Typ") \
  X(S_FROM,          "Z",                  "Z",                  "From", "Z", "Z") \
  X(S_TO,            "Do",                 "Do",                 "To", "Do", "Do") \
  X(S_ROUTE_WAIT,    "zjistuji trasu",     "zjišťuji trasu",     "looking up route", "zistujem trasu", "zisťujem trasu") \
  X(S_SIGNAL_LOST,   "signal ztracen",     "signál ztracen",     "signal lost", "signal strateny", "signál stratený") \
  X(S_UNKNOWN,       "neznamy",            "neznámý",            "unknown", "neznamy", "neznámy") \
  X(S_EMERGENCY,     "NOUZE",              "NOUZE",              "EMERGENCY", "NUDZA", "NÚDZA") \
  X(S_HIJACK,        "UNOS",               "ÚNOS",               "HIJACK", "UNOS", "ÚNOS") \
  X(S_RADIO_FAIL,    "BEZ RADIA",          "BEZ RÁDIA",          "RADIO FAIL", "BEZ RADIA", "BEZ RÁDIA") \
  X(S_METEORADAR,    "Meteoradar",         "Meteoradar",         "Weather radar", "Meteoradar", "Meteoradar") \
  X(S_NOW,           "nyni",               "nyní",               "now", "teraz", "teraz") \
  X(S_MIN,           "min",                "min",                "min", "min", "min") \
  X(S_WHOLE_CZ,      "cela CR",            "celá ČR",            "whole CZ", "cela CR", "celá ČR") \
  X(S_LOADING_NEWER, "nacitam novejsi snimky...", "načítám novější snímky...", "loading newer frames...", "nacitavam novsie snimky...", "načítavam novšie snímky...") \
  X(S_OLD_DATA,      "bez spojeni, zobrazena starsi data", "bez spojení, zobrazena starší data", "no link, showing older data", "bez spojenia, zobrazene starsie data", "bez spojenia, zobrazené staršie dáta") \
  X(S_FRAME_WIDE,    "snimek moc siroky",  "snímek moc široký",  "frame too wide", "snimka prilis siroka", "snímka príliš široká") \
  X(S_FORECAST,      "Predpoved",          "Předpověď",          "Forecast", "Predpoved", "Predpoveď") \
  X(S_POLLEN,        "Pyl",                "Pyl",                "Pollen", "Pel", "Peľ") \
  X(S_TODAY,         "dnes",               "dnes",               "today", "dnes", "dnes") \
  X(S_OLD_PLANES,    "stara data",         "stará data",         "old data", "stare data", "staré dáta") \
  X(S_NO_PLANE_DATA, "bez dat o letadlech", "bez dat o letadlech", "no aircraft data", "bez dat o lietadlach", "bez dát o lietadlách") \
  X(S_PAUSE,         "pauza",              "pauza",              "pause", "pauza", "pauza")

enum StrId : uint16_t {
#define X(id, cz, czw, en, sk, skw) id,
  LANG_STRINGS(X)
#undef X
  STR_COUNT
};

void    Lang_Set(uint8_t lang);     // LANG_CZ / LANG_EN / LANG_SK; anything else = CZ
uint8_t Lang_Get();

// For the PANEL - ASCII only, safe with the built-in font.
const char* T(StrId id);

// Calendar names in the active language. Both are ASCII-only: they are drawn on
// the clock and forecast screens, never sent to a browser.
// wday 0 = Sunday (matches struct tm), mon 0 = January.
const char* Lang_WeekdayShort(int wday);
const char* Lang_MonthName(int mon);

// A string written straight into the code rather than into the table above,
// in all three languages: Czech plain/accented, English, Slovak plain/accented.
// The accented spellings are used when a smooth typeface can draw them.
const char* Lang_Pick(const char* czPlain, const char* czAcc, const char* en,
                      const char* skPlain, const char* skAcc);
#define LT(czPlain, czAcc, en, skPlain, skAcc) Lang_Pick(czPlain, czAcc, en, skPlain, skAcc)
// The language code the web services understand: "cs", "en", "sk".
const char* Lang_Code();
// Czech / Slovak letters (UTF-8) down to ASCII for the built-in pixel font,
// which has no accents: "Švýcarsko" -> "Svycarsko".
void Lang_ToAscii(char* dst, size_t cap, const char* src);
