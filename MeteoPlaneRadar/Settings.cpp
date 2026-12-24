// =============================================================================
//  MeteoPlaneRadar
//  Persisted settings - storage in NVS + JSON serialisation for the web UI.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "Settings.h"
#include <Preferences.h>
#include <string.h>
#include <ctype.h>

static Preferences prefs;
static const char* NS = "planeradar";

// --- WiFi ---
// Slot 0 lives under the original keys, so an updated device keeps its network.
static char s_ssid[WIFI_SLOTS][33]  = {};
static char s_wpass[WIFI_SLOTS][65] = {};
static const char* const SSID_KEY[WIFI_SLOTS] = { "ssid", "ssid1", "ssid2" };
static const char* const PASS_KEY[WIFI_SLOTS] = { "wpass", "wpass1", "wpass2" };

// --- Location ---
static double  s_lat = DEFAULT_LAT;
static double  s_lon = DEFAULT_LON;
static bool    s_hasLoc = false;

// --- Brightness / night mode ---
static uint8_t s_briDay   = 80;
static uint8_t s_briNight = 25;
static bool    s_nightAuto = true;
static int8_t  s_nightOff  = 0;
static bool    s_isNight   = false;
// 0.9.2: what the automatic switch follows, and the clock window for it.
static uint8_t  s_nightSrc  = NIGHT_SRC_SUN;
static uint16_t s_nightFrom = 22 * 60, s_nightTo = 6 * 60;   // minutes of the day
// 0.9.2: the display switched off for part of the night.
static bool     s_darkOn = false;
static uint16_t s_darkFrom = 23 * 60, s_darkTo = 6 * 60;
static bool     s_darkAlerts = true;          // an alert lights it up
// 0.9.3: clock screen layout.
static uint8_t  s_clockLay = CLOCK_LAYOUT_BASIC;

// --- Misc ---
static bool    s_metric = false;

// The data-screen bits in NVS keep their existing indices.
static constexpr uint8_t LEGACY_SCREEN_MASK = (1u << SCREEN_SETTINGS_I) - 1;
static constexpr uint8_t ISS_SCREEN_BIT = 1u << SCREEN_ISS_I;
static constexpr uint8_t DEFAULT_SCREEN_MASK = LEGACY_SCREEN_MASK | ISS_SCREEN_BIT;
static constexpr uint8_t DATA_SCREEN_MASK = DEFAULT_SCREEN_MASK | (1u << SCREEN_CHATGPT_I);
static uint8_t  s_scrMask = DEFAULT_SCREEN_MASK;
// Keep the stored Settings index stable across firmware versions.
static constexpr uint8_t SETTINGS_STORAGE_INDEX = 6;
static constexpr uint8_t ISS_STORAGE_INDEX = 7;
static constexpr uint8_t CHATGPT_STORAGE_INDEX = 8;
static uint16_t s_autoRot = 0;
static uint8_t  s_dotsHide = 0;               // 0.9.1: seconds, 0 = always shown
static bool    s_mtLegend = true;
static bool    s_plLegend = true;           // colour/altitude legend on the aircraft radar
static bool    s_route = true;                // 0.9.1: "from - to" in the aircraft detail

static constexpr uint8_t AIRLINE_DISPLAY_DEFAULT = PLANE_MAP_AIRLINE_LOGOS | PLANE_DETAIL_AIRLINE_NAME;
static constexpr uint8_t PLANE_MAP_DEFAULT = PLANE_MAP_LAKES | PLANE_MAP_AIRPORTS | PLANE_MAP_CITY_NAMES
                                             | AIRLINE_DISPLAY_DEFAULT;
// Older preference bytes had no airline bits. The marker distinguishes them
// from a new preference byte in which both airline options were turned off.
static constexpr uint8_t PLANE_MAP_AIRLINE_SETTINGS_SAVED = 1u << 7;
static uint8_t s_planeMap = PLANE_MAP_DEFAULT;
static bool s_planeMilitary = false;
// Icon size on the radar, in percent of the base silhouette size.
static uint16_t s_iconScale = PLANE_ICON_SCALE_DEFAULT;
static uint16_t s_airlineLogoScale = AIRLINE_LOGO_SCALE_DEFAULT;
static uint16_t clampAirlineLogoScale(uint16_t pct) {
  if (pct < AIRLINE_LOGO_SCALE_MIN) return AIRLINE_LOGO_SCALE_MIN;
  if (pct > AIRLINE_LOGO_SCALE_MAX) return AIRLINE_LOGO_SCALE_MAX;
  return pct;
}
static constexpr struct { const char* key; PlaneMapFlag flag; } PLANE_MAP_TOGGLES[] = {
  {"planeLakes", PLANE_MAP_LAKES},
  {"planeAirports", PLANE_MAP_AIRPORTS},
  {"planeCityNames", PLANE_MAP_CITY_NAMES},
  {"planeAirlineLogos", PLANE_MAP_AIRLINE_LOGOS},
  {"planeAirlineName", PLANE_DETAIL_AIRLINE_NAME},
};

static uint8_t  s_routeSrc = ROUTE_SRC_LOL;     // 0.9.8: route source asked first

// --- Clock appearance ---
static uint8_t  s_secStyle = SEC_STYLE_DOTS;
static uint16_t s_clockCol = 0xFFFF;   // white
static uint16_t s_secCol   = 0x05FF;   // cyan
static uint8_t  s_clkFont  = CLOCK_FONT_DEFAULT;

// --- Altitude colours ---
static uint16_t s_altBand[3] = { ALT_BAND1_M_DEFAULT, ALT_BAND2_M_DEFAULT, ALT_BAND3_M_DEFAULT };
static uint16_t s_altCol[4]  = { ALT_COL0_DEFAULT, ALT_COL1_DEFAULT, ALT_COL2_DEFAULT, ALT_COL3_DEFAULT };
static const char* const ALT_BAND_KEY[3] = { "ab0", "ab1", "ab2" };
static const char* const ALT_COL_KEY[4]  = { "acol0", "acol1", "acol2", "acol3" };

// --- Storm watch, aircraft nearby, window ---
static bool     s_stOnly = false;
static uint8_t  s_stDbz  = STORM_DBZ_DEFAULT;
static uint16_t s_stKm   = STORM_KM_DEFAULT;
static PlaneSource s_planeSource = PLANE_SRC_ADSBFI;
static char s_tar1090Url[TAR1090_URL_MAX + 1] = "";
static char s_chatGPTQuotaUrl[CHATGPT_QUOTA_URL_MAX + 1] = "";
static uint8_t s_planeTrailMin = 0;
static uint8_t s_planePollSec = 0;
static bool     s_paOn   = false;
static uint16_t s_paKm   = PLANE_ALERT_KM_DEFAULT;
static uint16_t s_paSec  = PLANE_ALERT_SEC_DEFAULT;
static uint8_t  s_paMode = PA_MODE_DETAIL;   // 0.9.9: see Settings.h
static bool     s_winOn  = false;
static uint16_t s_winW   = WINDOW_WIDTH_DEFAULT;
static uint16_t s_winKm  = WINDOW_KM_DEFAULT;

// --- Aircraft filters ---
static uint16_t s_altMin = 0;
static uint16_t s_altMax = 60000;
static bool     s_onlyCs = false;
static bool     s_sqAlert = true;
static bool     s_buzzerQuotaReset = false;
static bool     s_buzzerQuotaEmpty = false;
static bool     s_buzzerSquawk = false;
static char     s_watch[10] = "";

// --- UI state ---
static uint8_t  s_rngP = 1;
static uint8_t  s_rngM = 1;
static uint8_t  s_scr  = SCREEN_PLANES_I;
static uint16_t s_top  = 0;
static int      s_oldWinAz = -1;    // 0.8.6 migration, see Settings_Begin

// --- Admin password (see the note in Settings.h) ---
static char s_pw[33] = "";

static bool          s_uiDirty   = false;
static unsigned long s_uiDirtyAt = 0;
static void markDirty() { s_uiDirty = true; s_uiDirtyAt = millis(); }

// Immediate write for the settings that are changed rarely and deliberately
// (web UI, portal) rather than by dragging a finger.
static void putU8(const char* k, uint8_t v) {
  if (prefs.begin(NS, false)) { prefs.putUChar(k, v); prefs.end(); }
}
static void putU16(const char* k, uint16_t v) {
  if (prefs.begin(NS, false)) { prefs.putUShort(k, v); prefs.end(); }
}
static void putBool(const char* k, bool v) {
  if (prefs.begin(NS, false)) { prefs.putBool(k, v); prefs.end(); }
}
static void putStr(const char* k, const char* v) {
  if (prefs.begin(NS, false)) { prefs.putString(k, v); prefs.end(); }
}

void Settings_Begin() {
  bool migrateRotate = false;
  if (prefs.begin(NS, true)) {
    s_lat    = prefs.getDouble("lat", DEFAULT_LAT);
    s_lon    = prefs.getDouble("lon", DEFAULT_LON);
    s_hasLoc = prefs.getBool("hasLoc", false);
    // "bl" was the single brightness value up to 0.5.5 - reuse it as the day
    // level so an updated device does not suddenly go dark.
    s_briDay   = prefs.getUChar("bl", 80);
    s_briNight = prefs.getUChar("blN", 25);
    s_nightAuto = prefs.getBool("nAuto", true);
    s_nightOff  = (int8_t)prefs.getChar("nOff", 0);
    s_nightSrc  = prefs.getUChar("nSrc", NIGHT_SRC_SUN);
    if (s_nightSrc > NIGHT_SRC_CLOCK) s_nightSrc = NIGHT_SRC_SUN;
    s_nightFrom = prefs.getUShort("nFrom", 22 * 60) % 1440;
    s_nightTo   = prefs.getUShort("nTo", 6 * 60) % 1440;
    s_darkOn    = prefs.getBool("dkOn", false);
    s_darkFrom  = prefs.getUShort("dkFrom", 23 * 60) % 1440;
    s_darkTo    = prefs.getUShort("dkTo", 6 * 60) % 1440;
    s_darkAlerts = prefs.getBool("dkAl", true);
    s_clockLay  = prefs.getUChar("clkLay", CLOCK_LAYOUT_BASIC);
    if (s_clockLay > CLOCK_LAYOUT_HOURS) s_clockLay = CLOCK_LAYOUT_BASIC;
    s_metric = prefs.getBool("metric", false);
    const uint8_t legacyMask = prefs.getUChar("scrM", LEGACY_SCREEN_MASK) & LEGACY_SCREEN_MASK;
    s_scrMask = prefs.getUChar("scrM2", legacyMask | ISS_SCREEN_BIT) & DATA_SCREEN_MASK;
    if (s_scrMask == 0) s_scrMask = DEFAULT_SCREEN_MASK;
    // Cycling interval moved from minutes to seconds - see Settings.h. The old
    // key is converted exactly once, so an updated device keeps its setting.
    if (prefs.isKey("autoRS")) {
      s_autoRot = prefs.getUShort("autoRS", 0);
    } else {
      s_autoRot = (uint16_t)prefs.getUChar("autoR", 0) * 60;
      migrateRotate = true;          // written below, the handle is read-only here
    }
    s_dotsHide = prefs.getUChar("dotsH", 0);
    if (s_dotsHide > 60) s_dotsHide = 60;
    s_mtLegend = prefs.getBool("mtLeg", true);
    s_plLegend = prefs.getBool("plLeg", true);
    s_route    = prefs.getBool("route", true);
    s_planeMilitary = prefs.getBool("plMil", false);
    const uint8_t savedPlaneMap = prefs.getUChar("planeMap", PLANE_MAP_DEFAULT);
    s_planeMap = savedPlaneMap & (PLANE_MAP_DEFAULT | PLANE_MAP_IATA | PLANE_MAP_AIRLINE_TRANSPARENT);
    if (!(savedPlaneMap & PLANE_MAP_AIRLINE_SETTINGS_SAVED)) s_planeMap |= AIRLINE_DISPLAY_DEFAULT;
    s_iconScale = prefs.getUShort("icSc", PLANE_ICON_SCALE_DEFAULT);
    s_airlineLogoScale = prefs.getUShort("airLogoSc", AIRLINE_LOGO_SCALE_DEFAULT);
    s_routeSrc = prefs.getUChar("rtSrc", ROUTE_SRC_LOL) == ROUTE_SRC_DB ? ROUTE_SRC_DB : ROUTE_SRC_LOL;
    s_secStyle = prefs.getUChar("secSt", SEC_STYLE_DOTS);
    s_clockCol = prefs.getUShort("clkC", 0xFFFF);
    s_secCol   = prefs.getUShort("secC", 0x05FF);
    s_clkFont  = prefs.getUChar("clkF", CLOCK_FONT_DEFAULT);
    for (int i = 0; i < 3; i++) s_altBand[i] = prefs.getUShort(ALT_BAND_KEY[i], s_altBand[i]);
    for (int i = 0; i < 4; i++) s_altCol[i]  = prefs.getUShort(ALT_COL_KEY[i], s_altCol[i]);
    s_stOnly = prefs.getBool("stOnly", false);
    s_stDbz  = prefs.getUChar("stDbz", STORM_DBZ_DEFAULT);
    s_stKm   = prefs.getUShort("stKm", STORM_KM_DEFAULT);
    s_planeSource = prefs.getUChar("planeSrc", PLANE_SRC_ADSBFI) == PLANE_SRC_TAR1090
                    ? PLANE_SRC_TAR1090 : PLANE_SRC_ADSBFI;
    if (prefs.isKey("tar1090Url")) prefs.getString("tar1090Url", s_tar1090Url, sizeof(s_tar1090Url));
    if (prefs.isKey("quotaUrl")) prefs.getString("quotaUrl", s_chatGPTQuotaUrl, sizeof(s_chatGPTQuotaUrl));
    s_planeTrailMin = prefs.getUChar("planeTrailMin", 0);
    if (s_planeTrailMin > PLANE_TRAIL_MAX_MIN) s_planeTrailMin = 0;
    s_planePollSec = prefs.getUChar("planePollSec", 0);
    if (s_planePollSec > PLANE_POLL_MAX_SEC) s_planePollSec = 0;
    s_paOn   = prefs.getBool("paOn", false);
    s_paKm   = prefs.getUShort("paKm", PLANE_ALERT_KM_DEFAULT);
    s_paSec  = prefs.getUShort("paSec", PLANE_ALERT_SEC_DEFAULT);
    // 0.9.9: 0.9.8 stored a checkbox; "no detail" there is "radar only" here.
    s_paMode = prefs.isKey("paMode") ? prefs.getUChar("paMode", PA_MODE_DETAIL)
             : (prefs.getBool("paDet", true) ? PA_MODE_DETAIL : PA_MODE_RADAR);
    if (s_paMode > PA_MODE_RADAR) s_paMode = PA_MODE_DETAIL;
    s_winOn  = prefs.getBool("winOn", false);
    // 0.8.6: the window direction is the top of the radar now (see
    // Settings_WindowAz). The old key is read once below and then dropped.
    if (prefs.isKey("winAz")) { s_oldWinAz = (int)prefs.getUShort("winAz", 0); }
    s_winW   = prefs.getUShort("winW", WINDOW_WIDTH_DEFAULT);
    s_winKm  = prefs.getUShort("winKm", WINDOW_KM_DEFAULT);
    s_altMin = prefs.getUShort("altLo", 0);
    s_altMax = prefs.getUShort("altHi", 60000);
    s_onlyCs = prefs.getBool("onlyCs", false);
    s_sqAlert = prefs.getBool("sqAl", true);
    s_buzzerQuotaReset = prefs.getBool("buzzQReset", false);
    s_buzzerQuotaEmpty = prefs.getBool("buzzQEmpty", false);
    s_buzzerSquawk = prefs.getBool("buzzSquawk", false);
    prefs.getString("watch", s_watch, sizeof(s_watch));
    s_rngP   = prefs.getUChar("rngP", 1);
    s_rngM   = prefs.getUChar("rngM", 1);
    const uint8_t storedScreen = prefs.getUChar("scr", SCREEN_PLANES_I);
    if (storedScreen == CHATGPT_STORAGE_INDEX) {
      s_scr = SCREEN_CHATGPT_I;
    } else if (storedScreen == ISS_STORAGE_INDEX) {
      s_scr = SCREEN_ISS_I;
    } else if (storedScreen == SETTINGS_STORAGE_INDEX) {
      s_scr = SCREEN_SETTINGS_I;
    } else {
      s_scr = storedScreen < SCREEN_SETTINGS_I ? storedScreen : SCREEN_N;
    }
    s_top    = prefs.getUShort("topb", 0);
    prefs.getString("pw", s_pw, sizeof(s_pw));
    for (int i = 0; i < WIFI_SLOTS; i++) {
      // isKey() first: getString() on a missing key logs an error line for
      // every empty slot on every boot.
      if (prefs.isKey(SSID_KEY[i])) prefs.getString(SSID_KEY[i], s_ssid[i], sizeof(s_ssid[i]));
      if (prefs.isKey(PASS_KEY[i])) prefs.getString(PASS_KEY[i], s_wpass[i], sizeof(s_wpass[i]));
    }
    prefs.end();
  }

  // 0.8.6 migration: a window direction set before the merge becomes the
  // orientation of the radar, if the window view was actually in use.
  if (s_oldWinAz >= 0) {
    if (prefs.begin(NS, false)) {
      if (s_winOn) {
        s_top = (uint16_t)((((s_oldWinAz % 360) + 22) / 45 * 45) % 360);
        prefs.putUShort("topb", s_top);
      }
      prefs.remove("winAz");
      prefs.end();
    }
    s_oldWinAz = -1;
  }

  if (s_altMax == 0) s_altMax = 60000;
  if (s_autoRot > 3600) s_autoRot = 3600;
  if (s_iconScale < PLANE_ICON_SCALE_MIN) s_iconScale = PLANE_ICON_SCALE_MIN;
  if (s_iconScale > PLANE_ICON_SCALE_MAX) s_iconScale = PLANE_ICON_SCALE_MAX;
  s_airlineLogoScale = clampAirlineLogoScale(s_airlineLogoScale);
  if (s_clkFont > CLOCK_FONT_MAX) s_clkFont = CLOCK_FONT_DEFAULT;
  if (!(s_altBand[0] < s_altBand[1] && s_altBand[1] < s_altBand[2])) {
    s_altBand[0] = ALT_BAND1_M_DEFAULT; s_altBand[1] = ALT_BAND2_M_DEFAULT; s_altBand[2] = ALT_BAND3_M_DEFAULT;
  }
  if (migrateRotate && prefs.begin(NS, false)) {
    prefs.putUShort("autoRS", s_autoRot);
    prefs.remove("autoR");           // the old key would only confuse later
    prefs.end();
    if (s_autoRot) Serial.printf("Settings: screen cycling interval converted to %u s\n", s_autoRot);
  }
}

// --- WiFi -------------------------------------------------------------------
const char* Settings_WifiSsid(uint8_t slot) { return slot < WIFI_SLOTS ? s_ssid[slot]  : ""; }
const char* Settings_WifiPass(uint8_t slot) { return slot < WIFI_SLOTS ? s_wpass[slot] : ""; }
bool Settings_HasWifi() {
  for (int i = 0; i < WIFI_SLOTS; i++) if (s_ssid[i][0]) return true;
  return false;
}

static void storeWifiSlots() {
  if (!prefs.begin(NS, false)) return;
  for (int i = 0; i < WIFI_SLOTS; i++) {
    prefs.putString(SSID_KEY[i], s_ssid[i]);
    prefs.putString(PASS_KEY[i], s_wpass[i]);
  }
  prefs.end();
}

static void copyStr(char* dst, size_t cap, const char* src) {
  strncpy(dst, src ? src : "", cap - 1);
  dst[cap - 1] = '\0';
}

void Settings_SetWifiSlot(uint8_t slot, const char* ssid, const char* pass) {
  if (slot >= WIFI_SLOTS) return;
  if (!ssid || !*ssid) {
    s_ssid[slot][0] = '\0';
    s_wpass[slot][0] = '\0';
  } else {
    // A renamed slot with no password typed keeps nothing: the old password
    // belonged to a different network.
    const bool sameNet = strcmp(s_ssid[slot], ssid) == 0;
    copyStr(s_ssid[slot], sizeof(s_ssid[slot]), ssid);
    if (pass)          copyStr(s_wpass[slot], sizeof(s_wpass[slot]), pass);
    else if (!sameNet) s_wpass[slot][0] = '\0';
  }
  storeWifiSlots();
}

void Settings_SetWifi(const char* ssid, const char* pass) {
  if (!ssid || !*ssid) return;
  // Already known: just the password.
  for (int i = 0; i < WIFI_SLOTS; i++) {
    if (strcmp(s_ssid[i], ssid) == 0) {
      copyStr(s_wpass[i], sizeof(s_wpass[i]), pass);
      storeWifiSlots();
      return;
    }
  }
  // New: first place, the others move down and the last one falls off. The
  // network just typed in is the one the user wants now.
  for (int i = WIFI_SLOTS - 1; i > 0; i--) {
    memcpy(s_ssid[i],  s_ssid[i - 1],  sizeof(s_ssid[i]));
    memcpy(s_wpass[i], s_wpass[i - 1], sizeof(s_wpass[i]));
  }
  copyStr(s_ssid[0],  sizeof(s_ssid[0]),  ssid);
  copyStr(s_wpass[0], sizeof(s_wpass[0]), pass);
  storeWifiSlots();
}

void Settings_ClearWifi() {
  memset(s_ssid, 0, sizeof(s_ssid));
  memset(s_wpass, 0, sizeof(s_wpass));
  storeWifiSlots();
}

// --- Location ---------------------------------------------------------------
double Settings_Lat() { return s_lat; }
double Settings_Lon() { return s_lon; }
bool   Settings_HasLocation() { return s_hasLoc; }

void Settings_SetLocation(double lat, double lon) {
  s_lat = lat; s_lon = lon; s_hasLoc = true;
  if (prefs.begin(NS, false)) {
    prefs.putDouble("lat", lat);
    prefs.putDouble("lon", lon);
    prefs.putBool("hasLoc", true);
    prefs.end();
  }
}

// --- Brightness -------------------------------------------------------------
uint8_t Settings_Backlight()   { return s_isNight ? s_briNight : s_briDay; }
uint8_t Settings_BrightDay()   { return s_briDay; }

// Dragging the slider used to write flash on every touch sample - dozens of
// erase/write cycles for one adjustment. It goes through the same debounce as
// the rest of the UI state.
void Settings_SetBacklight(uint8_t pct) {
  if (s_isNight) { if (pct == s_briNight) return; s_briNight = pct; }
  else           { if (pct == s_briDay)   return; s_briDay   = pct; }
  markDirty();
}
void Settings_SetBrightDay(uint8_t pct)   { if (pct != s_briDay)   { s_briDay = pct;   markDirty(); } }
void Settings_SetBrightNight(uint8_t pct) { if (pct != s_briNight) { s_briNight = pct; markDirty(); } }
bool Settings_NightAuto() { return s_nightAuto; }
void Settings_SetNightAuto(bool on) { s_nightAuto = on; putBool("nAuto", on); }
int8_t Settings_NightOffsetMin() { return s_nightOff; }
void   Settings_SetNightOffsetMin(int8_t m) {
  if (m >  NIGHT_OFFSET_MIN_LIMIT) m =  NIGHT_OFFSET_MIN_LIMIT;
  if (m < -NIGHT_OFFSET_MIN_LIMIT) m = -NIGHT_OFFSET_MIN_LIMIT;
  s_nightOff = m;
  if (prefs.begin(NS, false)) { prefs.putChar("nOff", m); prefs.end(); }
}
bool Settings_IsNight() { return s_isNight; }
void Settings_SetNight(bool night) { s_isNight = night; }

// 0.9.2 -----------------------------------------------------------------------
uint8_t  Settings_NightSource() { return s_nightSrc; }
void     Settings_SetNightSource(uint8_t s) {
  if (s > NIGHT_SRC_CLOCK) s = NIGHT_SRC_SUN;
  if (s != s_nightSrc) { s_nightSrc = s; putU8("nSrc", s); }
}
uint16_t Settings_NightFromMin() { return s_nightFrom; }
uint16_t Settings_NightToMin()   { return s_nightTo; }
void     Settings_SetNightWindow(uint16_t from, uint16_t to) {
  from %= 1440; to %= 1440;
  if (from != s_nightFrom) { s_nightFrom = from; putU16("nFrom", from); }
  if (to != s_nightTo)     { s_nightTo = to;     putU16("nTo", to); }
}
bool     Settings_DarkOn() { return s_darkOn; }
void     Settings_SetDarkOn(bool on) { if (on != s_darkOn) { s_darkOn = on; putBool("dkOn", on); } }
uint16_t Settings_DarkFromMin() { return s_darkFrom; }
uint16_t Settings_DarkToMin()   { return s_darkTo; }
void     Settings_SetDarkWindow(uint16_t from, uint16_t to) {
  from %= 1440; to %= 1440;
  if (from != s_darkFrom) { s_darkFrom = from; putU16("dkFrom", from); }
  if (to != s_darkTo)     { s_darkTo = to;     putU16("dkTo", to); }
}
bool     Settings_DarkAlerts() { return s_darkAlerts; }
void     Settings_SetDarkAlerts(bool on) { if (on != s_darkAlerts) { s_darkAlerts = on; putBool("dkAl", on); } }
uint8_t  Settings_ClockLayout() { return s_clockLay; }
void     Settings_SetClockLayout(uint8_t l) {
  if (l > CLOCK_LAYOUT_HOURS) l = CLOCK_LAYOUT_BASIC;
  if (l != s_clockLay) { s_clockLay = l; putU8("clkLay", l); }
}

// --- Units ------------------------------------------------------------------
bool Settings_MetricUnits() { return s_metric; }
void Settings_SetMetricUnits(bool metric) { s_metric = metric; putBool("metric", metric); }

// --- Screens ----------------------------------------------------------------
bool Settings_ScreenEnabled(uint8_t idx) {
  if (idx == SCREEN_SETTINGS_I) return true;      // always reachable
  if (idx >= SCREEN_N) return false;
  return (s_scrMask >> idx) & 1;
}

void Settings_SetScreenEnabled(uint8_t idx, bool on) {
  if (idx == SCREEN_SETTINGS_I || idx >= SCREEN_N) return;
  const uint8_t next = on ? s_scrMask | (1u << idx) : s_scrMask & ~(1u << idx);
  // Never allow the last data screen to be turned off. With all of them gone
  // the device would boot into Settings and show nothing else - technically
  // recoverable, but it looks broken.
  if (next == 0 || next == s_scrMask) return;
  s_scrMask = next;
  putU8("scrM2", s_scrMask);
}

uint16_t Settings_AutoRotateSec() { return s_autoRot; }
void     Settings_SetAutoRotateSec(uint16_t s) {
  if (s > 3600) s = 3600;
  s_autoRot = s;
  putU16("autoRS", s);
}

uint8_t Settings_DotsHideSec() { return s_dotsHide; }
void    Settings_SetDotsHideSec(uint8_t s) {
  if (s > 60) s = 60;
  if (s == s_dotsHide) return;
  s_dotsHide = s;
  putU8("dotsH", s);
}

// --- Storm watch ------------------------------------------------------------
bool     Settings_StormOnly() { return s_stOnly; }
void     Settings_SetStormOnly(bool on) { s_stOnly = on; putBool("stOnly", on); }
uint8_t  Settings_StormDbz() { return s_stDbz; }
void     Settings_SetStormDbz(uint8_t dbz) {
  if (dbz < 4) dbz = 4;
  if (dbz > 60) dbz = 60;
  s_stDbz = dbz; putU8("stDbz", dbz);
}
uint16_t Settings_StormKm() { return s_stKm; }
void     Settings_SetStormKm(uint16_t km) {
  if (km < 5) km = 5;
  if (km > 250) km = 250;          // CHMU covers about 500 x 280 km
  s_stKm = km; putU16("stKm", km);
}

// --- Aircraft nearby, window ------------------------------------------------
PlaneSource Settings_DefaultPlaneSource() { return s_planeSource; }
const char* Settings_Tar1090Url() { return s_tar1090Url; }
const char* Settings_ChatGPTQuotaUrl() { return s_chatGPTQuotaUrl; }
uint8_t Settings_PlaneTrailMin() { return s_planeTrailMin; }
uint8_t Settings_PlanePollSec() { return s_planePollSec; }

static bool validFeedUrl(const char* url, size_t maxLength) {
  if (!url || strlen(url) > maxLength) return false;
  if (!*url) return true;
  const char* host = nullptr;
  if (strncmp(url, "http://", 7) == 0) host = url + 7;
  if (strncmp(url, "https://", 8) == 0) host = url + 8;
  if (!host) return false;
  const size_t authorityLen = strcspn(host, "/?");
  if (!authorityLen || host[0] == ':' || memchr(host, '@', authorityLen)) return false;
  for (const char* p = host; *p; ++p) {
    if ((unsigned char)*p <= ' ' || *p == '#' || *p == '\\' || *p == '\x7f') return false;
  }
  return true;
}

bool Settings_ValidTar1090Url(const char* url) {
  return validFeedUrl(url, TAR1090_URL_MAX);
}

bool Settings_ValidChatGPTQuotaUrl(const char* url) {
  return validFeedUrl(url, CHATGPT_QUOTA_URL_MAX);
}

bool     Settings_PlaneAlert() { return s_paOn; }
void     Settings_SetPlaneAlert(bool on) { s_paOn = on; putBool("paOn", on); }
uint16_t Settings_PlaneAlertKm() { return s_paKm; }
void     Settings_SetPlaneAlertKm(uint16_t km) {
  if (km < 1) km = 1;
  if (km > 50) km = 50;
  s_paKm = km; putU16("paKm", km);
}
uint16_t Settings_PlaneAlertSec() { return s_paSec; }
void     Settings_SetPlaneAlertSec(uint16_t s) {
  if (s < 5) s = 5;
  if (s > 300) s = 300;
  s_paSec = s; putU16("paSec", s);
}
uint8_t  Settings_PlaneAlertMode() { return s_paMode; }
void     Settings_SetPlaneAlertMode(uint8_t m) {
  if (m > PA_MODE_RADAR) m = PA_MODE_DETAIL;
  s_paMode = m; putU8("paMode", m);
}
bool     Settings_WindowOn() { return s_winOn; }
void     Settings_SetWindowOn(bool on) { s_winOn = on; putBool("winOn", on); }
// 0.8.6: no setting of its own. The radar is turned so that the direction you
// look out of the window is at the top (that is what the orientation is for),
// so the window faces the top of the radar by definition. Two settings for one
// thing could contradict each other - and the orientation also changes from
// the buttons on the display, which the window setting never followed.
uint16_t Settings_WindowAz() { return s_top; }
uint16_t Settings_WindowWidth() { return s_winW; }
void     Settings_SetWindowWidth(uint16_t deg) {
  if (deg < 10) deg = 10;
  if (deg > 300) deg = 300;
  s_winW = deg; putU16("winW", deg);
}
uint16_t Settings_WindowKm() { return s_winKm; }
void     Settings_SetWindowKm(uint16_t km) {
  if (km < 1) km = 1;
  if (km > 100) km = 100;
  s_winKm = km; putU16("winKm", km);
}

bool Settings_MeteoLegend() { return s_mtLegend; }
void Settings_SetMeteoLegend(bool on) { s_mtLegend = on; putBool("mtLeg", on); }

bool Settings_PlaneLegend() { return s_plLegend; }
void Settings_SetPlaneLegend(bool on) { s_plLegend = on; putBool("plLeg", on); }

// --- Aircraft icon size -----------------------------------------------------
uint16_t Settings_PlaneIconScalePct() { return s_iconScale; }
void Settings_SetPlaneIconScalePct(uint16_t pct) {
  if (pct < PLANE_ICON_SCALE_MIN) pct = PLANE_ICON_SCALE_MIN;
  if (pct > PLANE_ICON_SCALE_MAX) pct = PLANE_ICON_SCALE_MAX;
  if (pct != s_iconScale) { s_iconScale = pct; putU16("icSc", pct); }
}

bool Settings_ShowRoute() { return s_route; }
void Settings_SetShowRoute(bool on) { if (on != s_route) { s_route = on; putBool("route", on); } }
uint8_t Settings_PlaneMapFlags() { return s_planeMap; }
bool Settings_PlaneMilitary() { return s_planeMilitary; }
uint16_t Settings_AirlineLogoScalePct() { return s_airlineLogoScale; }

// --- Flight route source (0.9.8) ---------------------------------------------
uint8_t Settings_RouteSrc() { return s_routeSrc; }
void Settings_SetRouteSrc(uint8_t src) {
  src = src == ROUTE_SRC_DB ? ROUTE_SRC_DB : ROUTE_SRC_LOL;
  if (src == s_routeSrc) return;           // NVS is written only on a change
  s_routeSrc = src;
  putU8("rtSrc", s_routeSrc);
}

// --- Clock appearance -------------------------------------------------------
uint8_t  Settings_SecondsStyle() { return s_secStyle; }
void     Settings_SetSecondsStyle(uint8_t s) { if (s > SEC_STYLE_COMET) s = 0; s_secStyle = s; putU8("secSt", s); }
uint16_t Settings_ClockColor() { return s_clockCol; }
void     Settings_SetClockColor(uint16_t c) { s_clockCol = c; putU16("clkC", c); }
uint16_t Settings_SecondsColor() { return s_secCol; }
void     Settings_SetSecondsColor(uint16_t c) { s_secCol = c; putU16("secC", c); }
uint8_t  Settings_ClockFont() { return s_clkFont; }
void     Settings_SetClockFont(uint8_t f) {
  if (f > CLOCK_FONT_MAX) f = CLOCK_FONT_DEFAULT;
  s_clkFont = f; putU8("clkF", f);
}

// --- Altitude colours -------------------------------------------------------
uint16_t Settings_AltBandM(uint8_t i) { return i < 3 ? s_altBand[i] : 0; }
void     Settings_SetAltBandsM(uint16_t b0, uint16_t b1, uint16_t b2) {
  // Out of order is refused as a whole rather than half-applied: the bands
  // would overlap and an aircraft would fit two colours at once.
  if (!(b0 > 0 && b0 < b1 && b1 < b2 && b2 <= 20000)) return;
  s_altBand[0] = b0; s_altBand[1] = b1; s_altBand[2] = b2;
  if (prefs.begin(NS, false)) {
    for (int i = 0; i < 3; i++) prefs.putUShort(ALT_BAND_KEY[i], s_altBand[i]);
    prefs.end();
  }
}
uint16_t Settings_AltColor(uint8_t band) { return band < 4 ? s_altCol[band] : 0xFFFF; }
void     Settings_SetAltColor(uint8_t band, uint16_t c) {
  if (band >= 4) return;
  s_altCol[band] = c;
  putU16(ALT_COL_KEY[band], c);
}

// --- Aircraft filters -------------------------------------------------------
uint16_t Settings_AltMinFt() { return s_altMin; }
uint16_t Settings_AltMaxFt() { return s_altMax; }
void     Settings_SetAltRangeFt(uint16_t lo, uint16_t hi) {
  if (hi <= lo) { lo = 0; hi = 60000; }           // nonsense range = no filter
  s_altMin = lo; s_altMax = hi;
  if (prefs.begin(NS, false)) {
    prefs.putUShort("altLo", lo); prefs.putUShort("altHi", hi); prefs.end();
  }
}
bool Settings_OnlyWithCallsign() { return s_onlyCs; }
void Settings_SetOnlyWithCallsign(bool on) { s_onlyCs = on; putBool("onlyCs", on); }
bool Settings_SquawkAlert() { return s_sqAlert; }
void Settings_SetSquawkAlert(bool on) { s_sqAlert = on; putBool("sqAl", on); }
bool Settings_BuzzerQuotaReset() { return s_buzzerQuotaReset; }
void Settings_SetBuzzerQuotaReset(bool on) {
  s_buzzerQuotaReset = on;
  putBool("buzzQReset", on);
}
bool Settings_BuzzerQuotaEmpty() { return s_buzzerQuotaEmpty; }
void Settings_SetBuzzerQuotaEmpty(bool on) {
  s_buzzerQuotaEmpty = on;
  putBool("buzzQEmpty", on);
}
bool Settings_BuzzerSquawk() { return s_buzzerSquawk; }
void Settings_SetBuzzerSquawk(bool on) {
  s_buzzerSquawk = on;
  putBool("buzzSquawk", on);
}
const char* Settings_WatchCallsign() { return s_watch; }
void Settings_SetWatchCallsign(const char* s) {
  if (!s) s = "";
  strncpy(s_watch, s, sizeof(s_watch) - 1);
  s_watch[sizeof(s_watch) - 1] = '\0';
  // Compared against callsigns and hex addresses, both of which arrive upper
  // case from adsb.fi - normalise here so the user does not have to.
  for (char* p = s_watch; *p; p++) *p = toupper((unsigned char)*p);
  putStr("watch", s_watch);
}

// --- UI state ---------------------------------------------------------------
uint8_t Settings_PlaneRange() { return s_rngP; }
void    Settings_SetPlaneRange(uint8_t idx) { if (idx != s_rngP) { s_rngP = idx; markDirty(); } }
uint8_t Settings_MeteoRange() { return s_rngM; }
void    Settings_SetMeteoRange(uint8_t idx) { if (idx != s_rngM) { s_rngM = idx; markDirty(); } }
uint16_t Settings_TopBearing() { return s_top; }
void     Settings_SetTopBearing(uint16_t deg) {
  deg %= 360;
  if (deg != s_top) { s_top = deg; markDirty(); }
}
uint8_t Settings_Screen() { return s_scr; }
void    Settings_SetScreen(uint8_t idx) { if (idx != s_scr) { s_scr = idx; markDirty(); } }

// --- Admin password ---------------------------------------------------------
bool Settings_HasAdminPassword() { return s_pw[0] != '\0'; }
const char* Settings_AdminPassword() { return s_pw; }

void Settings_SetAdminPassword(const char* plain) {
  if (!plain) plain = "";
  // "" switches the protection off. Since 0.8.6 this is only called from the
  // dedicated /api/password endpoint, never as a side effect of Save, so an
  // empty field there is a deliberate choice. A single space - the old way
  // the form said "remove" - still means the same.
  if (strcmp(plain, " ") == 0) plain = "";
  strncpy(s_pw, plain, sizeof(s_pw) - 1);
  s_pw[sizeof(s_pw) - 1] = '\0';
  putStr("pw", s_pw);
}

bool Settings_CheckAdminPassword(const char* plain) {
  if (!Settings_HasAdminPassword()) return true;    // protection disabled
  if (!plain) return false;
  // Constant time over the full buffer: comparing only up to the first
  // difference leaks how much of a guess was right.
  uint8_t diff = 0;
  size_t n = sizeof(s_pw);
  for (size_t i = 0; i < n; i++) {
    char a = (i < strlen(plain)) ? plain[i] : '\0';
    diff |= (uint8_t)(a ^ s_pw[i]);
  }
  return diff == 0;
}

// --- Serialisation ----------------------------------------------------------
void Settings_ToJson(JsonObject o) {
  o["lat"] = s_lat;
  o["lon"] = s_lon;
  o["hasLoc"] = s_hasLoc;
  o["metric"] = s_metric;
  o["briDay"] = s_briDay;
  o["briNight"] = s_briNight;
  o["nightAuto"] = s_nightAuto;
  o["nightOffset"] = s_nightOff;
  o["nightSrc"]   = s_nightSrc;      // 0.9.2
  o["nightFrom"]  = s_nightFrom;     // minutes of the day
  o["nightTo"]    = s_nightTo;
  o["darkOn"]     = s_darkOn;
  o["darkFrom"]   = s_darkFrom;
  o["darkTo"]     = s_darkTo;
  o["darkAlerts"] = s_darkAlerts;
  o["clockLayout"] = s_clockLay;   // 0.9.3
  o["meteoLegend"] = s_mtLegend;
  o["planeLegend"] = s_plLegend;
  o["showRoute"]   = s_route;
  for (const auto& layer : PLANE_MAP_TOGGLES) {
    o[layer.key] = (s_planeMap & layer.flag) != 0;
  }
  o["planeIconScale"] = s_iconScale;
  o["planeMilitary"] = s_planeMilitary;
  o["planeAirlineLogoScale"] = s_airlineLogoScale;
  o["planeAirlineLogoBackground"] = (s_planeMap & PLANE_MAP_AIRLINE_TRANSPARENT) ? "transparent" : "white";
  o["airportCodeFormat"] = (s_planeMap & PLANE_MAP_IATA) ? "iata" : "icao";
  o["autoRotate"] = s_autoRot;   // seconds
  o["dotsHide"]   = s_dotsHide;  // seconds, 0 = always shown
  o["topBearing"] = s_top;
  o["secStyle"] = s_secStyle;
  o["clockColor"] = s_clockCol;
  o["secColor"] = s_secCol;
  o["clockFont"] = s_clkFont;
  {
    JsonArray b = o["altBands"].to<JsonArray>();
    for (int i = 0; i < 3; i++) b.add(s_altBand[i]);
    JsonArray c = o["altColors"].to<JsonArray>();
    for (int i = 0; i < 4; i++) c.add(s_altCol[i]);
  }
  o["stormOnly"] = s_stOnly;
  o["stormDbz"]  = s_stDbz;
  o["stormKm"]   = s_stKm;
  o["planeSource"]   = s_planeSource;
  o["tar1090Url"]    = s_tar1090Url;
  o["chatGPTQuotaUrl"] = s_chatGPTQuotaUrl;
  o["planeTrailMin"] = s_planeTrailMin;
  o["planePollSec"]  = s_planePollSec;
  o["planeAlert"]    = s_paOn;
  o["planeAlertKm"]  = s_paKm;
  o["planeAlertSec"] = s_paSec;
  o["planeAlertMode"] = s_paMode;
  o["windowOn"]    = s_winOn;
  o["windowWidth"] = s_winW;
  o["windowKm"]    = s_winKm;
  o["altMin"] = s_altMin;
  o["altMax"] = s_altMax;
  o["onlyCallsign"] = s_onlyCs;
  o["squawkAlert"] = s_sqAlert;
  o["buzzerQuotaReset"] = s_buzzerQuotaReset;
  o["buzzerQuotaEmpty"] = s_buzzerQuotaEmpty;
  o["buzzerSquawk"] = s_buzzerSquawk;
  o["watch"] = s_watch;
  o["hasPassword"] = Settings_HasAdminPassword();
  JsonObject scr = o["screens"].to<JsonObject>();
  scr["clock"]    = Settings_ScreenEnabled(SCREEN_CLOCK_I);
  scr["planes"]   = Settings_ScreenEnabled(SCREEN_PLANES_I);
  scr["meteo"]    = Settings_ScreenEnabled(SCREEN_METEO_I);
  scr["forecast"] = Settings_ScreenEnabled(SCREEN_FORECAST_I);
  scr["iss"]      = Settings_ScreenEnabled(SCREEN_ISS_I);
  scr["chatgpt"]  = Settings_ScreenEnabled(SCREEN_CHATGPT_I);
}

bool Settings_FromJson(JsonObjectConst in) {
  bool changed = false;
  auto setIf = [&](const char* key, auto fn) {
    JsonVariantConst v = in[key];
    if (!v.isNull()) { fn(v); changed = true; }
  };

  // Location only counts when both halves are there and sane - a half-applied
  // position would put the radar in the Gulf of Guinea.
  if (!in["lat"].isNull() && !in["lon"].isNull()) {
    double la = in["lat"].as<double>(), lo = in["lon"].as<double>();
    if (la >= -90 && la <= 90 && lo >= -180 && lo <= 180 && (la != 0 || lo != 0)) {
      Settings_SetLocation(la, lo);
      changed = true;
    }
  }
  setIf("metric",       [](JsonVariantConst v){ Settings_SetMetricUnits(v.as<bool>()); });
  setIf("briDay",       [](JsonVariantConst v){ Settings_SetBrightDay(v.as<uint8_t>()); });
  setIf("briNight",     [](JsonVariantConst v){ Settings_SetBrightNight(v.as<uint8_t>()); });
  setIf("nightAuto",    [](JsonVariantConst v){ Settings_SetNightAuto(v.as<bool>()); });
  setIf("nightOffset",  [](JsonVariantConst v){ Settings_SetNightOffsetMin(v.as<int8_t>()); });
  setIf("nightSrc",     [](JsonVariantConst v){ Settings_SetNightSource(v.as<uint8_t>()); });
  setIf("nightFrom",    [](JsonVariantConst v){ Settings_SetNightWindow(v.as<uint16_t>(), s_nightTo); });
  setIf("nightTo",      [](JsonVariantConst v){ Settings_SetNightWindow(s_nightFrom, v.as<uint16_t>()); });
  setIf("darkOn",       [](JsonVariantConst v){ Settings_SetDarkOn(v.as<bool>()); });
  setIf("darkFrom",     [](JsonVariantConst v){ Settings_SetDarkWindow(v.as<uint16_t>(), s_darkTo); });
  setIf("darkTo",       [](JsonVariantConst v){ Settings_SetDarkWindow(s_darkFrom, v.as<uint16_t>()); });
  setIf("darkAlerts",   [](JsonVariantConst v){ Settings_SetDarkAlerts(v.as<bool>()); });
  setIf("clockLayout",  [](JsonVariantConst v){ Settings_SetClockLayout(v.as<uint8_t>()); });
  setIf("meteoLegend",  [](JsonVariantConst v){ Settings_SetMeteoLegend(v.as<bool>()); });
  setIf("planeLegend",   [](JsonVariantConst v){ Settings_SetPlaneLegend(v.as<bool>()); });
  setIf("showRoute",    [](JsonVariantConst v){ Settings_SetShowRoute(v.as<bool>()); });
  setIf("planeIconScale",[](JsonVariantConst v){ Settings_SetPlaneIconScalePct(v.as<uint16_t>()); });
  const JsonVariantConst military = in["planeMilitary"];
  if (military.is<bool>() && military.as<bool>() != s_planeMilitary) {
    s_planeMilitary = military.as<bool>();
    putBool("plMil", s_planeMilitary);
    changed = true;
  }
  const JsonVariantConst logoScale = in["planeAirlineLogoScale"];
  if (logoScale.is<uint16_t>()) {
    const uint16_t pct = clampAirlineLogoScale(logoScale.as<uint16_t>());
    if (pct != s_airlineLogoScale) {
      s_airlineLogoScale = pct;
      putU16("airLogoSc", pct);
      changed = true;
    }
  }
  uint8_t planeMap = s_planeMap;
  for (const auto& layer : PLANE_MAP_TOGGLES) {
    JsonVariantConst enabled = in[layer.key];
    if (enabled.is<bool>()) {
      planeMap = enabled.as<bool>() ? planeMap | layer.flag : planeMap & ~layer.flag;
    }
  }
  const char* airportCodeFormat = in["airportCodeFormat"] | "";
  if (!strcmp(airportCodeFormat, "iata")) planeMap |= PLANE_MAP_IATA;
  else if (!strcmp(airportCodeFormat, "icao")) planeMap &= ~PLANE_MAP_IATA;
  const char* logoBackground = in["planeAirlineLogoBackground"] | "";
  if (!strcmp(logoBackground, "transparent")) planeMap |= PLANE_MAP_AIRLINE_TRANSPARENT;
  else if (!strcmp(logoBackground, "white")) planeMap &= ~PLANE_MAP_AIRLINE_TRANSPARENT;
  if (planeMap != s_planeMap) {
    s_planeMap = planeMap;
    putU8("planeMap", s_planeMap | PLANE_MAP_AIRLINE_SETTINGS_SAVED);
    changed = true;
  }
  setIf("autoRotate",   [](JsonVariantConst v){ Settings_SetAutoRotateSec(v.as<uint16_t>()); });
  setIf("dotsHide",     [](JsonVariantConst v){ Settings_SetDotsHideSec(v.as<uint8_t>()); });
  setIf("topBearing",   [](JsonVariantConst v){ Settings_SetTopBearing(v.as<uint16_t>()); });
  setIf("secStyle",     [](JsonVariantConst v){ Settings_SetSecondsStyle(v.as<uint8_t>()); });
  setIf("clockColor",   [](JsonVariantConst v){ Settings_SetClockColor(v.as<uint16_t>()); });
  setIf("secColor",     [](JsonVariantConst v){ Settings_SetSecondsColor(v.as<uint16_t>()); });
  setIf("clockFont",    [](JsonVariantConst v){ Settings_SetClockFont(v.as<uint8_t>()); });
  setIf("stormOnly",    [](JsonVariantConst v){ Settings_SetStormOnly(v.as<bool>()); });
  setIf("stormDbz",     [](JsonVariantConst v){ Settings_SetStormDbz(v.as<uint8_t>()); });
  setIf("stormKm",      [](JsonVariantConst v){ Settings_SetStormKm(v.as<uint16_t>()); });
  if (in["planeSource"].is<uint8_t>()) {
    const uint8_t source = in["planeSource"].as<uint8_t>();
    if (source <= PLANE_SRC_TAR1090 && source != s_planeSource) {
      s_planeSource = static_cast<PlaneSource>(source);
      putU8("planeSrc", source);
    }
  }
  const char* tar1090Url = in["tar1090Url"].as<const char*>();
  if (Settings_ValidTar1090Url(tar1090Url) && strcmp(s_tar1090Url, tar1090Url) != 0) {
    strcpy(s_tar1090Url, tar1090Url);
    putStr("tar1090Url", s_tar1090Url);
  }
  const char* quotaUrl = in["chatGPTQuotaUrl"].as<const char*>();
  if (Settings_ValidChatGPTQuotaUrl(quotaUrl) && strcmp(s_chatGPTQuotaUrl, quotaUrl) != 0) {
    strcpy(s_chatGPTQuotaUrl, quotaUrl);
    putStr("quotaUrl", s_chatGPTQuotaUrl);
    changed = true;
  }
  if (in["planeTrailMin"].is<uint8_t>()) {
    const uint8_t minutes = in["planeTrailMin"].as<uint8_t>();
    if (minutes <= PLANE_TRAIL_MAX_MIN && minutes != s_planeTrailMin) {
      s_planeTrailMin = minutes;
      putU8("planeTrailMin", minutes);
      changed = true;
    }
  }
  if (in["planePollSec"].is<uint8_t>()) {
    const uint8_t seconds = in["planePollSec"].as<uint8_t>();
    if (seconds <= PLANE_POLL_MAX_SEC && seconds != s_planePollSec) {
      s_planePollSec = seconds;
      putU8("planePollSec", seconds);
      changed = true;
    }
  }
  setIf("planeAlert",   [](JsonVariantConst v){ Settings_SetPlaneAlert(v.as<bool>()); });
  setIf("planeAlertKm", [](JsonVariantConst v){ Settings_SetPlaneAlertKm(v.as<uint16_t>()); });
  setIf("planeAlertSec",[](JsonVariantConst v){ Settings_SetPlaneAlertSec(v.as<uint16_t>()); });
  // An export from 0.9.8 has the checkbox; the newer key, when there, wins.
  setIf("planeAlertDetail",[](JsonVariantConst v){ Settings_SetPlaneAlertMode(v.as<bool>() ? PA_MODE_DETAIL : PA_MODE_RADAR); });
  setIf("planeAlertMode",[](JsonVariantConst v){ Settings_SetPlaneAlertMode(v.as<uint8_t>()); });
  setIf("windowOn",     [](JsonVariantConst v){ Settings_SetWindowOn(v.as<bool>()); });
  // "windowAz" from a backup made before 0.8.6 is ignored: see Settings_WindowAz().
  setIf("windowWidth",  [](JsonVariantConst v){ Settings_SetWindowWidth(v.as<uint16_t>()); });
  setIf("windowKm",     [](JsonVariantConst v){ Settings_SetWindowKm(v.as<uint16_t>()); });

  // Altitude bands go in as a set of three, for the same reason the filter
  // range goes in as a pair: applied one at a time they would pass through an
  // out-of-order state and be refused.
  {
    JsonArrayConst b = in["altBands"];
    if (!b.isNull() && b.size() == 3) {
      Settings_SetAltBandsM(b[0].as<uint16_t>(), b[1].as<uint16_t>(), b[2].as<uint16_t>());
      changed = true;
    }
    JsonArrayConst c = in["altColors"];
    if (!c.isNull()) {
      for (size_t i = 0; i < 4 && i < c.size(); i++) Settings_SetAltColor((uint8_t)i, c[i].as<uint16_t>());
      changed = true;
    }
  }
  setIf("onlyCallsign", [](JsonVariantConst v){ Settings_SetOnlyWithCallsign(v.as<bool>()); });
  setIf("squawkAlert",  [](JsonVariantConst v){ Settings_SetSquawkAlert(v.as<bool>()); });
  setIf("buzzerQuotaReset", [](JsonVariantConst v){ Settings_SetBuzzerQuotaReset(v.as<bool>()); });
  setIf("buzzerQuotaEmpty", [](JsonVariantConst v){ Settings_SetBuzzerQuotaEmpty(v.as<bool>()); });
  setIf("buzzerSquawk", [](JsonVariantConst v){ Settings_SetBuzzerSquawk(v.as<bool>()); });
  setIf("watch",        [](JsonVariantConst v){ Settings_SetWatchCallsign(v.as<const char*>()); });

  if (!in["altMin"].isNull() || !in["altMax"].isNull()) {
    uint16_t lo = in["altMin"].isNull() ? s_altMin : in["altMin"].as<uint16_t>();
    uint16_t hi = in["altMax"].isNull() ? s_altMax : in["altMax"].as<uint16_t>();
    Settings_SetAltRangeFt(lo, hi);
    changed = true;
  }

  JsonObjectConst scr = in["screens"];
  if (!scr.isNull()) {
    struct { const char* key; uint8_t idx; } M[] = {
      { "clock",    SCREEN_CLOCK_I },
      { "planes",   SCREEN_PLANES_I },
      { "meteo",    SCREEN_METEO_I },
      { "forecast", SCREEN_FORECAST_I },
      { "iss",      SCREEN_ISS_I },
      { "chatgpt",  SCREEN_CHATGPT_I },
    };
    // Enable replacements first so a swap works when only one screen is on.
    for (bool enabled : {true, false}) {
      for (const auto& m : M) {
        JsonVariantConst v = scr[m.key];
        if (!v.isNull() && v.as<bool>() == enabled) {
          Settings_SetScreenEnabled(m.idx, enabled);
          changed = true;
        }
      }
    }
  }
  return changed;
}

// --- Debounced flush --------------------------------------------------------
void Settings_Tick() {
  if (!s_uiDirty) return;
  if (millis() - s_uiDirtyAt < 2000) return;
  if (prefs.begin(NS, false)) {
    prefs.putUChar("rngP", s_rngP);
    prefs.putUChar("rngM", s_rngM);
    if (s_scr < SCREEN_N) {
      uint8_t storedScreen = s_scr;
      if (s_scr == SCREEN_SETTINGS_I) storedScreen = SETTINGS_STORAGE_INDEX;
      if (s_scr == SCREEN_ISS_I) storedScreen = ISS_STORAGE_INDEX;
      if (s_scr == SCREEN_CHATGPT_I) storedScreen = CHATGPT_STORAGE_INDEX;
      prefs.putUChar("scr", storedScreen);
    }
    prefs.putUShort("topb", s_top);
    prefs.putUChar("bl",   s_briDay);
    prefs.putUChar("blN",  s_briNight);
    prefs.end();
  }
  s_uiDirty = false;
}

void Settings_ClearAll() {
  if (prefs.begin(NS, false)) { prefs.clear(); prefs.end(); }
  s_lat = DEFAULT_LAT; s_lon = DEFAULT_LON; s_hasLoc = false;
  s_briDay = 80; s_briNight = 25; s_nightAuto = true; s_nightOff = 0; s_isNight = false;
  s_nightSrc = NIGHT_SRC_SUN; s_nightFrom = 22 * 60; s_nightTo = 6 * 60;
  s_darkOn = false; s_darkFrom = 23 * 60; s_darkTo = 6 * 60; s_darkAlerts = true;
  s_clockLay = CLOCK_LAYOUT_BASIC;
  s_metric = false;
  s_scrMask = DEFAULT_SCREEN_MASK;
  s_autoRot = 0; s_dotsHide = 0; s_mtLegend = true; s_plLegend = true; s_route = true;
  s_planeMap = PLANE_MAP_DEFAULT;
  s_planeMilitary = false;
  s_iconScale = PLANE_ICON_SCALE_DEFAULT;
  s_airlineLogoScale = AIRLINE_LOGO_SCALE_DEFAULT;
  s_routeSrc = ROUTE_SRC_LOL;
  s_secStyle = SEC_STYLE_DOTS; s_clockCol = 0xFFFF; s_secCol = 0x05FF;
  s_clkFont = CLOCK_FONT_DEFAULT;
  s_altBand[0] = ALT_BAND1_M_DEFAULT; s_altBand[1] = ALT_BAND2_M_DEFAULT; s_altBand[2] = ALT_BAND3_M_DEFAULT;
  s_altCol[0] = ALT_COL0_DEFAULT; s_altCol[1] = ALT_COL1_DEFAULT;
  s_altCol[2] = ALT_COL2_DEFAULT; s_altCol[3] = ALT_COL3_DEFAULT;
  s_stOnly = false; s_stDbz = STORM_DBZ_DEFAULT; s_stKm = STORM_KM_DEFAULT;
  s_planeSource = PLANE_SRC_ADSBFI; s_tar1090Url[0] = '\0';
  s_chatGPTQuotaUrl[0] = '\0';
  s_buzzerQuotaReset = s_buzzerQuotaEmpty = s_buzzerSquawk = false;
  s_planeTrailMin = 0;
  s_planePollSec = 0;
  s_paOn = false; s_paKm = PLANE_ALERT_KM_DEFAULT; s_paSec = PLANE_ALERT_SEC_DEFAULT; s_paMode = PA_MODE_DETAIL;
  s_winOn = false; s_winW = WINDOW_WIDTH_DEFAULT; s_winKm = WINDOW_KM_DEFAULT;
  s_altMin = 0; s_altMax = 60000; s_onlyCs = false; s_sqAlert = true; s_watch[0] = '\0';
  s_rngP = 1; s_rngM = 1; s_scr = SCREEN_PLANES_I; s_top = 0;
  s_pw[0] = '\0';
  memset(s_ssid, 0, sizeof(s_ssid));
  memset(s_wpass, 0, sizeof(s_wpass));
  s_uiDirty = false;
}
