// =============================================================================
//  MeteoPlaneRadar
//  Clock, live aircraft radar (adsb.fi), precipitation radar (CHMU or
//  RainViewer) and a weather forecast (Open-Meteo) on a round touchscreen.
// =============================================================================
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1
//           - ESP32-S3R8 (8 MB PSRAM, 16 MB flash)
//           - round 480x480 display, ST7701 controller (RGB interface)
//           - CST820 capacitive touch (I2C)
//           - TCA9554 I/O expander (LCD reset / CS / power control)
//
//  Screens (tap the dots to open the launcher):
//    1) Clock       - time, date, current temperature, seconds ring
//    2) Aircraft    - adsb.fi, tap an aircraft for details and its route
//    3) ISS         - current position and orbital ground track
//    4) Starship    - next launch, live flight data and replays
//    5) Weather     - animated precipitation, CHMU or RainViewer
//    6) Forecast    - now/+3h/+6h, today/tomorrow/after, then the weekdays
//    7) AI Usage    - ChatGPT, Claude or OpenCode Go usage (one provider at a time)
//    8) Printer     - Bambu Lab print progress
//    9) Settings    - always reachable, and shows the web address
//
//  Configuration lives in a browser. The device serves its own settings page
//  permanently at http://meteoplaneradar.local/ once it is on the home network,
//  and a captive portal on its own access point before that. Firmware updates
//  are at /update on the same server.
//
//  Controls:
//    - swipe left/right             = change range, weather frame or aircraft details
//    - swipe up/down                = switch aircraft feeds (aircraft radar), replay speed (Starship)
//    - tap the screen dots          = open the screen launcher
//    - double tap radar map         = reset the range
//    - hold an aircraft             = follow it
//    - hold the center              = quick controls
//    - hold left/right              = previous/next screen
//    - hold BOOT at startup (~3 s)  = factory reset
//
//  Serial log: 115200 Bd over the connector marked "USB" (the ESP32-S3 native
//  USB). The other USB-C connector on the board will not show anything.
//
//  Libraries (Arduino IDE, ESP32 core 3.x):
//    - GFX Library for Arduino (moononournation) - drawing
//    - PNGdec (bitbank2)                          - CHMU frames, RainViewer tiles
//    - ArduinoJson (bblanchon, v7)                - all the JSON
//    - QRCode (ricmoo)                            - QR code (bundled)
//    - WebServer, DNSServer, ESPmDNS, Preferences, Wire, HTTPClient, Update,
//      esp_lcd                                    - part of the ESP32 core
//
//  Neither WiFiManager nor ElegantOTA is used any more - see the note at the
//  top of WiFiPortal.h and the /update section of WebConfig.cpp.
//
//  Data sources (attribution required, personal non-commercial use only):
//    - Aircraft:    adsb.fi, https://adsb.fi
//    - Route:       adsb.lol, https://adsb.lol
//                   (route data by https://github.com/vradarserver/standing-data)
//    - Precip. CZ:  CHMU, https://opendata.chmi.cz
//    - Precip. EU:  RainViewer, https://www.rainviewer.com
//    - Weather:     Open-Meteo, https://open-meteo.com
//    - Location:    ip-api.com
//    - Map:         Natural Earth (public domain), GeoNames (CC BY 4.0)
//    - Clock:       the "Date" header of the responses above. No NTP client.
//
//  Licence: MIT (see LICENSE.txt). Version: Version.h. History: CHANGELOG.md.
// =============================================================================

#include "AAFont.h"
#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <string.h>
#include <time.h>
#include "esp_heap_caps.h"
#include "esp_system.h"

#include "TCA9554.h"
#include "Buzzer.h"
#include "Board.h"
#include "Display_ST7701.h"
#include "Canvas16.h"
#include "Touch.h"
#include "Gestures.h"
#include "Settings.h"
#include "Version.h"
#include "Config.h"
#include "Layout.h"
#include "Status.h"
#include "UI.h"
#include "BambuPrinter.h"
#include "FeedJobs.h"
#include "WiFiPortal.h"
#include "WebConfig.h"
#include "GeoIP.h"
#include "ADSB.h"
#include "RainViewer.h"
#include "ScreenManager.h"
#include "ScreenSettings.h"
#include "Forecast.h"
#include "NightMode.h"
#include "TimeZone.h"
#include "Watchdog.h"
#include "Reboot.h"
#include "Outside.h"
#include "Route.h"
#include "StormWatch.h"
#include "PlaneWatch.h"

// gfx = single off-screen canvas in PSRAM. Everything is drawn here, then
// flush() pushes the whole frame to the panel in one shot -> no flicker.
Arduino_GFX* gfx = nullptr;

static void checkBootReset() {
  pinMode(BOOT_PIN, INPUT_PULLUP);
  if (digitalRead(BOOT_PIN) != LOW) return;
  gfx->fillScreen(C_BLACK);
  UI_TextCentered("Hold to reset...",
                  LCD_HEIGHT / 2, C_WHITE, 2);
  gfx->flush();
  unsigned long start = millis();
  while (digitalRead(BOOT_PIN) == LOW) {
    if (millis() - start >= 3000) {
      UI_TextCentered("Erasing settings",
                      LCD_HEIGHT / 2 + 30, C_RED, 2);
      gfx->flush();
      Settings_ClearAll();
      delay(800);
      Reboot_Now(RebootReason::FactoryReset);
    }
    delay(20);
  }
}

// BOOT while running switches the display off and on. An interrupt catches short
// presses during a long redraw. The contact also bounces on release, so another
// press counts only after the button has been up and quiet for a moment, however
// long it was held.
static constexpr int32_t BOOT_SETTLE_MS = 50;
static volatile bool s_bootArmed = true;
static volatile bool s_bootPressed = false;
static volatile uint32_t s_bootEdge = 0;

static void IRAM_ATTR onBootEdge() {
  s_bootEdge = millis();
  if (s_bootArmed && gpio_get_level((gpio_num_t)BOOT_PIN) == 0) {
    s_bootArmed = false;
    s_bootPressed = true;
  }
}

static void bootButtonTick() {
  if (!s_bootArmed && digitalRead(BOOT_PIN) == HIGH) {
    // Signed: an edge arriving after "now" was read must not look like an old one.
    const uint32_t now = millis();
    if ((int32_t)(now - s_bootEdge) > BOOT_SETTLE_MS) s_bootArmed = true;
  }
  if (!s_bootPressed) return;
  s_bootPressed = false;
  if (NightMode_ScreenOff()) NightMode_Wake(DARK_WAKE_MS);
  else NightMode_SwitchOff();
}

static const char* resetReasonText() {
  if (const char* reason = Reboot_LastRequestedReason()) return reason;
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "power on";
    case ESP_RST_EXT:       return "external reset (button)";
    case ESP_RST_SW:        return "software reset";
    case ESP_RST_PANIC:     return "panic (program exception)";
    case ESP_RST_INT_WDT:   return "interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "task watchdog";
    case ESP_RST_WDT:       return "watchdog";
    case ESP_RST_DEEPSLEEP: return "woke from deep sleep";
    case ESP_RST_BROWNOUT:  return "brownout";
    case ESP_RST_SDIO:      return "SDIO";
    default:                return "unknown";
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("\n=== MeteoPlaneRadar v%s ===\n", FW_VERSION);
  Serial.printf("Reset reason: %s\n", resetReasonText());
  Serial.printf("Free heap: %u B\n", (unsigned)ESP.getFreeHeap());

  Settings_Begin();
  ADSB_ApplySettings();
  TimeZone_Begin();      // compiled-in default; the forecast may correct it
  Layout_SelfTest();         // no-op unless LAYOUT_DEBUG is on

  Wire.begin(I2C_SDA, I2C_SCL, 400000);
  delay(50);
  TCA9554_Init();
  TCA9554_SetPin(EXIO_BUZZER, false);
  delay(10);

  // Which of the two boards is this? Must happen here: it decides the ST7701
  // register sequence and the vertical timing, so it has to be known before
  // ST7701_Init(), and it is answered over I2C, which is up by now.
  Board_Detect();

  Backlight_Init();
  // Backlight stays off for now. The panel powers up with random memory
  // content, so lighting it before the first frame shows a white flash.
  if (!ST7701_Init()) {
    Serial.println("Display initialization failed, restarting in 5 s");
    delay(5000);
    Reboot_Now(RebootReason::DisplayInitialization);
  }

  Canvas16* canvas = new Canvas16(LCD_WIDTH, LCD_HEIGHT);
  // Prefer drawing straight into the panel's second framebuffer (no copy on
  // flush). Fall back to our own buffer if the driver does not expose them.
  uint16_t* fb1 = LCD_FrameBuffer(1);
  if (fb1) {
    canvas->useExternalBuffer(fb1, 1);
    Serial.println("Display: double-buffered rendering");
  } else if (!canvas->begin()) {
    Serial.println("FATAL: canvas alloc failed (check OPI PSRAM)");
    while (true) delay(1000);
  }
  gfx = canvas;
  gfx->setTextWrap(false);
  gfx->fillScreen(C_BLACK);
  gfx->flush();
  NightMode_Apply();          // now there is something to look at

  if (!Touch_Init()) {
    // Not fatal - the screens keep running, they just cannot be operated. Worth
    // knowing about, because from the outside it looks like a frozen board.
    Serial.println("WARNING: touch initialization failed");
  }

  checkBootReset();
  attachInterrupt(digitalPinToInterrupt(BOOT_PIN), onBootEdge, CHANGE);

  // 0.9.2: armed before the network is brought up, not at the end of setup().
  // Connecting, the location lookup and the first downloads all feed it, and
  // a hang in any of them used to leave the board stuck with no way out.
  Watchdog_Begin();

  // Connect with saved credentials or leave the setup access point running.
  WiFi_Begin();
  FeedJobs_Begin();

  // The portal keeps the display until Wi-Fi setup completes.
  ScreenManager_Begin(WiFi_IsAP());

  Serial.println("Setup done");
}

// --- Display watchdog -------------------------------------------------------
// The task watchdog cannot see this failure: the sketch is fine, it is the RGB
// peripheral that stops scanning (black screen, backlight still on, only a
// power cycle helps). So watch the frame counter fed by the VSYNC interrupt.
static void displayWatchdog() {
#if DISPLAY_WD
  static uint32_t lastCount = 0;
  static unsigned long lastMove = 0;
  static bool repaired = false;
  static bool armed = false;

  uint32_t now = LCD_VsyncCount();
  unsigned long ms = millis();
  if (now != lastCount) {           // panel is scanning - all good
    lastCount = now;
    lastMove = ms;
    repaired = false;
    // Arm only once the counter has demonstrably been moving. If a future board
    // never delivered the VSYNC event at all, an always-armed watchdog would
    // reboot a perfectly healthy device every few seconds.
    if (!armed && now > 100) armed = true;
    return;
  }
  if (!armed) return;
  if (lastMove == 0) { lastMove = ms; return; }

  unsigned long stalled = ms - lastMove;
  if (!repaired && stalled >= DISPLAY_WD_DEAD_MS) {
    repaired = true;
    Serial.printf("Display: no frame for %lu ms, attempting recovery\n", stalled);
    TCA9554_Verify();
    TCA9554_SetPin(EXIO_LCD_RST, true);
    NightMode_Apply();                 // 0.9.2: stays off if it is meant to be
  } else if (stalled >= DISPLAY_WD_REBOOT_MS) {
    Serial.printf("Display: recovery failed after %lu ms, restarting\n", stalled);
    Serial.flush();
    Reboot_Now(RebootReason::DisplayRecovery);
  }
#endif
}

void loop() {
  const bool updating = WebConfig_UpdateBusy();
  if (WebConfig_TakeBuzzerTest()) Buzzer_Request(BuzzerSound::Test);
  Buzzer_Tick(updating);

  // A firmware upload owns the machine: writing flash suspends the PSRAM cache
  // from under the RGB DMA, so nothing may draw, and every spare cycle should
  // go to the transfer. The watchdog is fed by the OTA progress callback.
  if (updating) {
    Gestures_Clear();
    WebConfig_Loop();
    delay(1);
    return;
  }

  LCD_Tick();
  bootButtonTick();

  // Touch and feed completions are processed by the drawing task.
  Gestures_Pump();
  FeedJobs_Publish();

  // --- Access point: the portal owns the display ----------------------------
  // Until a network is entered there is no data to put on the screens anyway,
  // and the QR code is the only thing standing between the user and a working
  // device. So nothing below this block may draw, and no gesture may switch
  // away from it. The web server and the WiFi state machine keep running.
  static bool s_apOwnsScreen = false;
  if (WiFi_IsAP()) {
    Gestures_Clear();                   // a stray swipe must not take the QR away
    if (!s_apOwnsScreen) {
      s_apOwnsScreen = true;
      WiFi_DrawApScreen();
    }
    WiFi_Loop();                         // may accept credentials and leave AP mode
    WebConfig_Loop();
    if (WebConfig_WantsRestart()) {
      Serial.println("Settings changed, restarting");
      Serial.flush();
      delay(400);
      Reboot_Now(RebootReason::Settings);
    }
    // No Outside_Tick/Forecast_Tick here - there is no route to the internet and
    // every attempt would just burn the loop on timeouts.
    displayWatchdog();
    NightMode_Tick();
    Settings_Tick();
    Watchdog_Feed();
    delay(5);
    return;
  }
  if (s_apOwnsScreen) {
    // A network was accepted: take the display back and start the cycling clock
    // from now, so the first switch comes a full interval after setup ends.
    s_apOwnsScreen = false;
    ScreenManager_Resume();
  }

  ScreenManager_Input();
  WiFi_Loop();
  WebConfig_Loop();
  if (ADSB_ApplySettings()) ScreenManager_SourceChanged();

  // The user asked to forget the network from the settings screen.
  if (ScreenSettings_WantsWifiReset()) {
    ScreenSettings_ClearWifiReset();
    WiFi_Reset();               // drops to the access point and redraws
    return;
  }

  // Some settings only take effect from a clean start (which screens exist,
  // and where we are). The web handler asks for it; doing it
  // here means the browser has already had its reply.
  if (WebConfig_WantsRestart()) {
    Serial.println("Settings changed, restarting");
    Serial.flush();
    delay(400);
    Reboot_Now(RebootReason::Settings);
  }

  const bool locating = GeoIP_Pending();
  ScreenManager_Tick(locating);

  // Cheap insurance for the display: one I2C read every few seconds that checks
  // the expander still holds LCD reset and the buzzer where we left them.
  static unsigned long lastExio = 0;
  if (millis() - lastExio >= EXPANDER_CHECK_MS) {
    lastExio = millis();
    TCA9554_Verify();
  }

  displayWatchdog();
  if (!locating) {
    Forecast_Tick();    // forecast, sun times and air quality
    Outside_Tick();     // outside temperature and the clock safety net
    StormWatch_Tick();  // newest radar frame near us (only when something wants it)
    BambuPrinter_Tick(); // hands printer settings to its own task
    PlaneWatch_Tick(MPR_CurrentScreen() == SCREEN_PLANES_I);
  }
  NightMode_SetAlert(ScreenManager_AlertActive());   // 0.9.2: may light a dark display
  NightMode_Tick();   // day/night brightness, display off at night
  Route_Tick();       // pending "where is it flying from/to" lookup
  Settings_Tick();    // debounced persist of UI state to NVS
  Watchdog_Feed();
  delay(5);
}
