// =============================================================================
//  MeteoPlaneRadar
//  The configuration web server. See WebConfig.h.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "WebConfig.h"
#include "WebPage.h"
#include "WebUpdate.h"
#include "WebAuth.h"
#include "WebPreview.h"
#include "WebGeocode.h"
#include "ScreenRegistry.h"
#include "ScreenManager.h"
#include "Gestures.h"
#include "Display_ST7701.h"
#include "DisplaySync.h"
#include "SettingsSchema.h"
#include "ISSData.h"
#include "StarshipData.h"
#include "Settings.h"
#include "BambuPrinter.h"
#include "Status.h"
#include "Version.h"
#include "Config.h"
#include "Forecast.h"
#include "NightMode.h"
#include "PlaneIcon.h"
#include "Watchdog.h"
#include "Reboot.h"

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include "Board.h"
#include <esp_system.h>
#include <math.h>
#include <string.h>
#include "TimeZone.h"

static WebServer  s_srv(WEB_PORT);
static DNSServer  s_dns;
static bool s_apMode = false;
static bool s_running = false;
static bool s_wantConnect = false;
static bool s_wantRestart = false;

// Settings that need a restart - the location and the
// set of screens - are no longer waiting for a Save button. The page sends them
// the moment they change, like everything else, and they wait HERE, in RAM,
// untouched by the running firmware (which still has the old state cached).
// They are written and the device restarts when the user presses "Restart now"
// on the page, or by itself RESTART_DELAY_MS after the last such change - so a
// change is never left hanging until the next power cut, and ticking five
// boxes in a row still costs one restart.
#define RESTART_DELAY_MS 120000UL
static JsonDocument  s_pend;             // lat, lon, screens{...}
static bool          s_pendOn = false;
static unsigned long s_pendAt = 0;       // millis() of the last such change

// Queued remote-control requests - see the note in WebConfig.h.
static int s_reqScreen     = -1;
static int s_reqScreenStep = 0;
static int s_reqRangeStep  = 0;
static bool s_reqBuzzer    = false;

bool WebConfig_WantsWifiConnect()  { return s_wantConnect; }
void WebConfig_ClearWifiConnect()  { s_wantConnect = false; }
bool WebConfig_WantsRestart()      { return s_wantRestart; }

int  WebConfig_TakeScreen()     { int v = s_reqScreen;     s_reqScreen = -1;    return v; }
int  WebConfig_TakeScreenStep() { int v = s_reqScreenStep; s_reqScreenStep = 0; return v; }
int  WebConfig_TakeRangeStep()  { int v = s_reqRangeStep;  s_reqRangeStep = 0;  return v; }
bool WebConfig_TakeBuzzerTest() { bool v = s_reqBuzzer;    s_reqBuzzer = false; return v; }

// --- Helpers ----------------------------------------------------------------
static void sendJson(int code, JsonDocument& doc) {
  String out;
  if (doc.overflowed() || !out.reserve(measureJson(doc))) {
    s_srv.send(503, "application/json", "{\"error\":\"Not enough memory\"}");
    return;
  }
  serializeJson(doc, out);
  s_srv.send(code, "application/json", out);
}

static bool readBody(JsonDocument& doc) {
  if (!s_srv.hasArg("plain")) return false;
  return deserializeJson(doc, s_srv.arg("plain")) == DeserializationError::Ok;
}

static bool validConfig(JsonObjectConst cfg) {
  String error;
  if (!cfg.isNull() && Settings_Validate(cfg, error)) return true;
  JsonDocument res;
  res["error"] = error.length() ? error : String("Expected a settings object");
  sendJson(400, res);
  return false;
}

static void handleSchema() {
  JsonDocument doc;
  Settings_Describe(doc.to<JsonObject>());
  sendJson(200, doc);
}

static void handleValidate() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  if (validConfig(doc["config"].as<JsonObjectConst>()))
    s_srv.send(200, "application/json", "{\"ok\":true}");
}

// Does anything held back differ from what the device runs with? Ticking a
// box and unticking it again leaves nothing to restart for.
static bool pendDiffers() {
  JsonObjectConst p = s_pend.as<JsonObjectConst>();
  if ((!p["lat"].isNull() || !p["lon"].isNull()) && !Settings_HasLocation()) return true;
  if (!p["lat"].isNull() && fabs(p["lat"].as<double>() - Settings_Lat()) > 1e-6) return true;
  if (!p["lon"].isNull() && fabs(p["lon"].as<double>() - Settings_Lon()) > 1e-6) return true;
  JsonObjectConst scr = p["screens"];
  if (!scr.isNull())
    for (uint8_t i = 0; i < SCREEN_N; ++i) {
      const auto& m = ScreenAt(i);
      JsonVariantConst v = scr[m.key];
      if (!v.isNull() && v.as<bool>() != Settings_ScreenEnabled(m.id)) return true;
    }
  return false;
}

// Seconds until the device restarts by itself; 0 = nothing waiting.
static uint32_t pendLeftS() {
  if (!s_pendOn) return 0;
  const unsigned long gone = millis() - s_pendAt;
  return gone >= RESTART_DELAY_MS ? 1 : (uint32_t)((RESTART_DELAY_MS - gone + 999) / 1000);
}

// Write what was held back and ask the loop for a restart.
static void applyPending() {
  if (!s_pendOn) return;
  s_pendOn = false;
  const double oldLat = Settings_Lat(), oldLon = Settings_Lon();
  Settings_FromJson(s_pend.as<JsonObjectConst>());
  Settings_Flush();
  s_pend.clear();
  const bool moved = (fabs(oldLat - Settings_Lat()) > 1e-6) ||
                     (fabs(oldLon - Settings_Lon()) > 1e-6);
  if (moved) {
    Forecast_Invalidate();
  }
  // These reach too far into cached state (decoded radar frames, allocated
  // buffers, which screen is even reachable) to be worth unpicking at runtime.
  // A restart is a second and a half and guarantees a clean result.
  s_wantRestart = true;
}

// What the page should show: the held-back values over the running ones, and
// how long until the restart.
static void pendOverlay(JsonObject o) {
  if (s_pendOn) {
    JsonObjectConst p = s_pend.as<JsonObjectConst>();
    if (!p["lat"].isNull())      o["lat"] = p["lat"];
    if (!p["lon"].isNull())      o["lon"] = p["lon"];
    JsonObjectConst scr = p["screens"];
    if (!scr.isNull()) {
      JsonObject os = o["screens"];
      for (JsonPairConst kv : scr) os[kv.key()] = kv.value();
    }
  }
  o["restartPending"] = s_pendOn;
  o["restartIn"] = pendLeftS();
}

// --- Endpoints --------------------------------------------------------------
static void handleRoot() {
  s_srv.sendHeader("Cache-Control", "no-store");
  // Declare UTF-8 in the response as well as the document.
  s_srv.send_P(200, "text/html; charset=utf-8", PAGE_HTML);
}

static void handlePlaneIconLegend() {
  size_t size;
  const uint8_t* png = PlaneIcon_Legend(size);
  s_srv.sendHeader("Cache-Control", "no-store");
  s_srv.send_P(200, "image/png", reinterpret_cast<const char*>(png), size);
}

static void handleGetConfig() {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  Settings_ToJson(o);
  JsonArray registry = o["screenRegistry"].to<JsonArray>();
  for (uint8_t i = 0; i < SCREEN_N; ++i) {
    const auto& screen = ScreenAt(i);
    JsonObject item = registry.add<JsonObject>();
    item["id"] = screen.id;
    item["key"] = screen.key;
    item["name"] = screen.name;
  }
  // The remembered networks: names only. A password never leaves the device;
  // the page is told whether one is stored, so it can say so.
  {
    JsonArray w = o["wifi"].to<JsonArray>();
    for (uint8_t i = 0; i < WIFI_SLOTS; i++) {
      JsonObject e = w.add<JsonObject>();
      e["ssid"] = Settings_WifiSsid(i);
      e["hasPass"] = Settings_WifiPass(i)[0] != '\0';
    }
  }
  pendOverlay(o);
  o["version"] = FW_VERSION;
  o["apMode"]  = s_apMode;
  o["ip"]      = s_apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  sendJson(200, doc);
}

static void handlePostConfig() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  // Validate edits against the pending selection as well as running settings.
  // Two partial changes must not disable the last remaining data screen.
  if (s_pendOn && doc["screens"].is<JsonObject>()) {
    JsonObject requested = doc["screens"];
    for (JsonPairConst kv : s_pend["screens"].as<JsonObjectConst>()) {
      if (!requested.containsKey(kv.key().c_str())) requested[kv.key()] = kv.value();
    }
  }
  if (s_pendOn && (doc.containsKey("lat") || doc.containsKey("lon"))) {
    for (const char* key : {"lat", "lon"})
      if (!doc.containsKey(key) && s_pend.containsKey(key)) doc[key] = s_pend[key];
  }
  if (!validConfig(doc.as<JsonObjectConst>())) return;

  // 0.9.8: the restart-bound keys are taken out and held back (see s_pend).
  if (Settings_StageRestart(doc.as<JsonObject>(), s_pend)) {
    s_pendOn = pendDiffers();
    if (s_pendOn) s_pendAt = millis();
    else          s_pend.clear();
  }

  if (Settings_FromJson(doc.as<JsonObjectConst>())) DisplaySync::request();

  // Applied straight away - these are the ones you want to see change while
  // you are still looking at the slider.
  NightMode_Apply();

  JsonDocument res;
  res["ok"] = true;
  res["restartPending"] = s_pendOn;
  res["restartIn"] = pendLeftS();
  sendJson(200, res);
}

// Jump to a screen, or step one along. Disabled screens are refused rather than
// silently ignored, so the page can say why nothing happened.
static void handleScreen() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }

  JsonVariantConst idx = doc["index"];
  if (!idx.isNull()) {
    int i = idx.as<int>();
    if (i < 0 || i >= SCREEN_N) {
      s_srv.send(400, "application/json", "{\"error\":\"range\"}");
      return;
    }
    if (!Settings_ScreenEnabled((uint8_t)i)) {
      s_srv.send(409, "application/json", "{\"error\":\"disabled\"}");
      return;
    }
    s_reqScreen = i;
  } else {
    int st = doc["step"] | 0;
    s_reqScreenStep = (st < 0) ? -1 : ((st > 0) ? +1 : 0);
  }
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

// Change the range on whichever radar screen is showing. The screens that have
// no range simply ignore it, exactly as a swipe does.
static void handleRange() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  int st = doc["step"] | 0;
  s_reqRangeStep = (st < 0) ? -1 : ((st > 0) ? +1 : 0);
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

// A gesture from the live preview. Return a ticket so the browser can ask for
// a frame after the drawing loop has handled the gesture.
static void handleTouch() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }

  const char* name = doc["kind"] | "";
  GestureKind kind = GestureKind::None;
  if (!strcmp(name, "tap")) kind = GestureKind::Tap;
  else if (!strcmp(name, "doubletap")) kind = GestureKind::DoubleTap;
  else if (!strcmp(name, "hold")) kind = GestureKind::Hold;
  else if (!strcmp(name, "horizontal")) kind = GestureKind::Horizontal;
  else if (!strcmp(name, "vertical")) kind = GestureKind::Vertical;

  const int x = doc["x"] | -1;
  const int y = doc["y"] | -1;
  const int firstX = kind == GestureKind::DoubleTap ? (doc["firstX"] | -1) : x;
  const int firstY = kind == GestureKind::DoubleTap ? (doc["firstY"] | -1) : y;
  const auto onScreen = [](int lx, int ly) {
    return lx >= 0 && lx < LCD_WIDTH && ly >= 0 && ly < LCD_HEIGHT;
  };
  if (kind == GestureKind::None || !onScreen(x, y) || !onScreen(firstX, firstY)) {
    s_srv.send(400, "application/json", "{\"error\":\"gesture\"}");
    return;
  }
  int dir = 0;
  if (kind == GestureKind::Horizontal || kind == GestureKind::Vertical) {
    dir = (doc["dir"] | 0) < 0 ? -1 : +1;
  }
  uint32_t ticket;
  if (!Gestures_Remote({kind, x, y, dir}, ticket, firstX, firstY)) {
    s_srv.send(503, "application/json", "{\"error\":\"busy\"}");
    return;
  }
  JsonDocument res;
  res["ok"] = true;
  res["ticket"] = ticket;
  sendJson(200, res);
}

// Beep the buzzer for one second, as a test. The request is queued like every
// other remote-control action; loop() drives the actual pulse, because the
// handler must not sit and wait (and must not touch the I2C bus on its own).
static void handleBuzzer() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  s_reqBuzzer = true;
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

// Switch the display off or on, as Screen off and a touch do on the device.
static void handleDisplay() {
  JsonDocument doc;
  if (!readBody(doc) || !doc["on"].is<bool>()) {
    s_srv.send(400, "application/json", "{\"error\":\"json\"}");
    return;
  }
  if (doc["on"].as<bool>()) NightMode_Wake(DARK_WAKE_MS);
  else NightMode_SwitchOff();
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

static void handleStatus() {
  JsonDocument doc;
  doc["version"] = FW_VERSION;
  // Which panel the firmware decided it is running on. One binary serves both
  // boards, so this is the first thing to ask about when a bug report says the
  // picture rolls or the touch is dead. A "?" means detection fell back.
  doc["board"] = Board_Detected() ? Board_Name() : "? -> " + String(Board_Name());
  doc["ip"]   = s_apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
  doc["restartIn"] = pendLeftS();        // 0.9.8: 0 = nothing waiting
  doc["ssid"] = s_apMode ? String(AP_SSID) : WiFi.SSID();
  doc["rssi"] = s_apMode ? 0 : WiFi.RSSI();

  unsigned long up = millis() / 1000UL;
  char ub[32];
  snprintf(ub, sizeof(ub), "%lud %02lu:%02lu:%02lu",
           up / 86400UL, (up / 3600UL) % 24UL, (up / 60UL) % 60UL, up % 60UL);
  doc["uptime"] = ub;

  doc["heap"]  = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  doc["psram"] = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_SPIRAM);

  const char* rr = "?";
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  rr = "power on"; break;
    case ESP_RST_SW:       rr = "software"; break;
    case ESP_RST_PANIC:    rr = "PANIC"; break;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      rr = "WATCHDOG"; break;
    case ESP_RST_BROWNOUT: rr = "BROWNOUT"; break;
    case ESP_RST_EXT:      rr = "reset pin"; break;
    default: break;
  }
  if (const char* reason = Reboot_LastRequestedReason()) rr = reason;
  // 0.9.2: a watchdog restart the stuck-loop guard caused says what hung.
  if (const char* w = Watchdog_StuckWhat()) {
    static char rb[48];
    snprintf(rb, sizeof(rb), "WATCHDOG (stalled: %s)", w);
    rr = rb;
  }
  doc["resetReason"] = rr;

  // The time zone, because "the clock is wrong" is otherwise impossible to
  // diagnose remotely. Says where the offset came from: the compiled-in Czech
  // rule, or the forecast for the user's own coordinates.
  {
    char tzb[48];
    const int off = TimeZone_Offset();
    snprintf(tzb, sizeof(tzb), "%s (UTC%+d:%02d, %s)", TimeZone_Text(),
             off / 3600, (off < 0 ? -off : off) % 3600 / 60,
             TimeZone_FromNetwork() ? "from location" : "from Config.h");
    doc["timezone"] = tzb;
  }

  // What the device is showing right now, so the remote control can highlight
  // the active screen and print the range instead of guessing.
  const uint8_t scr = (uint8_t)MPR_CurrentScreen();
  doc["screen"] = scr;
  doc["displayOn"] = !NightMode_ScreenOff();
  char rb[24] = "";
  const auto* screen = ScreenById(scr);
  if (screen && screen->rangeText) screen->rangeText(rb, sizeof(rb));
  doc["range"] = rb;                       // empty on screens without one

  JsonArray en = doc["enabled"].to<JsonArray>();
  for (uint8_t i = 0; i < SCREEN_N; i++) en.add(Settings_ScreenEnabled(i));

  char b[64];
  Status_Text(ST_ADSB, b, sizeof(b));     doc["adsb"] = b;
  Status_Text(ST_RADAR, b, sizeof(b));    doc["radar"] = b;
  Status_Text(ST_FORECAST, b, sizeof(b)); doc["forecast"] = b;
  Status_Text(ST_STORM, b, sizeof(b));    doc["storm"] = b;
  Status_Text(ST_PLANEWATCH, b, sizeof(b)); doc["planeWatch"] = b;
  Status_Text(ST_ROUTE, b, sizeof(b));    doc["route"] = b;       // 0.9.7
  BambuPrinter_StatusText(b, sizeof(b));  doc["printer"] = b;
  doc["starship"] = StarshipData_StatusText();
  doc["issPosition"] = ISSData_PositionStatus();
  const ISSDock* docks = ISSData_Docks();
  const char* dockingStatus = ISSData_DockingStatus();
  doc["issDocking"] = *dockingStatus ? dockingStatus : "Launch Library 2";
  if (docks) {
    int occupied = 0;
    for (int i = 0; i < ISS_PORT_COUNT; ++i) occupied += docks[i].vehicle != ISS_EMPTY;
    doc["issDockedCount"] = occupied;
  }
  sendJson(200, doc);
}

// --- Remembered WiFi networks (0.8.0) ----------------------------------------
// Saves the three slots WITHOUT connecting. The point is to enter the office
// network at home, before the device is carried there; it is tried whenever
// the current network goes away. A missing or empty "pass" keeps whatever is
// stored, because the page never knows the stored passwords.
static void handleWifiList() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  JsonArrayConst nets = doc["nets"];
  if (nets.isNull()) { s_srv.send(400, "application/json", "{\"error\":\"nets\"}"); return; }
  for (uint8_t i = 0; i < WIFI_SLOTS && i < nets.size(); i++) {
    const char* ssid = nets[i]["ssid"] | "";
    const char* pass = nets[i]["pass"] | "";
    Settings_SetWifiSlot(i, ssid, (pass && *pass) ? pass : nullptr);
  }
  s_srv.send(200, "application/json", "{\"ok\":true}");
}

static void handleScan() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n && i < 20; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["ssid"] = WiFi.SSID(i);
    o["rssi"] = WiFi.RSSI(i);
  }
  WiFi.scanDelete();
  sendJson(200, doc);
}

static void handleWifi() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  const char* ssid = doc["ssid"] | "";
  const char* pass = doc["pass"] | "";
  if (!*ssid) { s_srv.send(400, "application/json", "{\"error\":\"ssid\"}"); return; }
  Settings_SetWifi(ssid, pass);
  s_wantConnect = true;
  JsonDocument res; res["ok"] = true;
  sendJson(200, res);
}

static void handleExport() {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  Settings_Export(o);
  // Never in it: the WiFi passwords, the admin password and API keys.
  // A backup file ends up in a download folder, in an email, in a support ticket.
  String out;
  serializeJsonPretty(doc, out);
  s_srv.sendHeader("Cache-Control", "no-store");
  s_srv.sendHeader("Content-Disposition", "attachment; filename=meteoplaneradar.json");
  s_srv.send(200, "application/json", out);
}
static void handleExportPost() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  if (!WebAuth_Admin(s_srv, doc.as<JsonObjectConst>())) return;
  handleExport();
}

static void handleImport() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  if (!WebAuth_Admin(s_srv, doc.as<JsonObjectConst>())) return;
  JsonObjectConst cfg = doc["config"];
  if (cfg.isNull()) { s_srv.send(400, "application/json", "{\"error\":\"config\"}"); return; }
  if (!validConfig(cfg)) return;
  Settings_FromJson(cfg);
  Settings_Flush();
  NightMode_Apply();
  s_pend.clear(); s_pendOn = false;      // the import is the newer word
  s_wantRestart = true;
  JsonDocument res; res["ok"] = true;
  sendJson(200, res);
}

// Write-only OpenCode Go API key. The page sends a non-empty key to replace
// the stored one or {clear:true} to remove it; the device only reports whether
// a key is configured. It is never included in config JSON or backups.
static void handleUsageKey() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  const JsonVariantConst clear = doc["clear"];
  const JsonVariantConst key = doc["key"];
  if (clear.is<bool>() && clear.as<bool>()) {
    Settings_ClearOpenCodeUsageKey();
  } else if (key.is<const char*>()) {
    const char* value = key.as<const char*>();
    if (!*value) {
      Settings_ClearOpenCodeUsageKey();
    } else if (!Settings_ValidOpenCodeUsageKey(value) || !Settings_SetOpenCodeUsageKey(value)) {
      s_srv.send(400, "application/json", "{\"error\":\"openCodeUsageKey\"}");
      return;
    }
  } else {
    s_srv.send(400, "application/json", "{\"error\":\"openCodeUsageKey\"}");
    return;
  }
  JsonDocument res;
  res["ok"] = true;
  res["hasOpenCodeUsageKey"] = Settings_HasOpenCodeUsageKey();
  sendJson(200, res);
}

// Write-only printer access code, with the same contract as the key above.
static void handlePrinterCode() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  const char* code = doc["code"].as<const char*>();
  if (doc["clear"] | false) {
    Settings_ClearPrinterCode();
  } else if (!Settings_SetPrinterCode(code)) {
    s_srv.send(400, "application/json", "{\"error\":\"printerCode\"}");
    return;
  }
  JsonDocument res;
  res["ok"] = true;
  res["hasPrinterCode"] = Settings_HasPrinterCode();
  sendJson(200, res);
}

// Keep the CARTO key out of the config, import and export payloads.
static void handleCartoKey() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  const JsonVariantConst clear = doc["clear"];
  const JsonString key = doc["key"].as<JsonString>();
  const bool clearing = clear.is<bool>() && clear.as<bool>() && !doc.containsKey("key");
  if (!clearing && (doc.containsKey("clear") || key.isNull() ||
                    key.size() != strlen(key.c_str()) || !Settings_ValidCartoApiKey(key.c_str()))) {
    s_srv.send(400, "application/json", "{\"error\":\"cartoApiKey\"}");
    return;
  }
  if (!(clearing ? Settings_ClearCartoApiKey() : Settings_SetCartoApiKey(key.c_str()))) {
    s_srv.send(503, "application/json", "{\"error\":\"Could not update the stored CARTO API key.\"}");
    return;
  }
  JsonDocument res;
  res["ok"] = true;
  res["hasCartoApiKey"] = Settings_HasCartoApiKey();
  sendJson(200, res);
}

// 0.8.6: the admin password has an endpoint of its own. Before, the same field
// unlocked update/import/reset AND went out with every Save as the new
// password - a typo made while unlocking a reset was quietly saved as the new
// password. Now: {password: current, newPassword: new}; the current one goes
// through the same check as every other protected action, and an empty new
// password switches the protection off.
static void handlePassword() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  if (!WebAuth_Admin(s_srv, doc.as<JsonObjectConst>())) return;
  Settings_SetAdminPassword(doc["newPassword"] | "");
  // The update page checks the password on every request, so the new one is
  // live immediately - no restart needed.
  s_srv.send(200, "application/json",
             Settings_HasAdminPassword() ? "{\"ok\":true,\"hasPassword\":true}"
                                         : "{\"ok\":true,\"hasPassword\":false}");
}

static void handleReboot() {
  // 0.9.8: "Restart now" on the page - what was held back goes in first.
  const auto reason = s_pendOn ? RebootReason::Settings : RebootReason::Requested;
  if (s_pendOn) { applyPending(); Serial.println("Settings changed, restarting on request"); }
  Settings_Flush();
  s_srv.send(200, "application/json", "{\"ok\":true}");
  delay(200);
  Reboot_Now(reason);
}

static void handleReset() {
  JsonDocument doc;
  readBody(doc);
  if (!WebAuth_Admin(s_srv, doc.as<JsonObjectConst>())) return;
  s_srv.send(200, "application/json", "{\"ok\":true}");
  delay(200);
  Settings_ClearAll();
  Reboot_Now(RebootReason::FactoryReset);
}

// Captive portal: whatever the phone asks for, hand it the setup page. Without
// this the "sign in to network" banner never appears and the user is left
// typing an IP address they have not been told.
static void handleNotFound() {
  if (s_apMode) {
    s_srv.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
    s_srv.send(302, "text/plain", "");
    return;
  }
  s_srv.send(404, "text/plain", "404");
}

// --- Lifecycle --------------------------------------------------------------
void WebConfig_Begin(bool apMode) {
  s_apMode = apMode;

  // The handlers are registered ONCE for the life of the process. This function
  // is called at least twice in a normal boot - first for the access point,
  // then again after joining the home network - and WebServer::on() appends to
  // a list rather than replacing, so registering again would leave a duplicate
  // of every route behind.
  if (s_running) {
    // Only the role-specific parts change.
    if (apMode) {
      s_dns.setErrorReplyCode(DNSReplyCode::NoError);
      s_dns.start(53, "*", WiFi.softAPIP());
    } else {
      s_dns.stop();
      if (MDNS.begin(WEB_HOSTNAME)) MDNS.addService("http", "tcp", WEB_PORT);
      Serial.printf("Web: http://%s.local/ or http://%s/\n",
                    WEB_HOSTNAME, WiFi.localIP().toString().c_str());
    }
    return;
  }

  s_srv.on("/", HTTP_GET, handleRoot);
  s_srv.on("/aircraft-icons.png", HTTP_GET, handlePlaneIconLegend);
  s_srv.on("/api/preview", HTTP_GET, [] { WebPreview_Send(s_srv); });
  s_srv.on("/api/schema", HTTP_GET, handleSchema);
  s_srv.on("/api/validate", HTTP_POST, handleValidate);
  s_srv.on("/api/config", HTTP_GET, handleGetConfig);
  s_srv.on("/api/config", HTTP_POST, handlePostConfig);
  s_srv.on("/api/status", HTTP_GET, handleStatus);
  s_srv.on("/api/screen", HTTP_POST, handleScreen);
  s_srv.on("/api/range", HTTP_POST, handleRange);
  s_srv.on("/api/display", HTTP_POST, handleDisplay);
  s_srv.on("/api/touch", HTTP_POST, handleTouch);
  s_srv.on("/api/buzzer", HTTP_POST, handleBuzzer);
  s_srv.on("/api/scan", HTTP_GET, handleScan);
  s_srv.on("/api/wifi", HTTP_POST, handleWifi);
  s_srv.on("/api/wifilist", HTTP_POST, handleWifiList);
  s_srv.on("/api/geocode", HTTP_GET, [] { WebGeocode_Request(s_srv); });
  s_srv.on("/api/export", HTTP_GET, handleExport);
  s_srv.on("/api/export", HTTP_POST, handleExportPost);
  s_srv.on("/api/import", HTTP_POST, handleImport);
  s_srv.on("/api/password", HTTP_POST, handlePassword);
  s_srv.on("/api/usage-key", HTTP_POST, handleUsageKey);
  s_srv.on("/api/printer-code", HTTP_POST, handlePrinterCode);
  s_srv.on("/api/carto-key", HTTP_POST, handleCartoKey);
  s_srv.on("/api/reboot", HTTP_POST, handleReboot);
  s_srv.on("/api/reset", HTTP_POST, handleReset);
  WebUpdate_Register(s_srv);
  s_srv.onNotFound(handleNotFound);

  s_srv.begin();
  s_running = true;

  if (apMode) {
    s_dns.setErrorReplyCode(DNSReplyCode::NoError);
    s_dns.start(53, "*", WiFi.softAPIP());
    Serial.printf("Web: portal at http://%s/\n", WiFi.softAPIP().toString().c_str());
  } else {
    if (MDNS.begin(WEB_HOSTNAME)) {
      MDNS.addService("http", "tcp", WEB_PORT);
      Serial.printf("Web: http://%s.local/ or http://%s/\n",
                    WEB_HOSTNAME, WiFi.localIP().toString().c_str());
    } else {
      Serial.printf("Web: http://%s/  (mDNS startup failed)\n",
                    WiFi.localIP().toString().c_str());
    }
  }
}

void WebConfig_Loop() {
  if (!s_running) return;
  if (s_apMode) s_dns.processNextRequest();
  s_srv.handleClient();
  WebPreview_Tick();
  WebGeocode_Tick();
  if (s_pendOn && millis() - s_pendAt >= RESTART_DELAY_MS) {
    Serial.println("Settings have been pending for 2 min, restarting");
    applyPending();
  }
}
