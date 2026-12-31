#pragma once

#include "Settings.h"

// Shared by storage and JSON; only Settings.h and SettingsSchema.h are public.
namespace SettingsData {
inline constexpr char Namespace[] = "planeradar";
struct Field {
  const char* key;
  const char* label;
  const char* description = nullptr;
  bool restart = false;
};

enum class Type : uint8_t { Bool, U8, I8, U16 };
enum class Normalize : uint8_t { Clamp, Default, Wrap };
enum class Write : uint8_t { Immediate, Debounced, Grouped };

// id, JSON key, label, NVS key, type, default, min, max, normalization, write
#define SETTINGS_NUMBERS(X) \
  X(Metric, "metric", "Metric units", "metric", Bool, false, 0, 1, Clamp, Immediate) \
  X(BrightDay, "briDay", "Day brightness (%)", "bl", U8, 80, 0, 100, Clamp, Debounced) \
  X(BrightNight, "briNight", "Night brightness (%)", "blN", U8, 25, 0, 100, Clamp, Debounced) \
  X(NightAuto, "nightAuto", "Automatic night mode", "nAuto", Bool, true, 0, 1, Clamp, Immediate) \
  X(NightOffset, "nightOffset", "Sunrise/sunset offset (min)", "nOff", I8, 0, -NIGHT_OFFSET_MIN_LIMIT, NIGHT_OFFSET_MIN_LIMIT, Clamp, Immediate) \
  X(NightSource, "nightSrc", "Night mode source", "nSrc", U8, NIGHT_SRC_SUN, NIGHT_SRC_SUN, NIGHT_SRC_CLOCK, Default, Immediate) \
  X(NightFrom, "nightFrom", "Night starts (min after midnight)", "nFrom", U16, 22 * 60, 0, 1439, Wrap, Immediate) \
  X(NightTo, "nightTo", "Night ends (min after midnight)", "nTo", U16, 6 * 60, 0, 1439, Wrap, Immediate) \
  X(DarkOn, "darkOn", "Schedule display off", "dkOn", Bool, false, 0, 1, Clamp, Immediate) \
  X(DarkFrom, "darkFrom", "Display off (min after midnight)", "dkFrom", U16, 23 * 60, 0, 1439, Wrap, Immediate) \
  X(DarkTo, "darkTo", "Display on (min after midnight)", "dkTo", U16, 6 * 60, 0, 1439, Wrap, Immediate) \
  X(DarkAlerts, "darkAlerts", "Wake display for alerts", "dkAl", Bool, true, 0, 1, Clamp, Immediate) \
  X(ClockLayout, "clockLayout", "Clock layout", "clkLay", U8, CLOCK_LAYOUT_BASIC, CLOCK_LAYOUT_BASIC, CLOCK_LAYOUT_HOURS, Default, Immediate) \
  X(MeteoLegend, "meteoLegend", "Weather radar legend", "mtLeg", Bool, true, 0, 1, Clamp, Immediate) \
  X(MeteoLakes, "meteoLakes", "Weather radar lakes", "mtLake", Bool, true, 0, 1, Clamp, Immediate) \
  X(MeteoAirports, "meteoAirports", "Weather radar airports", "mtApt", Bool, true, 0, 1, Clamp, Immediate) \
  X(MeteoCityNames, "meteoCityNames", "Weather radar city names", "mtCity", Bool, true, 0, 1, Clamp, Immediate) \
  X(PlaneLegend, "planeLegend", "Aircraft radar legend", "plLeg", Bool, true, 0, 1, Clamp, Immediate) \
  X(Iss3D, "iss3d", "3D ISS graphic", "iss3d", Bool, true, 0, 1, Clamp, Immediate) \
  X(StarshipShow, "starshipShow", "Show Starship screen", "ssShow", U8, STARSHIP_SHOW_ALWAYS, STARSHIP_SHOW_ALWAYS, STARSHIP_SHOW_LIVE, Default, Immediate) \
  X(PrinterActiveOnly, "printerActiveOnly", "Show printer only when active", "prnAct", Bool, false, 0, 1, Clamp, Immediate) \
  X(OnlineMap, "onlineMap", "Online map", "onlineMap", Bool, false, 0, 1, Clamp, Immediate) \
  X(MapStyle, "mapStyle", "Map style", "mapStyle", U8, MAP_STYLE_DARK_MATTER, MAP_STYLE_DARK_MATTER, MAP_STYLE_AUTOMATIC, Default, Immediate) \
  X(PlaneRangeOutline, "planeRangeOutline", "tar1090 range outline", "plOutl", Bool, false, 0, 1, Clamp, Immediate) \
  X(ShowRoute, "showRoute", "Show aircraft route", "route", Bool, true, 0, 1, Clamp, Immediate) \
  X(PlaneIconScale, "planeIconScale", "Aircraft icon size (%)", "icSc", U16, PLANE_ICON_SCALE_DEFAULT, PLANE_ICON_SCALE_MIN, PLANE_ICON_SCALE_MAX, Clamp, Immediate) \
  X(PlaneMilitary, "planeMilitary", "Show only military aircraft", "plMil", Bool, false, 0, 1, Clamp, Immediate) \
  X(AirlineLogoScale, "planeAirlineLogoScale", "Airline logo size (%)", "airLogoSc", U16, AIRLINE_LOGO_SCALE_DEFAULT, AIRLINE_LOGO_SCALE_MIN, AIRLINE_LOGO_SCALE_MAX, Clamp, Immediate) \
  X(RadarDensity, "radarDensity", "Radar label density", "radarDensity", U8, 0, 0, 4, Default, Immediate) \
  X(AutoRotate, "autoRotate", "Screen rotation interval (s)", "autoRS", U16, 0, 0, 3600, Clamp, Immediate) \
  X(DotsHide, "dotsHide", "Hide screen dots after (s)", "dotsH", U8, 0, 0, 60, Clamp, Immediate) \
  X(TopBearing, "topBearing", "Top of the radar (degrees)", "topb", U16, 0, 0, 359, Wrap, Debounced) \
  X(SecondsStyle, "secStyle", "Seconds style", "secSt", U8, SEC_STYLE_DOTS, SEC_STYLE_OFF, SEC_STYLE_COMET, Default, Immediate) \
  X(ClockColor, "clockColor", "Clock colour (RGB565)", "clkC", U16, 0xFFFF, 0, UINT16_MAX, Clamp, Immediate) \
  X(SecondsColor, "secColor", "Seconds colour (RGB565)", "secC", U16, 0x05FF, 0, UINT16_MAX, Clamp, Immediate) \
  X(ClockFont, "clockFont", "Clock typeface", "clkF", U8, CLOCK_FONT_DEFAULT, CLOCK_FONT_PIXEL, CLOCK_FONT_MAX, Default, Immediate) \
  X(StormOnly, "stormOnly", "Weather radar only in storms", "stOnly", Bool, false, 0, 1, Clamp, Immediate) \
  X(StormDbz, "stormDbz", "Storm threshold (dBZ)", "stDbz", U8, STORM_DBZ_DEFAULT, 4, 60, Clamp, Immediate) \
  X(StormKm, "stormKm", "Storm distance (km)", "stKm", U16, STORM_KM_DEFAULT, 5, 250, Clamp, Immediate) \
  X(PlaneSource, "planeSource", "Default aircraft feed", "planeSrc", U8, PLANE_SRC_ADSBFI, PLANE_SRC_ADSBFI, PLANE_SRC_TAR1090, Default, Immediate) \
  X(PlaneTrailMin, "planeTrailMin", "Aircraft trail length (min)", "planeTrailMin", U8, 0, 0, PLANE_TRAIL_MAX_MIN, Default, Immediate) \
  X(PlanePollSec, "planePollSec", "Aircraft polling interval (s)", "planePollSec", U8, 0, 0, PLANE_POLL_MAX_SEC, Default, Immediate) \
  X(PlaneAlert, "planeAlert", "Nearby aircraft alert", "paOn", Bool, false, 0, 1, Clamp, Immediate) \
  X(PlaneAlertKm, "planeAlertKm", "Aircraft alert distance (km)", "paKm", U16, PLANE_ALERT_KM_DEFAULT, 1, 50, Clamp, Immediate) \
  X(PlaneAlertSec, "planeAlertSec", "Aircraft alert duration (s)", "paSec", U16, PLANE_ALERT_SEC_DEFAULT, 5, 300, Clamp, Immediate) \
  X(PlaneAlertMode, "planeAlertMode", "Aircraft alert display", "paMode", U8, PA_MODE_DETAIL, PA_MODE_DETAIL, PA_MODE_RADAR, Default, Immediate) \
  X(WindowOn, "windowOn", "Window view alert", "winOn", Bool, false, 0, 1, Clamp, Immediate) \
  X(WindowWidth, "windowWidth", "Window view width (degrees)", "winW", U16, WINDOW_WIDTH_DEFAULT, 10, 300, Clamp, Immediate) \
  X(WindowKm, "windowKm", "Window view distance (km)", "winKm", U16, WINDOW_KM_DEFAULT, 1, 100, Clamp, Immediate) \
  X(AltMin, "altMin", "Lowest altitude (ft)", "altLo", U16, 0, 0, UINT16_MAX, Clamp, Grouped) \
  X(AltMax, "altMax", "Highest altitude (ft)", "altHi", U16, 60000, 1, UINT16_MAX, Default, Grouped) \
  X(OnlyCallsign, "onlyCallsign", "Only aircraft with callsigns", "onlyCs", Bool, false, 0, 1, Clamp, Immediate) \
  X(SquawkAlert, "squawkAlert", "Emergency squawk alert", "sqAl", Bool, true, 0, 1, Clamp, Immediate) \
  X(UsageChatGPT, "usageChatGPT", "ChatGPT AI Usage provider", "useChatGPT", Bool, true, 0, 1, Clamp, Immediate) \
  X(UsageOpenCode, "usageOpenCode", "OpenCode Go AI Usage provider", "useOpenCode", Bool, false, 0, 1, Clamp, Immediate) \
  X(UsageClaude, "usageClaude", "Claude AI Usage provider", "useClaude", Bool, false, 0, 1, Clamp, Immediate) \
  X(BuzzerQuotaReset, "buzzerQuotaReset", "Buzzer on quota reset", "buzzQReset", Bool, false, 0, 1, Clamp, Immediate) \
  X(BuzzerQuotaEmpty, "buzzerQuotaEmpty", "Buzzer on empty quota", "buzzQEmpty", Bool, false, 0, 1, Clamp, Immediate) \
  X(BuzzerSquawk, "buzzerSquawk", "Buzzer on emergency squawk", "buzzSquawk", Bool, false, 0, 1, Clamp, Immediate) \
  X(RouteSource, nullptr, nullptr, "rtSrc", U8, ROUTE_SRC_LOL, ROUTE_SRC_LOL, ROUTE_SRC_DB, Default, Immediate) \
  X(PlaneRange, nullptr, nullptr, "rngP", U8, 1, 0, UINT8_MAX, Clamp, Debounced) \
  X(MeteoRange, nullptr, nullptr, "rngM", U8, 1, 0, UINT8_MAX, Clamp, Debounced)

enum class Number : uint8_t {
#define SETTING_ID(id, ...) id,
  SETTINGS_NUMBERS(SETTING_ID)
#undef SETTING_ID
  Count
};

struct NumberDef {
  Field field;
  const char* storage;
  int32_t initial, min, max;
  Type type;
  Normalize normalize;
  Write write;
};

inline constexpr NumberDef Numbers[] = {
#define SETTING_DEF(id, key, label, nvs, type, init, min, max, norm, write) \
  {{key, label}, nvs, init, min, max, Type::type, Normalize::norm, Write::write},
  SETTINGS_NUMBERS(SETTING_DEF)
#undef SETTING_DEF
};
inline constexpr const NumberDef& Definition(Number id) { return Numbers[static_cast<uint8_t>(id)]; }
inline constexpr uint8_t NumberCount = static_cast<uint8_t>(Number::Count);

struct CoordinateDef {
  Field field;
  const char* storage;
  double initial, min, max;
};
inline constexpr CoordinateDef Latitude = {{"lat", "Latitude", nullptr, true}, "lat", DEFAULT_LAT, -90, 90};
inline constexpr CoordinateDef Longitude = {{"lon", "Longitude", nullptr, true}, "lon", DEFAULT_LON, -180, 180};
inline constexpr char HasLocation[] = "hasLoc";

enum class Text : uint8_t { Watch, Tar1090, QuotaUrl, ClaudeUrl, PrinterHost, Count };
enum class TextKind : uint8_t { Callsign, Url, Host };
struct TextDef {
  Field field;
  const char* storage;
  size_t max;
  TextKind kind;
};
inline constexpr TextDef Texts[] = {
  {{"watch", "Watched callsign or ICAO"}, "watch", 9, TextKind::Callsign},
  {{"tar1090Url", "tar1090 feed URL"}, "tar1090Url", TAR1090_URL_MAX, TextKind::Url},
  {{"chatGPTQuotaUrl", "AI Usage feed URL (ChatGPT bridge)"}, "quotaUrl", CHATGPT_QUOTA_URL_MAX, TextKind::Url},
  {{"claudeQuotaUrl", "AI Usage feed URL (Claude bridge)"}, "claudeUrl", CLAUDE_QUOTA_URL_MAX, TextKind::Url},
  {{"printerHost", "Bambu Lab printer address"}, "prnHost", PRINTER_HOST_MAX, TextKind::Host},
};
inline constexpr const TextDef& Definition(Text id) { return Texts[static_cast<uint8_t>(id)]; }
inline constexpr uint8_t TextCount = static_cast<uint8_t>(Text::Count);

struct ClockZoneDef {
  Field field;
  const char* storage;
};
inline constexpr ClockZoneDef ClockZones[CLOCK_ZONE_SLOTS] = {
  {{"clockZone1", "Time zone 1"}, "clkTz1"},
  {{"clockZone2", "Time zone 2"}, "clkTz2"},
  {{"clockZone3", "Time zone 3"}, "clkTz3"},
};

struct ArrayDef {
  Field field;
  uint16_t min, max;
};
struct ArrayItem {
  const char* storage;
  uint16_t initial;
};
inline constexpr ArrayDef AltBands = {{"altBands", "Altitude band boundaries (m)", "Three strictly increasing heights."}, 1, 20000};
inline constexpr ArrayItem BandItems[] = {{"ab0", ALT_BAND1_M_DEFAULT}, {"ab1", ALT_BAND2_M_DEFAULT}, {"ab2", ALT_BAND3_M_DEFAULT}};
inline constexpr ArrayDef AltColors = {{"altColors", "Altitude band colours (RGB565)"}, 0, UINT16_MAX};
inline constexpr ArrayItem ColorItems[] = {{"acol0", ALT_COL0_DEFAULT}, {"acol1", ALT_COL1_DEFAULT},
                                          {"acol2", ALT_COL2_DEFAULT}, {"acol3", ALT_COL3_DEFAULT}};
inline constexpr size_t BandCount = sizeof(BandItems) / sizeof(*BandItems);
inline constexpr size_t ColorCount = sizeof(ColorItems) / sizeof(*ColorItems);

struct MapOption {
  Field field;
  PlaneMapFlag flag;
  const char* off = nullptr;
  const char* on = nullptr;
};
inline constexpr MapOption MapOptions[] = {
  {{"planeLakes", "Show lakes"}, PLANE_MAP_LAKES},
  {{"planeAirports", "Show airports"}, PLANE_MAP_AIRPORTS},
  {{"planeCityNames", "Show city names"}, PLANE_MAP_CITY_NAMES},
  {{"planeAirlineLogos", "Show airline logos"}, PLANE_MAP_AIRLINE_LOGOS},
  {{"planeAirlineName", "Show airline name in details"}, PLANE_DETAIL_AIRLINE_NAME},
  {{"planeAirlineLogoBackground", "Airline logo background"}, PLANE_MAP_AIRLINE_TRANSPARENT,
   "white", "transparent"},
  {{"airportCodeFormat", "Airport code format"}, PLANE_MAP_IATA, "icao", "iata"},
};
inline constexpr uint8_t AirlineDefaults = PLANE_MAP_AIRLINE_LOGOS | PLANE_DETAIL_AIRLINE_NAME;
inline constexpr uint8_t MapDefault = PLANE_MAP_LAKES | PLANE_MAP_AIRPORTS | PLANE_MAP_CITY_NAMES | AirlineDefaults;
inline constexpr char MapStorage[] = "planeMap";
inline constexpr uint8_t MapAirlineSaved = 1u << 7;

struct PlaneLabelOption {
  Field field;
  PlaneLabelFlag flag;
};
inline constexpr PlaneLabelOption PlaneLabelOptions[] = {
  {{"planeLabelCallsign", "Show callsign in aircraft labels"}, PLANE_LABEL_CALLSIGN},
  {{"planeLabelFlight", "Show flight number in aircraft labels"}, PLANE_LABEL_FLIGHT},
  {{"planeLabelRoute", "Show route in aircraft labels"}, PLANE_LABEL_ROUTE},
  {{"planeLabelRegistration", "Show registration in aircraft labels"}, PLANE_LABEL_REGISTRATION},
  {{"planeLabelType", "Show aircraft type in aircraft labels"}, PLANE_LABEL_TYPE},
  {{"planeLabelAltitude", "Show altitude in aircraft labels"}, PLANE_LABEL_ALTITUDE},
  {{"planeLabelSpeed", "Show speed in aircraft labels"}, PLANE_LABEL_SPEED},
};
inline constexpr uint8_t PlaneLabelsDefault = PLANE_LABEL_CALLSIGN;
inline constexpr char PlaneLabelsStorage[] = "planeLabels";

inline constexpr Field Screens = {"screens", "Enabled screens", "Keep at least one data screen enabled.", true};
inline constexpr uint32_t ScreenBit(uint8_t id) { return id < 32 ? uint32_t{1} << id : 0; }
inline constexpr uint32_t LegacyScreens = ScreenBit(SCREEN_CLOCK_I) | ScreenBit(SCREEN_PLANES_I)
                                        | ScreenBit(SCREEN_METEO_I) | ScreenBit(SCREEN_FORECAST_I);
inline constexpr uint32_t DefaultScreens = LegacyScreens | ScreenBit(SCREEN_ISS_I);
inline constexpr char ScreenMaskStorage[] = "scrM3";
inline constexpr char ActiveScreenStorage[] = "scr";
inline constexpr uint8_t ActiveScreenDefault = SCREEN_PLANES_I;

inline constexpr char HasPassword[] = "hasPassword";
inline constexpr char FirmwareVersion[] = "version";
inline constexpr char SchemaVersion[] = "schemaVersion";
inline constexpr char LegacyAlertDetail[] = "planeAlertDetail";
inline constexpr char LegacyWindowAz[] = "windowAz";

int32_t ReadNumber(Number id);
bool WriteNumber(Number id, int32_t value);
const char* ReadText(Text id);
bool WriteText(Text id, const char* value);
bool ValidText(Text id, const char* value);
bool WriteClockZone(uint8_t slot, const char* value);
bool ValidBands(uint16_t first, uint16_t middle, uint16_t last);
void WriteMapFlags(uint8_t flags);
bool WritePlaneLabels(uint8_t flags);
uint32_t EnabledScreens();
bool WriteScreens(uint32_t mask);
}
