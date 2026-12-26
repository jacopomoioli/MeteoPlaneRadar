// =============================================================================
//  MeteoPlaneRadar
//  Firmware update page and upload lifecycle.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "WebUpdate.h"
#include "WebAuth.h"
#include "WebUpdatePage.h"
#include "WebConfig.h"
#include "Settings.h"
#include "Config.h"
#include "Display_ST7701.h"
#include "FeedJobs.h"
#include "UI.h"
#include "Watchdog.h"
#include "Reboot.h"
#include <Update.h>

static volatile bool s_updating = false;
bool WebConfig_UpdateBusy()        { return s_updating; }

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

static void handleUpdatePage(WebServer& s_srv) {
  if (!WebAuth_Update(s_srv)) { s_srv.requestAuthentication(); return; }
  s_srv.sendHeader("Cache-Control", "no-store");
  s_srv.send_P(200, "text/html; charset=utf-8", UPDATE_HTML);
}

// Called repeatedly by WebServer as the body arrives. The whole transfer runs
// inside one handleClient(), so nothing else can be drawing meanwhile - but the
// watchdog still has to be fed by hand.
static void handleUpdateUpload(WebServer& s_srv) {
  HTTPUpload& up = s_srv.upload();

  switch (up.status) {
    case UPLOAD_FILE_START:
      s_updOk = false;
      s_updErr = "";
      if (!WebAuth_Update(s_srv)) { s_updErr = "auth"; return; }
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
static void handleUpdateDone(WebServer& s_srv) {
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

void WebUpdate_Register(WebServer& server) {
  server.on("/update", HTTP_GET, [&server] { handleUpdatePage(server); });
  server.on("/update", HTTP_POST, [&server] { handleUpdateDone(server); },
            [&server] { handleUpdateUpload(server); });
}
