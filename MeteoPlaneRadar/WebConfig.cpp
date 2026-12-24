// =============================================================================
//  MeteoPlaneRadar
//  The configuration web server. See WebConfig.h.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "WebConfig.h"
#include "WebPage.h"
#include "ScreenPlanes.h"
#include "ISSData.h"
#include "ScreenWeather.h"
#include "Settings.h"
#include "Status.h"
#include "Version.h"
#include "Config.h"
#include "Net.h"
#include "FeedJobs.h"
#include "Forecast.h"
#include "NightMode.h"
#include "UI.h"
#include "Display_ST7701.h"
#include "PlaneIcon.h"
#include "Watchdog.h"
#include "Reboot.h"

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <esp_heap_caps.h>
#include <lwip/sockets.h>
#include <errno.h>
#include "Board.h"
#include <esp_system.h>
#include <math.h>
#include <string.h>
#include "TimeZone.h"

// Defined in the .ino - the screen actually on the display.
extern int  MPR_CurrentScreen();

static WebServer  s_srv(WEB_PORT);
static DNSServer  s_dns;
static bool s_apMode = false;
static bool s_running = false;
static bool s_wantConnect = false;
static bool s_wantRestart = false;

// 0.9.8: settings that need a restart - the location, the radar source and the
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
static volatile bool s_updating = false;

// The snapshot buffer is sized to the most recently requested resolution.
static NetworkClient s_previewClient;
static uint16_t* s_previewFrame = nullptr;
static size_t s_previewBytes = 0;
static size_t s_previewOffset = 0;
static uint32_t s_previewProgressAt = 0;

// Queued remote-control requests - see the note in WebConfig.h.
static int s_reqScreen     = -1;
static int s_reqScreenStep = 0;
static int s_reqRangeStep  = 0;
static bool s_reqBuzzer    = false;

bool WebConfig_UpdateBusy()        { return s_updating; }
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
  serializeJson(doc, out);
  s_srv.send(code, "application/json", out);
}

static bool readBody(JsonDocument& doc) {
  if (!s_srv.hasArg("plain")) return false;
  return deserializeJson(doc, s_srv.arg("plain")) == DeserializationError::Ok;
}

static bool validFeedConfig(JsonObjectConst cfg) {
  JsonVariantConst source = cfg["planeSource"];
  if (!source.isNull() && (!source.is<uint8_t>() || source.as<uint8_t>() > PLANE_SRC_TAR1090)) {
    s_srv.send(400, "application/json", "{\"error\":\"planeSource\"}");
    return false;
  }
  JsonVariantConst url = cfg["tar1090Url"];
  if (!url.isNull() && !Settings_ValidTar1090Url(url.as<const char*>())) {
    s_srv.send(400, "application/json", "{\"error\":\"tar1090Url\"}");
    return false;
  }
  JsonVariantConst quotaUrl = cfg["chatGPTQuotaUrl"];
  if (!quotaUrl.isNull() && !Settings_ValidChatGPTQuotaUrl(quotaUrl.as<const char*>())) {
    s_srv.send(400, "application/json", "{\"error\":\"chatGPTQuotaUrl\"}");
    return false;
  }
  JsonVariantConst trail = cfg["planeTrailMin"];
  if (!trail.isNull() && (!trail.is<uint8_t>() || trail.as<uint8_t>() > PLANE_TRAIL_MAX_MIN)) {
    s_srv.send(400, "application/json", "{\"error\":\"planeTrailMin\"}");
    return false;
  }
  JsonVariantConst poll = cfg["planePollSec"];
  if (!poll.isNull() && (!poll.is<uint8_t>() || poll.as<uint8_t>() > PLANE_POLL_MAX_SEC)) {
    s_srv.send(400, "application/json", "{\"error\":\"planePollSec\"}");
    return false;
  }
  return true;
}

// The screens by the names the page and the JSON use.
static const struct { const char* key; uint8_t idx; } SCR_KEYS[] = {
  { "clock",    SCREEN_CLOCK_I },  { "planes", SCREEN_PLANES_I }, { "meteo", SCREEN_METEO_I },
  { "forecast", SCREEN_FORECAST_I }, { "iss", SCREEN_ISS_I },
  { "chatgpt", SCREEN_CHATGPT_I },
};

// Does anything held back differ from what the device runs with? Ticking a
// box and unticking it again leaves nothing to restart for.
static bool pendDiffers() {
  JsonObjectConst p = s_pend.as<JsonObjectConst>();
  if (!p["lat"].isNull() && fabs(p["lat"].as<double>() - Settings_Lat()) > 1e-6) return true;
  if (!p["lon"].isNull() && fabs(p["lon"].as<double>() - Settings_Lon()) > 1e-6) return true;
  JsonObjectConst scr = p["screens"];
  if (!scr.isNull())
    for (auto& m : SCR_KEYS) {
      JsonVariantConst v = scr[m.key];
      if (!v.isNull() && v.as<bool>() != Settings_ScreenEnabled(m.idx)) return true;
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

// Every destructive endpoint goes through here. When no password is set this
// waves everything through - that is the documented default, and the device
// only listens on the home LAN.
static bool authed(JsonDocument& body) {
  const char* pw = body["password"] | "";
  if (Settings_CheckAdminPassword(pw)) return true;
  s_srv.send(403, "application/json", "{\"error\":\"password\"}");
  return false;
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

// Average each block in RGB565 to preserve thin lines and small text.
template<int Factor>
static void downsamplePreview(const uint16_t* frame, uint16_t* out) {
  constexpr int ow = LCD_WIDTH / Factor, oh = LCD_HEIGHT / Factor;
  constexpr unsigned samples = Factor * Factor;
  for (int oy = 0; oy < oh; ++oy) {
    for (int ox = 0; ox < ow; ++ox) {
      unsigned red = 0, green = 0, blue = 0;
      for (int dy = 0; dy < Factor; ++dy) {
        const uint16_t* row = frame + (size_t)(oy * Factor + dy) * LCD_WIDTH;
        for (int dx = 0; dx < Factor; ++dx) {
          const uint16_t p = row[ox * Factor + dx];
          red += p >> 11;
          green += (p >> 5) & 63;
          blue += p & 31;
        }
      }
      *out++ = (((red + samples / 2) / samples) << 11) |
               (((green + samples / 2) / samples) << 5) |
                ((blue + samples / 2) / samples);
    }
  }
}

static void handlePreview() {
  s_srv.sendHeader("Cache-Control", "no-store");
  const uint16_t* frame = LCD_DisplayedFrame();
  if (s_updating || !frame) {
    s_srv.send(503, "text/plain", "Preview unavailable");
    return;
  }
  if (NightMode_ScreenOff()) {
    s_srv.send(204);
    return;
  }

  // Stop the previous stream before changing or overwriting its buffer.
  if (s_previewClient.fd() >= 0) s_previewClient.stop();

  const int f = s_srv.arg("f").toInt();
  const int factor = f == 1 || f == 2 || f == 4 ? f : 2;
  const size_t bytes = (size_t)(LCD_WIDTH / factor) * (LCD_HEIGHT / factor) * sizeof(uint16_t);
  if (bytes != s_previewBytes) {
    // The old pixels will be discarded, so release them before allocating.
    heap_caps_free(s_previewFrame);
    s_previewFrame = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_previewBytes = s_previewFrame ? bytes : 0;
  }
  if (!s_previewFrame) {
    s_srv.send(503, "text/plain", "Preview unavailable");
    return;
  }

  // Capture on the drawing loop so it cannot swap buffers halfway through.
  if (factor == 1) memcpy(s_previewFrame, frame, bytes);
  else if (factor == 4) downsamplePreview<4>(frame, s_previewFrame);
  else downsamplePreview<2>(frame, s_previewFrame);

  // Keep the shared socket alive after WebServer releases its copy. Send the
  // snapshot a chunk at a time from the loop, using nonblocking socket writes.
  s_srv.setContentLength(s_previewBytes);
  s_srv.send(200, "application/octet-stream");
  s_previewClient = s_srv.client();
  s_previewOffset = 0;
  s_previewProgressAt = millis();
}

static void sendPreviewChunk() {
  const int fd = s_previewClient.fd();
  if (fd < 0) return;
  if (s_updating || millis() - s_previewProgressAt >= 3000) {
    s_previewClient.stop();
    return;
  }
  const auto* bytes = reinterpret_cast<const uint8_t*>(s_previewFrame);
  const size_t count = min(s_previewBytes - s_previewOffset, size_t{8192});
  const int written = ::send(fd, bytes + s_previewOffset, count, MSG_DONTWAIT);
  if (written > 0) {
    s_previewOffset += written;
    s_previewProgressAt = millis();
    if (s_previewOffset == s_previewBytes) s_previewClient.stop();
  } else if (written == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
    s_previewClient.stop();
  }
}

static void handleGetConfig() {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  Settings_ToJson(o);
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
  if (!validFeedConfig(doc.as<JsonObjectConst>())) return;

  // 0.8.6: the admin password is NOT changed here any more - see
  // handlePassword(). A "newPassword" or "password" key in the body is ignored.

  // 0.9.8: the restart-bound keys are taken out and held back (see s_pend).
  JsonObject in = doc.as<JsonObject>();
  bool held = false;
  for (const char* k : { "lat", "lon" }) {
    if (!in[k].isNull()) { s_pend[k] = in[k]; in.remove(k); held = true; }
  }
  JsonObjectConst screens = in["screens"];
  if (!screens.isNull()) {
    JsonObject ps = s_pend["screens"].is<JsonObject>() ? s_pend["screens"].as<JsonObject>()
                                                      : s_pend["screens"].to<JsonObject>();
    for (const auto& screen : SCR_KEYS) {
      JsonVariantConst enabled = screens[screen.key];
      if (!enabled.isNull()) { ps[screen.key] = enabled; held = true; }
    }
    in.remove("screens");
  }
  if (held) {
    s_pendOn = pendDiffers();
    if (s_pendOn) s_pendAt = millis();
    else          s_pend.clear();
  }

  Settings_FromJson(doc.as<JsonObjectConst>());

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

// Beep the buzzer for one second, as a test. The request is queued like every
// other remote-control action; loop() drives the actual pulse, because the
// handler must not sit and wait (and must not touch the I2C bus on its own).
static void handleBuzzer() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  s_reqBuzzer = true;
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
  char rb[24] = "";
  if      (scr == SCREEN_PLANES_I) ScreenPlanes_RangeText(rb, sizeof(rb));
  else if (scr == SCREEN_METEO_I)  ScreenWeather_RangeText(rb, sizeof(rb));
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

static FeedJob s_geocodeJob;
static NetworkClient s_geocodeClient;
static char s_geocodeUrl[220];
static String s_geocodeBody, s_geocodeResponse;
static bool s_geocodeOk;
static size_t s_geocodeOffset;
static unsigned long s_geocodeSentAt;

static bool fetchGeocode() {
  s_geocodeBody = "";
  String body;
  if (!Net_GetString(s_geocodeUrl, body, "GEOKOD")) return false;

  JsonDocument filter;
  JsonObject f = filter["results"].add<JsonObject>();
  f["name"] = true; f["latitude"] = true; f["longitude"] = true; f["country"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
    return false;
  }

  JsonDocument out;
  JsonArray arr = out.to<JsonArray>();
  for (JsonObjectConst r : doc["results"].as<JsonArrayConst>()) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = r["name"];
    o["country"] = r["country"];
    o["lat"] = r["latitude"];
    o["lon"] = r["longitude"];
  }
  return serializeJson(out, s_geocodeBody) > 0;
}

static void publishGeocode() {
  if (s_geocodeClient.fd() < 0) { s_geocodeBody = String(); return; }
  const char* body = s_geocodeOk ? s_geocodeBody.c_str() : "[]";
  char header[144];
  snprintf(header, sizeof(header),
           "HTTP/1.1 %s\r\nContent-Type: application/json\r\n"
           "Content-Length: %u\r\nConnection: close\r\n\r\n",
           s_geocodeOk ? "200 OK" : "502 Bad Gateway", (unsigned)strlen(body));
  s_geocodeResponse = header;
  s_geocodeResponse += body;
  s_geocodeBody = String();
  s_geocodeOffset = 0;
  s_geocodeSentAt = millis();
}

static void sendGeocode() {
  const int fd = s_geocodeClient.fd();
  if (fd < 0 || !s_geocodeResponse.length()) return;
  const int written = ::send(fd, s_geocodeResponse.c_str() + s_geocodeOffset,
                             s_geocodeResponse.length() - s_geocodeOffset, MSG_DONTWAIT);
  if (written > 0) {
    s_geocodeOffset += written;
    s_geocodeSentAt = millis();
    if (s_geocodeOffset < s_geocodeResponse.length()) return;
  } else if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) &&
             millis() - s_geocodeSentAt < 3000) {
    return;
  }
  s_geocodeClient.stop();
  s_geocodeResponse = String();
}

// Town name -> coordinates, so nobody has to look up their latitude by hand.
// Proxied through the device because the page is served from the device and a
// browser would refuse the cross-origin call.
static void handleGeocode() {
  String q = s_srv.arg("q");
  if (q.length() == 0) { s_srv.send(400, "application/json", "[]"); return; }

  if (s_geocodeJob.busy() || s_geocodeClient.fd() >= 0) {
    s_srv.send(503, "application/json", "[]");
    return;
  }
  String enc;
  for (size_t i = 0; i < q.length(); i++) {
    char ch = q[i];
    if (isalnum((unsigned char)ch)) enc += ch;
    else { char b[4]; snprintf(b, sizeof(b), "%%%02X", (unsigned char)ch); enc += b; }
  }

  snprintf(s_geocodeUrl, sizeof(s_geocodeUrl), "%s?name=%s&count=8&language=en&format=json",
           GEOCODE_URL, enc.c_str());

  if (!s_geocodeJob.submit([] { s_geocodeOk = fetchGeocode(); }, publishGeocode)) {
    s_srv.send(503, "application/json", "[]");
    return;
  }
  // Retain the socket while WebServer goes back to servicing other clients.
  s_geocodeClient = s_srv.client();
}

static void handleExport() {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  Settings_ToJson(o);
  o["version"] = FW_VERSION;
  // Never in it: the WiFi passwords and the admin password. A backup file ends
  // up in a download folder, in an email, in a support ticket.
  String out;
  serializeJsonPretty(doc, out);
  s_srv.sendHeader("Cache-Control", "no-store");
  s_srv.sendHeader("Content-Disposition", "attachment; filename=meteoplaneradar.json");
  s_srv.send(200, "application/json", out);
}
static void handleExportPost() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  if (!authed(doc)) return;
  handleExport();
}

static void handleImport() {
  JsonDocument doc;
  if (!readBody(doc)) { s_srv.send(400, "application/json", "{\"error\":\"json\"}"); return; }
  if (!authed(doc)) return;
  JsonObjectConst cfg = doc["config"];
  if (cfg.isNull()) { s_srv.send(400, "application/json", "{\"error\":\"config\"}"); return; }
  if (!validFeedConfig(cfg)) return;
  Settings_FromJson(cfg);
  NightMode_Apply();
  s_pend.clear(); s_pendOn = false;      // the import is the newer word
  s_wantRestart = true;
  JsonDocument res; res["ok"] = true;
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
  if (!authed(doc)) return;                     // sends 403 and explains itself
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
  s_srv.send(200, "application/json", "{\"ok\":true}");
  delay(200);
  Reboot_Now(reason);
}

static void handleReset() {
  JsonDocument doc;
  readBody(doc);
  if (!authed(doc)) return;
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

// --- OTA callbacks ----------------------------------------------------------
// The RGB panel streams its framebuffer out of PSRAM continuously, and writing
// flash suspends the cache from under it - the picture tears and jumps. Nothing
// the drawing code can do about it, so the backlight goes off for the duration
// and the browser shows the real progress bar.
static void otaStart() {
  FeedJobs_Pause(true);
  s_updating = true;
  gfx->fillScreen(C_BLACK);
  UI_TextCentered("Updating firmware...",
                  LCD_HEIGHT / 2 - 10, C_WHITE, 2);
  UI_TextCentered("Do not disconnect power",
                  LCD_HEIGHT / 2 + 20, C_GRAY, 1);
  gfx->flush();
  delay(700);
  Set_Backlight(0);
}

static void otaEnd(bool ok) {
  Set_Backlight(Settings_Backlight());
  gfx->fillScreen(C_BLACK);
  UI_TextCentered(ok ? "Done, restarting..."
                     : "Update failed",
                  LCD_HEIGHT / 2, ok ? C_GREEN : C_RED, 2);
  gfx->flush();
  s_updating = false;
  if (!ok) FeedJobs_Pause(false);
}

// --- Firmware update --------------------------------------------------------
// This replaces the ElegantOTA library. That library is AGPL-3.0, which would
// have made every binary built from this project AGPL too; the Update class
// ships with the ESP32 core and the web server was already here, so the page
// below was the only piece actually missing.

static bool   s_updOk = false;
static String s_updErr;          // empty = no failure yet

// HTTP Basic, and only when a password is set - the open default is documented
// in Settings.h and in the README.
static bool updateAuthed() {
  if (!Settings_HasAdminPassword()) return true;
  return s_srv.authenticate(WEB_ADMIN_USER, Settings_AdminPassword());
}

static const char UPDATE_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Firmware update</title><style>
body{background:#111;color:#eee;font:16px system-ui,sans-serif;margin:0;padding:24px;
 max-width:520px;margin-inline:auto}
h1{font-size:20px;margin:0 0 4px}
p{color:#aaa;line-height:1.5}
input[type=file]{width:100%;padding:12px;background:#1c1c1c;border:1px solid #333;
 border-radius:8px;color:#eee;box-sizing:border-box}
button{width:100%;padding:14px;margin-top:12px;font-size:16px;border:0;border-radius:8px;
 background:#2d7;color:#000;font-weight:600;cursor:pointer}
button:disabled{background:#444;color:#888;cursor:default}
progress{width:100%;height:10px;margin-top:16px}
#s{margin-top:10px;min-height:1.4em;font-weight:600}
a{color:#5bf}
</style></head><body>
<h1>Firmware update</h1>
<p>Pick the <b>.ino.bin</b> file. The display goes dark while the firmware is written and lights up again when the update finishes.</p>
<input type="file" id="f" accept=".bin">
<button id="b">Upload</button>
<progress id="p" value="0" max="100"></progress>
<div id="s"></div>
<p><a href="/">Back to settings</a></p>
<script>
var f=document.getElementById('f'),b=document.getElementById('b'),
    p=document.getElementById('p'),s=document.getElementById('s');
b.onclick=function(){
 if(!f.files.length){s.textContent='Pick a file first.';return;}
 var fd=new FormData();fd.append('update',f.files[0]);
 var x=new XMLHttpRequest();x.open('POST','/update');
 x.upload.onprogress=function(e){if(e.lengthComputable){
   var v=Math.round(e.loaded/e.total*100);p.value=v;s.textContent=v+' %';}};
 x.onload=function(){b.disabled=false;f.disabled=false;
   if(x.status==200){p.value=100;s.textContent='Done. The device is restarting.';}
   else{s.textContent='Update failed: '+(x.responseText||x.status);}};
 x.onerror=function(){b.disabled=false;f.disabled=false;s.textContent='Update failed';};
 b.disabled=true;f.disabled=true;s.textContent='0 %';
 x.send(fd);};
</script></body></html>)rawliteral";

static void handleUpdatePage() {
  if (!updateAuthed()) { s_srv.requestAuthentication(); return; }
  s_srv.sendHeader("Cache-Control", "no-store");
  s_srv.send_P(200, "text/html; charset=utf-8", UPDATE_HTML);
}

// Called repeatedly by WebServer as the body arrives. The whole transfer runs
// inside one handleClient(), so nothing else can be drawing meanwhile - but the
// watchdog still has to be fed by hand.
static void handleUpdateUpload() {
  HTTPUpload& up = s_srv.upload();

  switch (up.status) {
    case UPLOAD_FILE_START:
      s_updOk = false;
      s_updErr = "";
      if (!updateAuthed()) { s_updErr = "auth"; return; }
      Serial.printf("OTA: %s\n", up.filename.c_str());
      otaStart();
      // The browser does not announce the image size up front, so let Update
      // take the whole free OTA slot.
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        s_updErr = Update.errorString();
        otaEnd(false);
      }
      break;

    case UPLOAD_FILE_WRITE:
      if (s_updErr.length()) return;              // already failed, drain the body
      if (Update.write(up.buf, up.currentSize) != up.currentSize) {
        s_updErr = Update.errorString();
        Update.abort();
        otaEnd(false);
        return;
      }
      Watchdog_Feed();
      break;

    case UPLOAD_FILE_END:
      if (s_updErr.length()) return;
      if (Update.end(true)) {
        s_updOk = true;
        Serial.printf("OTA: complete, %u B\n", (unsigned)up.totalSize);
        otaEnd(true);
      } else {
        s_updErr = Update.errorString();
        otaEnd(false);
      }
      break;

    case UPLOAD_FILE_ABORTED:
      if (s_updErr == "auth") return;             // never started, keep the 401
      if (Update.isRunning()) Update.abort();
      if (s_updating) otaEnd(false);              // only if the screen was taken over
      s_updErr = "aborted";
      break;
  }
}

// Runs once the body has been consumed, so this is where the verdict is sent.
static void handleUpdateDone() {
  if (s_updErr == "auth") { s_updErr = ""; s_srv.requestAuthentication(); return; }
  s_srv.sendHeader("Connection", "close");
  if (s_updOk) {
    s_srv.send(200, "text/plain", "OK");
    delay(400);
    Reboot_Now(RebootReason::FirmwareUpdate);
    return;
  }
  s_srv.send(500, "text/plain", s_updErr.length() ? s_updErr : String("update failed"));
  s_updErr = "";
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
  s_srv.on("/api/preview", HTTP_GET, handlePreview);
  s_srv.on("/api/config", HTTP_GET, handleGetConfig);
  s_srv.on("/api/config", HTTP_POST, handlePostConfig);
  s_srv.on("/api/status", HTTP_GET, handleStatus);
  s_srv.on("/api/screen", HTTP_POST, handleScreen);
  s_srv.on("/api/range", HTTP_POST, handleRange);
  s_srv.on("/api/buzzer", HTTP_POST, handleBuzzer);
  s_srv.on("/api/scan", HTTP_GET, handleScan);
  s_srv.on("/api/wifi", HTTP_POST, handleWifi);
  s_srv.on("/api/wifilist", HTTP_POST, handleWifiList);
  s_srv.on("/api/geocode", HTTP_GET, handleGeocode);
  s_srv.on("/api/export", HTTP_GET, handleExport);
  s_srv.on("/api/export", HTTP_POST, handleExportPost);
  s_srv.on("/api/import", HTTP_POST, handleImport);
  s_srv.on("/api/password", HTTP_POST, handlePassword);
  s_srv.on("/api/reboot", HTTP_POST, handleReboot);
  s_srv.on("/api/reset", HTTP_POST, handleReset);
  // The update page authenticates with HTTP Basic when a password is set. See
  // the note in Settings.h about why the password is stored in the clear.
  s_srv.on("/update", HTTP_GET, handleUpdatePage);
  s_srv.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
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
  sendPreviewChunk();
  sendGeocode();
  if (s_pendOn && millis() - s_pendAt >= RESTART_DELAY_MS) {
    Serial.println("Settings have been pending for 2 min, restarting");
    applyPending();
  }
}
