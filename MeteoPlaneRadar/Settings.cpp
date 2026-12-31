// MeteoPlaneRadar - persisted settings and device state.
// Author: Petr / chiptron.cz (vyvoj / development: chiptron.cz)
#include "SettingsDefinitions.h"
#include "ScreenRegistry.h"
#include "ScreenSchedule.h"
#include "WorldClock.h"
#include <Preferences.h>
#include <ctype.h>
#include <string.h>

namespace {
using namespace SettingsData;

Preferences prefs;

// Slot 0 retains the original single-network keys.
constexpr const char* SsidKeys[WIFI_SLOTS] = {"ssid", "ssid1", "ssid2"};
constexpr const char* PassKeys[WIFI_SLOTS] = {"wpass", "wpass1", "wpass2"};
constexpr char PasswordStorage[] = "pw";
constexpr char OpenCodeKeyStorage[] = "ocKey";
constexpr char PrinterCodeStorage[] = "prnCode";
constexpr char CartoKeyStorage[] = "cartoKey";
constexpr char UsageOrderStorage[] = "usageOrder";
constexpr uint8_t DefaultUsageOrder[USAGE_PROVIDER_COUNT] = {
  USAGE_PROVIDER_CHATGPT, USAGE_PROVIDER_OPENCODE_GO, USAGE_PROVIDER_CLAUDE
};
char ssids[WIFI_SLOTS][33] = {};
char wifiPasswords[WIFI_SLOTS][65] = {};
char adminPassword[33] = "";
char openCodeUsageKey[OPENCODE_API_KEY_MAX + 1] = "";
char printerCode[PRINTER_CODE_MAX + 1] = "";
uint8_t usageOrder[USAGE_PROVIDER_COUNT] = {
  USAGE_PROVIDER_CHATGPT, USAGE_PROVIDER_OPENCODE_GO, USAGE_PROVIDER_CLAUDE
};
char cartoApiKey[CARTO_API_KEY_MAX + 1] = "";

int32_t numbers[] = {
#define SETTING_INITIAL(id, key, label, nvs, type, init, ...) init,
  SETTINGS_NUMBERS(SETTING_INITIAL)
#undef SETTING_INITIAL
};
double latitude = Latitude.initial;
double longitude = Longitude.initial;
bool hasLocation = false;
bool isNight = false;
char watchedCallsign[Definition(Text::Watch).max + 1] = "";
char tar1090Url[Definition(Text::Tar1090).max + 1] = "";
char quotaUrl[Definition(Text::QuotaUrl).max + 1] = "";
char claudeUrl[Definition(Text::ClaudeUrl).max + 1] = "";
char printerHost[Definition(Text::PrinterHost).max + 1] = "";
char* const textBuffers[] = {watchedCallsign, tar1090Url, quotaUrl, claudeUrl, printerHost};
const WorldClockZone* clockZones[CLOCK_ZONE_SLOTS] = {};
uint16_t altitudeBands[] = {BandItems[0].initial, BandItems[1].initial, BandItems[2].initial};
uint16_t altitudeColors[] = {ColorItems[0].initial, ColorItems[1].initial, ColorItems[2].initial, ColorItems[3].initial};
uint8_t mapFlags = MapDefault;
uint8_t planeLabels = PlaneLabelsDefault;
uint32_t screenMask = DefaultScreens;
uint8_t activeScreen = ActiveScreenDefault;

bool uiDirty = false;
unsigned long uiDirtyAt = 0;
void markDirty() {
  uiDirty = true;
  uiDirtyAt = millis();
}

int32_t normalize(const NumberDef& def, int32_t value) {
  if (value >= def.min && value <= def.max) return value;
  if (def.normalize == Normalize::Default) return def.initial;
  // The wrapped settings take unsigned values and start at zero.
  if (def.normalize == Normalize::Wrap && value >= 0) return value % (def.max + 1);
  return value < def.min ? def.min : def.max;
}

// NVS types are part of the persisted format, including signed night offset.
int32_t loadNumber(const NumberDef& def) {
  switch (def.type) {
    case Type::Bool: return prefs.getBool(def.storage, def.initial);
    case Type::U8: return prefs.getUChar(def.storage, def.initial);
    case Type::I8: return prefs.getChar(def.storage, def.initial);
    case Type::U16: return prefs.getUShort(def.storage, def.initial);
  }
  return def.initial;
}

void saveNumber(const NumberDef& def, int32_t value) {
  switch (def.type) {
    case Type::Bool: prefs.putBool(def.storage, value); break;
    case Type::U8: prefs.putUChar(def.storage, value); break;
    case Type::I8: prefs.putChar(def.storage, value); break;
    case Type::U16: prefs.putUShort(def.storage, value); break;
  }
}

void setNumber(Number id, int32_t value) {
  numbers[static_cast<uint8_t>(id)] = normalize(Definition(id), value);
}

void putString(const char* key, const char* value) {
  if (!prefs.begin(Namespace, false)) return;
  prefs.putString(key, value);
  prefs.end();
}

void copyString(char* dst, size_t capacity, const char* src) {
  // Some callers pass back a pointer obtained from a Settings getter.
  const size_t length = src ? strnlen(src, capacity - 1) : 0;
  if (length) memmove(dst, src, length);
  dst[length] = '\0';
}

bool validUsageOrder(const uint8_t* order, uint8_t count) {
  if (!order || count != USAGE_PROVIDER_COUNT) return false;
  uint8_t seen = 0;
  for (uint8_t i = 0; i < count; ++i) {
    const uint8_t provider = order[i];
    if (provider >= USAGE_PROVIDER_COUNT || (seen & (1u << provider))) return false;
    seen |= 1u << provider;
  }
  return true;
}

void storeWifiSlots() {
  if (!prefs.begin(Namespace, false)) return;
  for (uint8_t i = 0; i < WIFI_SLOTS; ++i) {
    prefs.putString(SsidKeys[i], ssids[i]);
    prefs.putString(PassKeys[i], wifiPasswords[i]);
  }
  prefs.end();
}

uint32_t dataScreenMask() {
  uint32_t mask = 0;
  for (uint8_t order = 0; order < SCREEN_N; ++order) {
    const uint8_t id = ScreenAt(order).id;
    if (id != SCREEN_SETTINGS_I) mask |= ScreenBit(id);
  }
  return mask;
}

// "scr" dates back to a different display ordering: 4 and 5 were unused,
// Settings was 6, and the next stored IDs were 7 (ISS) and 8 (ChatGPT).
// Reserve those byte values even though the current runtime IDs differ.
constexpr uint8_t SettingsStorageId = 6;
constexpr uint8_t IssStorageId = 7;
constexpr uint8_t ChatGPTStorageId = 8;
constexpr uint8_t FutureStorageOffset = ChatGPTStorageId - SCREEN_CHATGPT_I;

uint8_t encodeScreen(uint8_t id) {
  switch (id) {
    case SCREEN_SETTINGS_I: return SettingsStorageId;
    case SCREEN_ISS_I: return IssStorageId;
    case SCREEN_CHATGPT_I: return ChatGPTStorageId;
    default: return id > SCREEN_CHATGPT_I ? id + FutureStorageOffset : id;
  }
}

uint8_t decodeScreen(uint8_t id) {
  if (id == SettingsStorageId) return SCREEN_SETTINGS_I;
  if (id == IssStorageId) return SCREEN_ISS_I;
  if (id == ChatGPTStorageId) return SCREEN_CHATGPT_I;
  if (id > ChatGPTStorageId) id -= FutureStorageOffset;
  return (dataScreenMask() & ScreenBit(id)) && id != SCREEN_ISS_I ? id : SCREEN_N;
}
}

namespace SettingsData {
int32_t ReadNumber(Number id) { return numbers[static_cast<uint8_t>(id)]; }

bool WriteNumber(Number id, int32_t value) {
  const auto& def = Definition(id);
  value = normalize(def, value);
  if (value == ReadNumber(id)) return false;
  numbers[static_cast<uint8_t>(id)] = value;
  if (def.write == Write::Debounced) {
    markDirty();
  } else if (def.write == Write::Immediate && prefs.begin(Namespace, false)) {
    saveNumber(def, value);
    prefs.end();
  }
  return true;
}

const char* ReadText(Text id) { return textBuffers[static_cast<uint8_t>(id)]; }

bool ValidText(Text id, const char* value) {
  const auto& def = Definition(id);
  if (!value || strnlen(value, def.max + 1) > def.max) return false;
  if (def.kind == TextKind::Callsign || !*value) return true;
  if (def.kind == TextKind::Host) {
    for (const char* p = value; *p; ++p) {
      if (!isalnum(static_cast<unsigned char>(*p)) && *p != '.' && *p != '-') return false;
    }
    return true;
  }

  const char* host = nullptr;
  if (strncmp(value, "http://", 7) == 0) host = value + 7;
  if (strncmp(value, "https://", 8) == 0) host = value + 8;
  if (!host) return false;
  const size_t authorityLength = strcspn(host, "/?");
  if (!authorityLength || *host == ':' || memchr(host, '@', authorityLength)) return false;
  for (const char* p = host; *p; ++p) {
    if (static_cast<unsigned char>(*p) <= ' ' || *p == '#' || *p == '\\' || *p == '\x7f') return false;
  }
  return true;
}

bool WriteText(Text id, const char* value) {
  const auto& def = Definition(id);
  if (!value || (def.kind != TextKind::Callsign && !ValidText(id, value))) return false;
  char* dst = textBuffers[static_cast<uint8_t>(id)];
  if (def.kind == TextKind::Callsign) {
    char uppercase[Definition(Text::Watch).max + 1];
    copyString(uppercase, sizeof(uppercase), value);
    for (char* p = uppercase; *p; ++p) *p = toupper(static_cast<unsigned char>(*p));
    if (strcmp(dst, uppercase) == 0) return false;
    strcpy(dst, uppercase);
  } else {
    if (strcmp(dst, value) == 0) return false;
    copyString(dst, def.max + 1, value);
  }
  putString(def.storage, dst);
  return true;
}

bool WriteClockZone(uint8_t slot, const char* value) {
  if (!value) return false;
  const auto* zone = WorldClock_Find(value);
  if ((*value && !zone) || zone == clockZones[slot]) return false;
  if (!prefs.begin(Namespace, false)) return false;
  const char* key = ClockZones[slot].storage;
  const bool saved = zone ? prefs.putString(key, zone->id) != 0 : prefs.remove(key);
  prefs.end();
  if (saved) clockZones[slot] = zone;
  return saved;
}

bool ValidBands(uint16_t first, uint16_t middle, uint16_t last) {
  return first >= AltBands.min && first < middle && middle < last && last <= AltBands.max;
}

void WriteMapFlags(uint8_t flags) {
  if (flags == mapFlags) return;
  mapFlags = flags;
  if (!prefs.begin(Namespace, false)) return;
  prefs.putUChar(MapStorage, flags | MapAirlineSaved);
  prefs.end();
}

bool WritePlaneLabels(uint8_t flags) {
  if (flags == planeLabels || !prefs.begin(Namespace, false)) return false;
  const bool saved = prefs.putUChar(PlaneLabelsStorage, flags) != 0;
  prefs.end();
  if (saved) planeLabels = flags;
  return saved;
}

uint32_t EnabledScreens() { return screenMask; }

bool WriteScreens(uint32_t mask) {
  mask &= dataScreenMask();
  // Always leave a data screen reachable.
  if (mask == 0 || mask == screenMask) return false;
  screenMask = mask;
  if (prefs.begin(Namespace, false)) {
    prefs.putUInt(ScreenMaskStorage, screenMask);
    prefs.end();
  }
  return true;
}
}

void Settings_Begin() {
  bool migrateMask = false;
  bool migrateRotate = false;
  int oldWindowAz = -1;
  if (!prefs.begin(Namespace, true)) return;
  latitude = prefs.getDouble(Latitude.storage, Latitude.initial);
  longitude = prefs.getDouble(Longitude.storage, Longitude.initial);
  hasLocation = prefs.getBool(HasLocation, false);
  for (uint8_t i = 0; i < NumberCount; ++i) setNumber(static_cast<Number>(i), loadNumber(Numbers[i]));
  for (uint8_t i = 0; i < TextCount; ++i) {
    const auto& def = Texts[i];
    if (prefs.isKey(def.storage)) prefs.getString(def.storage, textBuffers[i], def.max + 1);
  }
  for (uint8_t i = 0; i < CLOCK_ZONE_SLOTS; ++i) {
    char id[64] = "";
    if (prefs.isKey(ClockZones[i].storage)) prefs.getString(ClockZones[i].storage, id, sizeof(id));
    clockZones[i] = WorldClock_Find(id);
  }

  if (prefs.isKey(ScreenMaskStorage)) {
    screenMask = prefs.getUInt(ScreenMaskStorage, DefaultScreens);
  } else {
    // The v1 mask predates ISS; v2 already carries ISS and ChatGPT.
    const uint8_t legacy = prefs.getUChar("scrM", LegacyScreens) & LegacyScreens;
    screenMask = prefs.getUChar("scrM2", legacy | ScreenBit(SCREEN_ISS_I));
    migrateMask = prefs.isKey("scrM") || prefs.isKey("scrM2");
  }
  screenMask &= dataScreenMask();
  if (!screenMask) screenMask = DefaultScreens;
  activeScreen = decodeScreen(prefs.getUChar(ActiveScreenStorage, encodeScreen(ActiveScreenDefault)));

  // The previous rotation interval was stored in minutes, not seconds.
  if (!prefs.isKey(Definition(Number::AutoRotate).storage) && prefs.isKey("autoR")) {
    setNumber(Number::AutoRotate, prefs.getUChar("autoR", 0) * 60);
    migrateRotate = true;
  }
  // Older map bytes did not have airline flags. A marker distinguishes a
  // legacy byte from a new configuration with both flags off.
  uint8_t knownMapFlags = 0;
  for (const auto& option : MapOptions) knownMapFlags |= option.flag;
  const uint8_t savedMap = prefs.getUChar(MapStorage, MapDefault);
  mapFlags = savedMap & knownMapFlags;
  if (!(savedMap & MapAirlineSaved)) mapFlags |= AirlineDefaults;
  uint8_t knownPlaneLabels = 0;
  for (const auto& option : PlaneLabelOptions) knownPlaneLabels |= option.flag;
  planeLabels = prefs.getUChar(PlaneLabelsStorage, PlaneLabelsDefault) & knownPlaneLabels;
  if (!prefs.isKey(Definition(Number::PlaneAlertMode).storage) && !prefs.getBool("paDet", true)) {
    setNumber(Number::PlaneAlertMode, PA_MODE_RADAR);
  }
  if (prefs.isKey(LegacyWindowAz)) oldWindowAz = prefs.getUShort(LegacyWindowAz, 0);

  for (size_t i = 0; i < BandCount; ++i) altitudeBands[i] = prefs.getUShort(BandItems[i].storage, BandItems[i].initial);
  if (!ValidBands(altitudeBands[0], altitudeBands[1], altitudeBands[2])) {
    for (size_t i = 0; i < BandCount; ++i) altitudeBands[i] = BandItems[i].initial;
  }
  for (size_t i = 0; i < ColorCount; ++i) altitudeColors[i] = prefs.getUShort(ColorItems[i].storage, ColorItems[i].initial);
  if (prefs.isKey(PasswordStorage)) prefs.getString(PasswordStorage, adminPassword, sizeof(adminPassword));
  memset(openCodeUsageKey, 0, sizeof(openCodeUsageKey));
  if (prefs.isKey(OpenCodeKeyStorage) &&
      prefs.getString(OpenCodeKeyStorage, openCodeUsageKey, sizeof(openCodeUsageKey)) &&
      !Settings_ValidOpenCodeUsageKey(openCodeUsageKey)) {
    memset(openCodeUsageKey, 0, sizeof(openCodeUsageKey));
  }
  memset(printerCode, 0, sizeof(printerCode));
  if (prefs.isKey(PrinterCodeStorage) &&
      prefs.getString(PrinterCodeStorage, printerCode, sizeof(printerCode)) &&
      !Settings_ValidPrinterCode(printerCode)) {
    memset(printerCode, 0, sizeof(printerCode));
  }
  memset(cartoApiKey, 0, sizeof(cartoApiKey));
  if (prefs.isKey(CartoKeyStorage) &&
      (!prefs.getString(CartoKeyStorage, cartoApiKey, sizeof(cartoApiKey)) ||
       !Settings_ValidCartoApiKey(cartoApiKey))) {
    memset(cartoApiKey, 0, sizeof(cartoApiKey));
  }
  memcpy(usageOrder, DefaultUsageOrder, sizeof(usageOrder));
  if (prefs.isKey(UsageOrderStorage)) {
    uint8_t stored[USAGE_PROVIDER_COUNT] = {};
    const size_t length = prefs.getBytes(UsageOrderStorage, stored, sizeof(stored));
    // Orders saved before Claude was added list the first two providers only.
    if (length == USAGE_PROVIDER_CLAUDE) stored[length] = USAGE_PROVIDER_CLAUDE;
    if ((length == sizeof(stored) || length == USAGE_PROVIDER_CLAUDE) &&
        validUsageOrder(stored, USAGE_PROVIDER_COUNT)) {
      memcpy(usageOrder, stored, sizeof(usageOrder));
    }
  }
  for (uint8_t i = 0; i < WIFI_SLOTS; ++i) {
    if (prefs.isKey(SsidKeys[i])) prefs.getString(SsidKeys[i], ssids[i], sizeof(ssids[i]));
    if (prefs.isKey(PassKeys[i])) prefs.getString(PassKeys[i], wifiPasswords[i], sizeof(wifiPasswords[i]));
  }
  ScreenSchedule_Load(prefs);
  prefs.end();

  if (!(migrateMask || migrateRotate || oldWindowAz >= 0) || !prefs.begin(Namespace, false)) return;
  if (migrateMask) prefs.putUInt(ScreenMaskStorage, screenMask);
  if (migrateRotate && prefs.putUShort(Definition(Number::AutoRotate).storage, Settings_AutoRotateSec())) {
    prefs.remove("autoR");
  }
  // A legacy window heading becomes the radar's orientation when the user
  // was actually using the window view.
  if (oldWindowAz >= 0) {
    if (!Settings_WindowOn()) {
      prefs.remove(LegacyWindowAz);
    } else {
      setNumber(Number::TopBearing, ((oldWindowAz % 360 + 22) / 45 * 45) % 360);
      if (prefs.putUShort(Definition(Number::TopBearing).storage, Settings_TopBearing())) {
        prefs.remove(LegacyWindowAz);
      }
    }
  }
  prefs.end();
}

// --- WiFi -------------------------------------------------------------------
const char* Settings_WifiSsid(uint8_t slot) { return slot < WIFI_SLOTS ? ssids[slot] : ""; }
const char* Settings_WifiPass(uint8_t slot) { return slot < WIFI_SLOTS ? wifiPasswords[slot] : ""; }
bool Settings_HasWifi() {
  for (const auto& ssid : ssids) if (ssid[0]) return true;
  return false;
}

void Settings_SetWifiSlot(uint8_t slot, const char* ssid, const char* pass) {
  if (slot >= WIFI_SLOTS) return;
  if (!ssid || !*ssid) {
    ssids[slot][0] = '\0';
    wifiPasswords[slot][0] = '\0';
  } else {
    // A blank password field retains the secret only for the same network.
    const bool sameNetwork = strcmp(ssids[slot], ssid) == 0;
    copyString(ssids[slot], sizeof(ssids[slot]), ssid);
    if (pass || !sameNetwork) copyString(wifiPasswords[slot], sizeof(wifiPasswords[slot]), pass);
  }
  storeWifiSlots();
}

void Settings_SetWifi(const char* ssid, const char* pass) {
  if (!ssid || !*ssid) return;
  for (uint8_t i = 0; i < WIFI_SLOTS; ++i) {
    if (strcmp(ssids[i], ssid) == 0) {
      copyString(wifiPasswords[i], sizeof(wifiPasswords[i]), pass);
      storeWifiSlots();
      return;
    }
  }
  // Stage the new network before shifting the existing slots.
  char newSsid[sizeof(ssids[0])];
  char newPass[sizeof(wifiPasswords[0])];
  copyString(newSsid, sizeof(newSsid), ssid);
  copyString(newPass, sizeof(newPass), pass);
  for (int i = WIFI_SLOTS - 1; i > 0; --i) {
    strcpy(ssids[i], ssids[i - 1]);
    strcpy(wifiPasswords[i], wifiPasswords[i - 1]);
  }
  strcpy(ssids[0], newSsid);
  strcpy(wifiPasswords[0], newPass);
  storeWifiSlots();
}

void Settings_ClearWifi() {
  memset(ssids, 0, sizeof(ssids));
  memset(wifiPasswords, 0, sizeof(wifiPasswords));
  storeWifiSlots();
}

// --- Location ---------------------------------------------------------------
double Settings_Lat() { return latitude; }
double Settings_Lon() { return longitude; }
bool Settings_HasLocation() { return hasLocation; }
void Settings_SetLocation(double lat, double lon) {
  latitude = lat;
  longitude = lon;
  hasLocation = true;
  if (!prefs.begin(Namespace, false)) return;
  prefs.putDouble(Latitude.storage, latitude);
  prefs.putDouble(Longitude.storage, longitude);
  prefs.putBool(HasLocation, hasLocation);
  prefs.end();
}

// --- Display ----------------------------------------------------------------
uint8_t Settings_Backlight() { return ReadNumber(isNight ? Number::BrightNight : Number::BrightDay); }
void Settings_SetBacklight(uint8_t pct) { WriteNumber(isNight ? Number::BrightNight : Number::BrightDay, pct); }
uint8_t Settings_BrightDay() { return ReadNumber(Number::BrightDay); }
void Settings_SetBrightDay(uint8_t pct) { WriteNumber(Number::BrightDay, pct); }
void Settings_SetBrightNight(uint8_t pct) { WriteNumber(Number::BrightNight, pct); }
bool Settings_NightAuto() { return ReadNumber(Number::NightAuto); }
void Settings_SetNightAuto(bool on) { WriteNumber(Number::NightAuto, on); }
int8_t Settings_NightOffsetMin() { return ReadNumber(Number::NightOffset); }
void Settings_SetNightOffsetMin(int8_t offset) { WriteNumber(Number::NightOffset, offset); }
bool Settings_IsNight() { return isNight; }
void Settings_SetNight(bool night) { isNight = night; }
uint8_t Settings_NightSource() { return ReadNumber(Number::NightSource); }
void Settings_SetNightSource(uint8_t source) { WriteNumber(Number::NightSource, source); }
uint16_t Settings_NightFromMin() { return ReadNumber(Number::NightFrom); }
uint16_t Settings_NightToMin() { return ReadNumber(Number::NightTo); }
void Settings_SetNightWindow(uint16_t from, uint16_t to) {
  WriteNumber(Number::NightFrom, from);
  WriteNumber(Number::NightTo, to);
}
bool Settings_DarkOn() { return ReadNumber(Number::DarkOn); }
void Settings_SetDarkOn(bool on) { WriteNumber(Number::DarkOn, on); }
uint16_t Settings_DarkFromMin() { return ReadNumber(Number::DarkFrom); }
uint16_t Settings_DarkToMin() { return ReadNumber(Number::DarkTo); }
void Settings_SetDarkWindow(uint16_t from, uint16_t to) {
  WriteNumber(Number::DarkFrom, from);
  WriteNumber(Number::DarkTo, to);
}
bool Settings_DarkAlerts() { return ReadNumber(Number::DarkAlerts); }
void Settings_SetDarkAlerts(bool on) { WriteNumber(Number::DarkAlerts, on); }
uint8_t Settings_ClockLayout() { return ReadNumber(Number::ClockLayout); }
void Settings_SetClockLayout(uint8_t layout) { WriteNumber(Number::ClockLayout, layout); }
const WorldClockZone* Settings_ClockZone(uint8_t slot) { return clockZones[slot]; }
uint8_t Settings_SecondsStyle() { return ReadNumber(Number::SecondsStyle); }
void Settings_SetSecondsStyle(uint8_t style) {
  // The physical control historically interprets an invalid style as "off".
  WriteNumber(Number::SecondsStyle, style > Definition(Number::SecondsStyle).max ? SEC_STYLE_OFF : style);
}
uint16_t Settings_ClockColor() { return ReadNumber(Number::ClockColor); }
void Settings_SetClockColor(uint16_t color) { WriteNumber(Number::ClockColor, color); }
uint16_t Settings_SecondsColor() { return ReadNumber(Number::SecondsColor); }
void Settings_SetSecondsColor(uint16_t color) { WriteNumber(Number::SecondsColor, color); }
uint8_t Settings_ClockFont() { return ReadNumber(Number::ClockFont); }
void Settings_SetClockFont(uint8_t font) { WriteNumber(Number::ClockFont, font); }
bool Settings_MetricUnits() { return ReadNumber(Number::Metric); }
void Settings_SetMetricUnits(bool on) { WriteNumber(Number::Metric, on); }

bool Settings_ScreenEnabled(uint8_t id) {
  return id == SCREEN_SETTINGS_I || (EnabledScreens() & ScreenBit(id));
}

void Settings_SetScreenEnabled(uint8_t id, bool on) {
  if (id == SCREEN_SETTINGS_I) return;
  const uint32_t bit = ScreenBit(id);
  WriteScreens(on ? EnabledScreens() | bit : EnabledScreens() & ~bit);
}

uint16_t Settings_AutoRotateSec() { return ReadNumber(Number::AutoRotate); }
void Settings_SetAutoRotateSec(uint16_t seconds) { WriteNumber(Number::AutoRotate, seconds); }
uint8_t Settings_DotsHideSec() { return ReadNumber(Number::DotsHide); }
void Settings_SetDotsHideSec(uint8_t seconds) { WriteNumber(Number::DotsHide, seconds); }
uint8_t Settings_RadarDensity() { return ReadNumber(Number::RadarDensity); }
bool Settings_MeteoLegend() { return ReadNumber(Number::MeteoLegend); }
void Settings_SetMeteoLegend(bool on) { WriteNumber(Number::MeteoLegend, on); }
bool Settings_MeteoLakes() { return ReadNumber(Number::MeteoLakes); }
bool Settings_MeteoAirports() { return ReadNumber(Number::MeteoAirports); }
bool Settings_MeteoCityNames() { return ReadNumber(Number::MeteoCityNames); }
bool Settings_PlaneLegend() { return ReadNumber(Number::PlaneLegend); }
void Settings_SetPlaneLegend(bool on) { WriteNumber(Number::PlaneLegend, on); }
bool Settings_Iss3D() { return ReadNumber(Number::Iss3D); }
void Settings_SetIss3D(bool on) { WriteNumber(Number::Iss3D, on); }
uint8_t Settings_StarshipShow() { return ReadNumber(Number::StarshipShow); }
void Settings_SetStarshipShow(uint8_t mode) { WriteNumber(Number::StarshipShow, mode); }
bool Settings_PrinterActiveOnly() { return ReadNumber(Number::PrinterActiveOnly); }
void Settings_SetPrinterActiveOnly(bool on) { WriteNumber(Number::PrinterActiveOnly, on); }

// --- Alerts and radar -------------------------------------------------------
bool Settings_StormOnly() { return ReadNumber(Number::StormOnly); }
void Settings_SetStormOnly(bool on) { WriteNumber(Number::StormOnly, on); }
uint8_t Settings_StormDbz() { return ReadNumber(Number::StormDbz); }
void Settings_SetStormDbz(uint8_t dbz) { WriteNumber(Number::StormDbz, dbz); }
uint16_t Settings_StormKm() { return ReadNumber(Number::StormKm); }
void Settings_SetStormKm(uint16_t km) { WriteNumber(Number::StormKm, km); }
PlaneSource Settings_DefaultPlaneSource() { return static_cast<PlaneSource>(ReadNumber(Number::PlaneSource)); }
const char* Settings_Tar1090Url() { return ReadText(Text::Tar1090); }
bool Settings_ValidTar1090Url(const char* url) { return ValidText(Text::Tar1090, url); }
const char* Settings_ChatGPTQuotaUrl() { return ReadText(Text::QuotaUrl); }
bool Settings_ValidChatGPTQuotaUrl(const char* url) { return ValidText(Text::QuotaUrl, url); }
bool Settings_UsageChatGPT() { return ReadNumber(Number::UsageChatGPT); }
void Settings_SetUsageChatGPT(bool on) { WriteNumber(Number::UsageChatGPT, on); }
bool Settings_UsageOpenCode() { return ReadNumber(Number::UsageOpenCode); }
void Settings_SetUsageOpenCode(bool on) { WriteNumber(Number::UsageOpenCode, on); }
const char* Settings_ClaudeQuotaUrl() { return ReadText(Text::ClaudeUrl); }
bool Settings_UsageClaude() { return ReadNumber(Number::UsageClaude); }
void Settings_SetUsageClaude(bool on) { WriteNumber(Number::UsageClaude, on); }
uint8_t Settings_UsageOrder(uint8_t index) {
  return index < USAGE_PROVIDER_COUNT ? usageOrder[index] : 0xFF;
}
bool Settings_SetUsageOrder(const uint8_t* order, uint8_t count) {
  if (!validUsageOrder(order, count)) return false;
  if (memcmp(usageOrder, order, count) == 0) return true;
  memcpy(usageOrder, order, count);
  if (prefs.begin(Namespace, false)) {
    prefs.putBytes(UsageOrderStorage, usageOrder, count);
    prefs.end();
  }
  return true;
}
bool Settings_HasOpenCodeUsageKey() { return openCodeUsageKey[0] != '\0'; }
static bool validSecret(const char* key, size_t max) {
  if (!key) return false;
  const size_t length = strnlen(key, max + 1);
  if (length == 0 || length > max) return false;
  for (size_t i = 0; i < length; ++i) {
    const unsigned char c = static_cast<unsigned char>(key[i]);
    if (c <= 32 || c >= 127) return false;
  }
  return true;
}
bool Settings_ValidOpenCodeUsageKey(const char* key) { return validSecret(key, OPENCODE_API_KEY_MAX); }
bool Settings_SetOpenCodeUsageKey(const char* key) {
  if (!Settings_ValidOpenCodeUsageKey(key)) return false;
  copyString(openCodeUsageKey, sizeof(openCodeUsageKey), key);
  const size_t length = strlen(openCodeUsageKey);
  memset(openCodeUsageKey + length, 0, sizeof(openCodeUsageKey) - length);
  putString(OpenCodeKeyStorage, openCodeUsageKey);
  return true;
}
void Settings_ClearOpenCodeUsageKey() {
  memset(openCodeUsageKey, 0, sizeof(openCodeUsageKey));
  if (!prefs.begin(Namespace, false)) return;
  prefs.remove(OpenCodeKeyStorage);
  prefs.end();
}
const char* Settings_OpenCodeUsageKey() { return openCodeUsageKey; }
const char* Settings_PrinterHost() { return ReadText(Text::PrinterHost); }
bool Settings_HasPrinterCode() { return printerCode[0] != '\0'; }
bool Settings_ValidPrinterCode(const char* code) { return validSecret(code, PRINTER_CODE_MAX); }
bool Settings_SetPrinterCode(const char* code) {
  if (!Settings_ValidPrinterCode(code)) return false;
  copyString(printerCode, sizeof(printerCode), code);
  const size_t length = strlen(printerCode);
  memset(printerCode + length, 0, sizeof(printerCode) - length);
  putString(PrinterCodeStorage, printerCode);
  return true;
}
void Settings_ClearPrinterCode() {
  memset(printerCode, 0, sizeof(printerCode));
  if (!prefs.begin(Namespace, false)) return;
  prefs.remove(PrinterCodeStorage);
  prefs.end();
}
const char* Settings_PrinterCode() { return printerCode; }
uint8_t Settings_PlaneTrailMin() { return ReadNumber(Number::PlaneTrailMin); }
uint8_t Settings_PlanePollSec() { return ReadNumber(Number::PlanePollSec); }
bool Settings_PlaneAlert() { return ReadNumber(Number::PlaneAlert); }
void Settings_SetPlaneAlert(bool on) { WriteNumber(Number::PlaneAlert, on); }
uint16_t Settings_PlaneAlertKm() { return ReadNumber(Number::PlaneAlertKm); }
void Settings_SetPlaneAlertKm(uint16_t km) { WriteNumber(Number::PlaneAlertKm, km); }
uint16_t Settings_PlaneAlertSec() { return ReadNumber(Number::PlaneAlertSec); }
void Settings_SetPlaneAlertSec(uint16_t seconds) { WriteNumber(Number::PlaneAlertSec, seconds); }
uint8_t Settings_PlaneAlertMode() { return ReadNumber(Number::PlaneAlertMode); }
void Settings_SetPlaneAlertMode(uint8_t mode) { WriteNumber(Number::PlaneAlertMode, mode); }
bool Settings_WindowOn() { return ReadNumber(Number::WindowOn); }
void Settings_SetWindowOn(bool on) { WriteNumber(Number::WindowOn, on); }
uint16_t Settings_WindowAz() { return Settings_TopBearing(); }
uint16_t Settings_WindowWidth() { return ReadNumber(Number::WindowWidth); }
void Settings_SetWindowWidth(uint16_t degrees) { WriteNumber(Number::WindowWidth, degrees); }
uint16_t Settings_WindowKm() { return ReadNumber(Number::WindowKm); }
void Settings_SetWindowKm(uint16_t km) { WriteNumber(Number::WindowKm, km); }
bool Settings_ShowRoute() { return ReadNumber(Number::ShowRoute); }
void Settings_SetShowRoute(bool on) { WriteNumber(Number::ShowRoute, on); }
uint8_t Settings_RouteSrc() { return ReadNumber(Number::RouteSource); }
void Settings_SetRouteSrc(uint8_t source) { WriteNumber(Number::RouteSource, source); }
uint8_t Settings_PlaneMapFlags() { return mapFlags; }
uint8_t Settings_GetPlaneLabels() { return planeLabels; }
bool Settings_OnlineMap() { return ReadNumber(Number::OnlineMap); }
bool Settings_PlaneRangeOutline() { return ReadNumber(Number::PlaneRangeOutline); }
uint8_t Settings_MapStyle() { return ReadNumber(Number::MapStyle); }
const char* Settings_CartoApiKey() { return cartoApiKey; }
bool Settings_HasCartoApiKey() { return cartoApiKey[0] != '\0'; }
bool Settings_ValidCartoApiKey(const char* key) {
  // CARTO treats the basemap key as an opaque, case-sensitive ?key= value
  // (https://carto.com/basemaps/apikey/). Accept URL-unreserved ASCII and
  // bound storage locally; CARTO does not publish a fixed format or length.
  if (!key || !*key) return false;
  const size_t length = strnlen(key, CARTO_API_KEY_MAX + 1);
  if (length > CARTO_API_KEY_MAX) return false;
  for (size_t i = 0; i < length; ++i) {
    const char c = key[i];
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '.' || c == '~') continue;
    return false;
  }
  return true;
}
bool Settings_SetCartoApiKey(const char* key) {
  if (!Settings_ValidCartoApiKey(key)) return false;
  if (strcmp(cartoApiKey, key) == 0) return true;
  if (!prefs.begin(Namespace, false)) return false;
  const size_t length = strlen(key);
  const bool saved = prefs.putString(CartoKeyStorage, key) == length;
  prefs.end();
  if (!saved) return false;
  copyString(cartoApiKey, sizeof(cartoApiKey), key);
  memset(cartoApiKey + length, 0, sizeof(cartoApiKey) - length);
  return true;
}
bool Settings_ClearCartoApiKey() {
  if (!prefs.begin(Namespace, false)) return false;
  const bool cleared = !prefs.isKey(CartoKeyStorage) || prefs.remove(CartoKeyStorage);
  prefs.end();
  if (cleared) memset(cartoApiKey, 0, sizeof(cartoApiKey));
  return cleared;
}
uint16_t Settings_PlaneIconScalePct() { return ReadNumber(Number::PlaneIconScale); }
void Settings_SetPlaneIconScalePct(uint16_t pct) { WriteNumber(Number::PlaneIconScale, pct); }
bool Settings_PlaneMilitary() { return ReadNumber(Number::PlaneMilitary); }
uint16_t Settings_AirlineLogoScalePct() { return ReadNumber(Number::AirlineLogoScale); }

uint16_t Settings_AltBandM(uint8_t i) { return i < BandCount ? altitudeBands[i] : 0; }
void Settings_SetAltBandsM(uint16_t first, uint16_t middle, uint16_t last) {
  if (!ValidBands(first, middle, last)) return;
  if (first == altitudeBands[0] && middle == altitudeBands[1] && last == altitudeBands[2]) return;
  altitudeBands[0] = first;
  altitudeBands[1] = middle;
  altitudeBands[2] = last;
  if (!prefs.begin(Namespace, false)) return;
  for (size_t i = 0; i < BandCount; ++i) prefs.putUShort(BandItems[i].storage, altitudeBands[i]);
  prefs.end();
}

uint16_t Settings_AltColor(uint8_t band) { return band < ColorCount ? altitudeColors[band] : UINT16_MAX; }
void Settings_SetAltColor(uint8_t band, uint16_t color) {
  if (band >= ColorCount || color == altitudeColors[band]) return;
  altitudeColors[band] = color;
  if (prefs.begin(Namespace, false)) {
    prefs.putUShort(ColorItems[band].storage, color);
    prefs.end();
  }
}

uint16_t Settings_AltMinFt() { return ReadNumber(Number::AltMin); }
uint16_t Settings_AltMaxFt() { return ReadNumber(Number::AltMax); }
void Settings_SetAltRangeFt(uint16_t lo, uint16_t hi) {
  if (hi <= lo) {
    lo = Definition(Number::AltMin).initial;
    hi = Definition(Number::AltMax).initial;
  }
  if (lo == Settings_AltMinFt() && hi == Settings_AltMaxFt()) return;
  setNumber(Number::AltMin, lo);
  setNumber(Number::AltMax, hi);
  if (prefs.begin(Namespace, false)) {
    saveNumber(Definition(Number::AltMin), lo);
    saveNumber(Definition(Number::AltMax), hi);
    prefs.end();
  }
}

bool Settings_OnlyWithCallsign() { return ReadNumber(Number::OnlyCallsign); }
void Settings_SetOnlyWithCallsign(bool on) { WriteNumber(Number::OnlyCallsign, on); }
bool Settings_SquawkAlert() { return ReadNumber(Number::SquawkAlert); }
void Settings_SetSquawkAlert(bool on) { WriteNumber(Number::SquawkAlert, on); }
bool Settings_BuzzerQuotaReset() { return ReadNumber(Number::BuzzerQuotaReset); }
void Settings_SetBuzzerQuotaReset(bool on) { WriteNumber(Number::BuzzerQuotaReset, on); }
bool Settings_BuzzerQuotaEmpty() { return ReadNumber(Number::BuzzerQuotaEmpty); }
void Settings_SetBuzzerQuotaEmpty(bool on) { WriteNumber(Number::BuzzerQuotaEmpty, on); }
bool Settings_BuzzerSquawk() { return ReadNumber(Number::BuzzerSquawk); }
void Settings_SetBuzzerSquawk(bool on) { WriteNumber(Number::BuzzerSquawk, on); }
const char* Settings_WatchCallsign() { return ReadText(Text::Watch); }
void Settings_SetWatchCallsign(const char* value) { WriteText(Text::Watch, value ? value : ""); }

// --- Device state and admin password ----------------------------------------
uint8_t Settings_PlaneRange() { return ReadNumber(Number::PlaneRange); }
void Settings_SetPlaneRange(uint8_t range) { WriteNumber(Number::PlaneRange, range); }
uint8_t Settings_MeteoRange() { return ReadNumber(Number::MeteoRange); }
void Settings_SetMeteoRange(uint8_t range) { WriteNumber(Number::MeteoRange, range); }
uint16_t Settings_TopBearing() { return ReadNumber(Number::TopBearing); }
void Settings_SetTopBearing(uint16_t degrees) { WriteNumber(Number::TopBearing, degrees); }
uint8_t Settings_Screen() { return activeScreen; }
void Settings_SetScreen(uint8_t id) {
  if (id == activeScreen) return;
  activeScreen = id;
  markDirty();
}

bool Settings_HasAdminPassword() { return adminPassword[0] != '\0'; }
const char* Settings_AdminPassword() { return adminPassword; }
void Settings_SetAdminPassword(const char* plain) {
  if (plain && strcmp(plain, " ") == 0) plain = "";
  copyString(adminPassword, sizeof(adminPassword), plain);
  const size_t length = strlen(adminPassword);
  memset(adminPassword + length, 0, sizeof(adminPassword) - length);
  putString(PasswordStorage, adminPassword);
}

bool Settings_CheckAdminPassword(const char* plain) {
  if (!Settings_HasAdminPassword()) return true;
  if (!plain) return false;
  const size_t length = strlen(plain);
  uint8_t diff = 0;
  // Loop over the full stored buffer to avoid leaking where a guess differs.
  for (size_t i = 0; i < sizeof(adminPassword); ++i) {
    diff |= (i < length ? plain[i] : '\0') ^ adminPassword[i];
  }
  return diff == 0;
}

void Settings_Tick() {
  if (uiDirty && millis() - uiDirtyAt >= 2000) Settings_Flush();
}

void Settings_Flush() {
  if (!uiDirty) return;
  if (!prefs.begin(Namespace, false)) {
    uiDirtyAt = millis();
    return;
  }
  for (uint8_t i = 0; i < NumberCount; ++i) {
    if (Numbers[i].write == Write::Debounced) saveNumber(Numbers[i], numbers[i]);
  }
  if (activeScreen == SCREEN_SETTINGS_I || (dataScreenMask() & ScreenBit(activeScreen))) {
    prefs.putUChar(ActiveScreenStorage, encodeScreen(activeScreen));
  }
  prefs.end();
  uiDirty = false;
}

void Settings_ClearAll() {
  if (prefs.begin(Namespace, false)) { prefs.clear(); prefs.end(); }
  ScreenSchedule_Reset();
  for (uint8_t i = 0; i < NumberCount; ++i) numbers[i] = Numbers[i].initial;
  for (char* text : textBuffers) text[0] = '\0';
  for (auto& zone : clockZones) zone = nullptr;
  for (size_t i = 0; i < BandCount; ++i) altitudeBands[i] = BandItems[i].initial;
  for (size_t i = 0; i < ColorCount; ++i) altitudeColors[i] = ColorItems[i].initial;
  latitude = Latitude.initial;
  longitude = Longitude.initial;
  hasLocation = false;
  isNight = false;
  mapFlags = MapDefault;
  planeLabels = PlaneLabelsDefault;
  screenMask = DefaultScreens;
  activeScreen = ActiveScreenDefault;
  memset(adminPassword, 0, sizeof(adminPassword));
  memset(openCodeUsageKey, 0, sizeof(openCodeUsageKey));
  memset(printerCode, 0, sizeof(printerCode));
  memset(cartoApiKey, 0, sizeof(cartoApiKey));
  memcpy(usageOrder, DefaultUsageOrder, sizeof(usageOrder));
  memset(ssids, 0, sizeof(ssids));
  memset(wifiPasswords, 0, sizeof(wifiPasswords));
  uiDirty = false;
}
