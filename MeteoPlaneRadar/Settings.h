// =============================================================================
//  MeteoPlaneRadar
//  Persisted settings - interface.
//
//  0.6.0 note: this grew from six values to about thirty, and the web UI needs
//  all of them in one go. Rather than scatter thirty Preferences keys across
//  the code, everything lives here and can be serialised to JSON in one call -
//  the web page, the export file and the captive portal all read the same
//  source. The NVS keys stay individual (cheap partial writes, and an existing
//  device keeps its settings after the update).
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
// =============================================================================
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "Config.h"   // DEFAULT_LAT / DEFAULT_LON, SCREEN_*

void   Settings_Begin();

// --- WiFi credentials -------------------------------------------------------
// The firmware owns these credentials so the captive portal can keep the
// access point up until a network is entered in the web interface.
//
// 0.8.0: up to WIFI_SLOTS networks. Slot 0 is the one the old single-network
// keys ("ssid"/"wpass") always held, so an updated device keeps its network.
// The slots can be filled by hand in the web UI even when the network is not in
// range - the point is to set up the office before taking the device there.
const char* Settings_WifiSsid(uint8_t slot = 0);
const char* Settings_WifiPass(uint8_t slot = 0);
bool        Settings_HasWifi();                 // at least one slot filled
// From the captive portal: remember this network. Updates the password if the
// SSID is already known, otherwise puts it first and pushes the rest down.
void        Settings_SetWifi(const char* ssid, const char* pass);
// From the web UI: write one slot exactly. An empty ssid clears the slot; a
// nullptr pass keeps the stored password (the page never sees it).
void        Settings_SetWifiSlot(uint8_t slot, const char* ssid, const char* pass);
void        Settings_ClearWifi();

// --- Location ---------------------------------------------------------------
double Settings_Lat();
double Settings_Lon();
bool   Settings_HasLocation();
void   Settings_SetLocation(double lat, double lon);

// --- Brightness -------------------------------------------------------------
// Two levels now. Settings_Backlight() returns whichever one currently applies,
// so every existing caller keeps working without knowing about night mode.
uint8_t Settings_Backlight();          // the level in force right now
void    Settings_SetBacklight(uint8_t pct);   // sets the ACTIVE level
uint8_t Settings_BrightDay();
void    Settings_SetBrightDay(uint8_t pct);
void    Settings_SetBrightNight(uint8_t pct);
bool    Settings_NightAuto();
void    Settings_SetNightAuto(bool on);
int8_t  Settings_NightOffsetMin();     // +/- minutes around sunrise/sunset
void    Settings_SetNightOffsetMin(int8_t m);

// Which level is in force. Set by NightMode; read by everything that draws.
bool    Settings_IsNight();
void    Settings_SetNight(bool night);

// 0.9.2: with the automatic switch on, night follows either the sun (with the
// offset above) or a clock window. Windows are minutes of the day; one that
// crosses midnight (22:00 - 6:00) is fine, from == to means "never".
uint8_t  Settings_NightSource();               // NIGHT_SRC_*
void     Settings_SetNightSource(uint8_t s);
uint16_t Settings_NightFromMin();
uint16_t Settings_NightToMin();
void     Settings_SetNightWindow(uint16_t from, uint16_t to);
// 0.9.2: the display switched off (backlight at 0) for a window of its own. A
// touch lights it for a while; an alert too, if darkAlerts.
bool     Settings_DarkOn();
void     Settings_SetDarkOn(bool on);
uint16_t Settings_DarkFromMin();
uint16_t Settings_DarkToMin();
void     Settings_SetDarkWindow(uint16_t from, uint16_t to);
bool     Settings_DarkAlerts();
void     Settings_SetDarkAlerts(bool on);
// 0.9.3: clock screen layout, CLOCK_LAYOUT_* (A basic, C sun, D next hours).
uint8_t  Settings_ClockLayout();
void     Settings_SetClockLayout(uint8_t l);

constexpr uint8_t CLOCK_ZONE_SLOTS = 3;
struct WorldClockZone;
const WorldClockZone* Settings_ClockZone(uint8_t slot);

// --- Units ------------------------------------------------------------------
bool    Settings_MetricUnits();
void    Settings_SetMetricUnits(bool metric);

// --- Screens ----------------------------------------------------------------
// idx is a SCREEN_*_I constant. Settings is always enabled.
bool    Settings_ScreenEnabled(uint8_t idx);
void    Settings_SetScreenEnabled(uint8_t idx, bool on);
// Automatic screen cycling, in SECONDS. 0 = off.
//
// This was minutes up to 0.6.0 and is stored under a NEW key, because
// reinterpreting the old one would silently turn "every 3 minutes" into "every
// 3 seconds" on update. Settings_Begin() converts the old value once.
uint16_t Settings_AutoRotateSec();
void     Settings_SetAutoRotateSec(uint16_t s);

// 0.9.1: the screen dots at the top disappear this many seconds after a switch
// (or a touch) and come back with the next one. 0 = always shown, the old
// behaviour and the default, so an update changes nothing by itself.
uint8_t  Settings_DotsHideSec();
void     Settings_SetDotsHideSec(uint8_t s);

// --- Radar display ----------------------------------------------------------
// 0 = auto, 1 = minimal, 2 = clean, 3 = normal, 4 = detailed.
uint8_t Settings_RadarDensity();

// --- Storm watch (0.8.0) ----------------------------------------------------
// With StormOnly on, the weather radar is left out of the automatic cycling
// unless an echo of at least StormDbz lies within StormKm of the device.
bool     Settings_StormOnly();
void     Settings_SetStormOnly(bool on);
uint8_t  Settings_StormDbz();
void     Settings_SetStormDbz(uint8_t dbz);
uint16_t Settings_StormKm();
void     Settings_SetStormKm(uint16_t km);

// --- Aircraft nearby (0.8.0) ------------------------------------------------
PlaneSource Settings_DefaultPlaneSource();
const char* Settings_Tar1090Url();
bool Settings_ValidTar1090Url(const char* url);  // empty clears the endpoint
const char* Settings_ChatGPTQuotaUrl();
bool Settings_ValidChatGPTQuotaUrl(const char* url);  // empty clears the endpoint
bool Settings_UsageChatGPT();
void Settings_SetUsageChatGPT(bool on);
bool Settings_UsageOpenCode();
void Settings_SetUsageOpenCode(bool on);
const char* Settings_ClaudeQuotaUrl();
bool Settings_UsageClaude();
void Settings_SetUsageClaude(bool on);
// Display/swipe order: positions 0..USAGE_PROVIDER_COUNT-1 hold provider IDs.
uint8_t Settings_UsageOrder(uint8_t index);
bool Settings_SetUsageOrder(const uint8_t* order, uint8_t count);
// OpenCode Go key, write-only like the admin password. It never appears in
// the config JSON or backups; the page only learns whether one is configured.
bool Settings_HasOpenCodeUsageKey();
bool Settings_ValidOpenCodeUsageKey(const char* key);
bool Settings_SetOpenCodeUsageKey(const char* key);
void Settings_ClearOpenCodeUsageKey();
const char* Settings_OpenCodeUsageKey();
// Bambu Lab printer: LAN address and the access code from the printer's screen.
// The code is write-only, like the OpenCode Go key.
const char* Settings_PrinterHost();
bool Settings_HasPrinterCode();
bool Settings_ValidPrinterCode(const char* code);
bool Settings_SetPrinterCode(const char* code);
void Settings_ClearPrinterCode();
const char* Settings_PrinterCode();
uint8_t Settings_PlaneTrailMin();              // 0 disables trails
uint8_t Settings_PlanePollSec();               // 0 uses the radar range

// With PlaneAlert on, the aircraft screen is left out of the cycling and jumps
// in for PlaneAlertSec seconds whenever an aircraft comes within PlaneAlertKm -
// or flies through the window view, which takes priority even when further.
bool     Settings_PlaneAlert();
void     Settings_SetPlaneAlert(bool on);
uint16_t Settings_PlaneAlertKm();
void     Settings_SetPlaneAlertKm(uint16_t km);
uint16_t Settings_PlaneAlertSec();
void     Settings_SetPlaneAlertSec(uint16_t s);
// 0.9.9: what the alert shows. The detail at once (default, as before 0.9.8),
// the radar first with the aircraft marked and then its detail, or the radar
// only. 0.9.8 had the first and the last as a checkbox ("paDet").
#define PA_MODE_DETAIL       0
#define PA_MODE_RADAR_DETAIL 1
#define PA_MODE_RADAR        2
uint8_t  Settings_PlaneAlertMode();
void     Settings_SetPlaneAlertMode(uint8_t m);
bool     Settings_WindowOn();
void     Settings_SetWindowOn(bool on);
uint16_t Settings_WindowAz();              // = Settings_TopBearing() since 0.8.6
uint16_t Settings_WindowWidth();           // full width of the view, degrees
void     Settings_SetWindowWidth(uint16_t deg);
uint16_t Settings_WindowKm();
void     Settings_SetWindowKm(uint16_t km);

// The dBZ / mm/h scale down the left of the weather screen. On by default: it
// is what makes the colours mean anything. Off for those who know the scale by
// heart and would rather see the map underneath it.
bool    Settings_MeteoLegend();
void    Settings_SetMeteoLegend(bool on);
bool    Settings_MeteoLakes();
bool    Settings_MeteoAirports();
bool    Settings_MeteoCityNames();
// The colour/altitude legend on the aircraft radar screen. On by default -
// without it the icon colours mean nothing. Off frees the band for the map.
bool    Settings_PlaneLegend();
void    Settings_SetPlaneLegend(bool on);
// The ISS docking diagram uses the shaded 3D-style view by default. Off falls
// back to the original simple line schematic.
bool    Settings_Iss3D();
void    Settings_SetIss3D(bool on);
// When the Starship screen is shown: STARSHIP_SHOW_* in Config.h.
uint8_t Settings_StarshipShow();
void    Settings_SetStarshipShow(uint8_t mode);
// Hide the printer screen unless a job is preparing, printing or paused.
bool    Settings_PrinterActiveOnly();
void    Settings_SetPrinterActiveOnly(bool on);
// 0.9.1: the "from / to" lines in the aircraft detail. The route comes from a
// public database keyed by callsign, and a callsign reused on another leg gives
// a route that is not true - so it can be switched off. Off also means the
// lookup is not made at all.
bool    Settings_ShowRoute();
void    Settings_SetShowRoute(bool on);

// Aircraft radar map layers, airport label format, and detail annotations.
enum PlaneMapFlag : uint8_t {
  PLANE_MAP_LAKES = 1u << 0,
  PLANE_MAP_AIRPORTS = 1u << 1,
  PLANE_MAP_CITY_NAMES = 1u << 2,
  PLANE_MAP_IATA = 1u << 3,
  PLANE_MAP_AIRLINE_LOGOS = 1u << 4,
  PLANE_DETAIL_AIRLINE_NAME = 1u << 5,
  PLANE_MAP_AIRLINE_TRANSPARENT = 1u << 6,
};
uint8_t Settings_PlaneMapFlags();
bool Settings_OnlineMap();
bool Settings_PlaneRangeOutline();
enum MapStyle : uint8_t {
  MAP_STYLE_DARK_MATTER = 0,
  MAP_STYLE_POSITRON = 1,
  MAP_STYLE_VOYAGER = 2,
  MAP_STYLE_AUTOMATIC = 3,  // Positron by day, Dark Matter at night.
};
uint8_t Settings_MapStyle();
// The web console can write or clear the basemap key, and only reads its presence.
constexpr size_t CARTO_API_KEY_MAX = 255;
const char* Settings_CartoApiKey();           // empty when unset
bool Settings_HasCartoApiKey();
bool Settings_ValidCartoApiKey(const char* key);
bool Settings_SetCartoApiKey(const char* key);
bool Settings_ClearCartoApiKey();
uint16_t Settings_AirlineLogoScalePct();
bool Settings_PlaneMilitary();

// Text fields shown alongside aircraft on the radar.
enum PlaneLabelFlag : uint8_t {
  PLANE_LABEL_CALLSIGN = 1u << 0,
  PLANE_LABEL_FLIGHT = 1u << 1,
  PLANE_LABEL_ROUTE = 1u << 2,
  PLANE_LABEL_REGISTRATION = 1u << 3,
  PLANE_LABEL_TYPE = 1u << 4,
  PLANE_LABEL_ALTITUDE = 1u << 5,
  PLANE_LABEL_SPEED = 1u << 6,
};
uint8_t Settings_GetPlaneLabels();

// Size of the aircraft icons on the radar, as a percentage of the base
// silhouette size (PLANE_ICON_SCALE_MIN .. PLANE_ICON_SCALE_MAX, 100 = as
// before the slider existed). Adjusted in the web UI, Aircraft > Aircraft icons.
uint16_t Settings_PlaneIconScalePct();
void     Settings_SetPlaneIconScalePct(uint16_t pct);

// Flight route source asked first (0.9.8): the one that last worked. Device
// state, not a setting - not in the web page or the export.
#define ROUTE_SRC_LOL 0
#define ROUTE_SRC_DB  1
uint8_t Settings_RouteSrc();
void    Settings_SetRouteSrc(uint8_t src);

// --- Clock appearance -------------------------------------------------------
uint8_t  Settings_SecondsStyle();          // SEC_STYLE_*
void     Settings_SetSecondsStyle(uint8_t s);
uint16_t Settings_ClockColor();            // RGB565
void     Settings_SetClockColor(uint16_t c);
uint16_t Settings_SecondsColor();
void     Settings_SetSecondsColor(uint16_t c);
uint8_t  Settings_ClockFont();             // CLOCK_FONT_*
void     Settings_SetClockFont(uint8_t f);

// --- Altitude colours (0.8.0) -----------------------------------------------
// Three boundaries in METRES, ascending, and four RGB565 colours: band 0 is
// below the first boundary, band 3 above the last.
uint16_t Settings_AltBandM(uint8_t i);     // i = 0..2
void     Settings_SetAltBandsM(uint16_t b0, uint16_t b1, uint16_t b2);
uint16_t Settings_AltColor(uint8_t band);  // band = 0..3
void     Settings_SetAltColor(uint8_t band, uint16_t c);

// --- Aircraft filters and alerts --------------------------------------------
uint16_t Settings_AltMinFt();
uint16_t Settings_AltMaxFt();
void     Settings_SetAltRangeFt(uint16_t lo, uint16_t hi);
bool     Settings_OnlyWithCallsign();
void     Settings_SetOnlyWithCallsign(bool on);
bool     Settings_SquawkAlert();
void     Settings_SetSquawkAlert(bool on);
 bool     Settings_BuzzerQuotaReset();
 void     Settings_SetBuzzerQuotaReset(bool on);
 bool     Settings_BuzzerQuotaEmpty();
 void     Settings_SetBuzzerQuotaEmpty(bool on);
 bool     Settings_BuzzerSquawk();
 void     Settings_SetBuzzerSquawk(bool on);
const char* Settings_WatchCallsign();      // "" = nothing watched
void     Settings_SetWatchCallsign(const char* s);

// --- UI state (debounced writes) --------------------------------------------
uint8_t Settings_PlaneRange();
void    Settings_SetPlaneRange(uint8_t idx);
uint8_t Settings_MeteoRange();
void    Settings_SetMeteoRange(uint8_t idx);
uint8_t Settings_Screen();
void    Settings_SetScreen(uint8_t idx);
uint16_t Settings_TopBearing();
void     Settings_SetTopBearing(uint16_t deg);

// --- Admin password (protects OTA, factory reset and config import) ---------
//
// Stored in the clear, which deserves an explanation: the firmware update page
// authenticates with HTTP Basic, and the library has to be handed the actual
// password to check it against - a digest cannot be used there. Hashing the
// copy in NVS while the same secret sits next to it in plain text would be
// security theatre, so it is stored once, honestly, and never leaves the
// device: it is not in the config JSON, not in the export, and the web page
// only ever learns whether one is set.
//
// This is a protection against the household, not against an attacker on the
// network. Anyone who can read the flash can read the password.
bool Settings_HasAdminPassword();
void Settings_SetAdminPassword(const char* plain);   // "" = protection off
bool Settings_CheckAdminPassword(const char* plain);
const char* Settings_AdminPassword();                // for HTTP Basic auth

// --- Serialisation ----------------------------------------------------------
// Settings for the web UI and backup, excluding passwords and WiFi credentials.
void Settings_ToJson(JsonObject out);
// Applies a partial object accepted by Settings_Validate; returns true when at
// least one value changed.
bool Settings_FromJson(JsonObjectConst in);

void Settings_Tick();       // call once per loop(); debounced NVS flush
void Settings_Flush();      // persist pending UI values before an immediate restart
void Settings_ClearAll();
