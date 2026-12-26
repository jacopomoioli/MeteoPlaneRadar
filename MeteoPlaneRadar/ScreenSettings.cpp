// =============================================================================
//  MeteoPlaneRadar
//  Screen: settings (brightness, web address, buzzer alerts).
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "AAFont.h"
#include "ScreenSettings.h"
#include "Settings.h"
#include "SettingsSpeakerIcons.h"
#include "WiFiPortal.h"
#include "NightMode.h"
#include "Layout.h"
#include "Lang.h"
#include "UI.h"
#include "Display_ST7701.h"
#include "Config.h"
#include "Version.h"

#include <WiFi.h>

// Rows down the middle of the circle. The self-test in Layout.cpp checks the
// shared bands; these are local to this screen and are spaced so that nothing
// can touch its neighbour even with the widest typeface.
#define ROW_BRIGHT   96     // brightness label     (size 2, 16 px)
#define SL_Y        118     // slider               (24 px)
#define ROW_WIFI    156     // SSID                 (size 2)
#define ROW_IP      178     // IP address           (size 2)
#define ROW_WEB     202     // where to find the web UI (size 1)

#define SL_X  90
#define SL_W  300
#define SL_H  24
#define SL_KNOB_R  15

#define BTN_X   90
#define BTN_W   300
#define BTN_H    36
#define FORGET_WIFI_Y  372

static constexpr int kBuzzerButtonSize = 100;
static constexpr int kBuzzerButtonGap = 8;

static bool s_wantsWifiReset = false;

static const struct BuzzerButton {
  const char* title;
  const char* detail;
  const char* lastWord;
  bool (*get)();
  void (*set)(bool);
} s_buzzerButtons[] = {
  {"AI Usage", "5h", "Exhaust", Settings_BuzzerQuotaEmpty, Settings_SetBuzzerQuotaEmpty},
  {"AI Usage", "5h", "Reset", Settings_BuzzerQuotaReset, Settings_SetBuzzerQuotaReset},
  {"Emergency", "Squawk", "Buzzer", Settings_BuzzerSquawk, Settings_SetBuzzerSquawk},
};

static constexpr int kBuzzerButtonCount = sizeof(s_buzzerButtons) / sizeof(s_buzzerButtons[0]);

static int buzzerButtonX(int index) {
  constexpr int rowWidth = kBuzzerButtonCount * kBuzzerButtonSize
                         + (kBuzzerButtonCount - 1) * kBuzzerButtonGap;
  return (LCD_WIDTH - rowWidth) / 2 + index * (kBuzzerButtonSize + kBuzzerButtonGap);
}

static int buzzerRowY(bool connected, bool accessPoint) {
  // Measure from the bottom of the slider knob, which extends below the track.
  constexpr int gap = ROW_WIFI - (SL_Y + SL_H / 2 + SL_KNOB_R + 1);
  if (!connected && accessPoint) return ROW_WEB + LY_CHAR_H(1) + gap;
  return ROW_IP + LY_CHAR_H(2) + gap;
}

bool ScreenSettings_WantsWifiReset() { return s_wantsWifiReset; }
void ScreenSettings_ClearWifiReset() { s_wantsWifiReset = false; }

void ScreenSettings_Enter() {}
bool ScreenSettings_Tick() { return false; }

bool ScreenSettings_HandleTap(int x, int y) {
  // Brightness slider (generous touch zone around the track). It sets whichever
  // level is currently in force, so adjusting it at night sets the night one -
  // which is what you meant if you are adjusting it at night.
  if (y >= SL_Y - 25 && y <= SL_Y + SL_H + 25 && x >= SL_X - 10 && x <= SL_X + SL_W + 10) {
    int pct = (x - SL_X) * 100 / SL_W;
    if (pct < 10) pct = 10;
    if (pct > 100) pct = 100;
    Settings_SetBacklight((uint8_t)pct);
    Set_Backlight((uint8_t)pct);
    return true;
  }

  const int buzzerY = buzzerRowY(WiFi_IsConnected(), WiFi_IsAP());
  if (y >= buzzerY && y < buzzerY + kBuzzerButtonSize) {
    for (int i = 0; i < kBuzzerButtonCount; ++i) {
      const int buttonX = buzzerButtonX(i);
      if (x >= buttonX && x < buttonX + kBuzzerButtonSize) {
        const auto& button = s_buzzerButtons[i];
        button.set(!button.get());
        return true;
      }
    }
  }
  if (x < BTN_X || x > BTN_X + BTN_W) return false;

  if (y >= FORGET_WIFI_Y && y <= FORGET_WIFI_Y + BTN_H) {
    s_wantsWifiReset = true;
    return true;
  }
  return false;
}

void ScreenSettings_Draw() {
  gfx->fillScreen(C_BLACK);
  Layout_Begin();
  Layout_ReserveBand(LY_DOTS - 6, 12);

  UI_TextCentered(T(S_SETTINGS), 40, C_WHITE, 3);
  { char v[28]; snprintf(v, sizeof(v), "firmware v%s", FW_VERSION);
    UI_TextCentered(v, 68, C_GRAY, 1); }

  // --- Brightness ---
  gfx->setTextSize(2); gfx->setTextColor(C_GRAY);
  gfx->setCursor(SL_X, ROW_BRIGHT);
  gfx->print(T(S_BRIGHTNESS));
  // Say which of the two levels is being edited - otherwise changing it at dusk
  // looks like it did not stick, when in fact the other level was changed.
  if (Settings_NightAuto() || Settings_IsNight()) {
    gfx->setTextSize(1);
    // Measure the label using the active typeface.
    gfx->setCursor(SL_X + Layout_TextW(T(S_BRIGHTNESS), 2) + 8, ROW_BRIGHT + 6);
    gfx->print(Settings_IsNight() ? "(night)" : "(day)");
  }
  uint8_t bl = Settings_Backlight();
  char blbuf[8]; snprintf(blbuf, sizeof(blbuf), "%d%%", bl);
  gfx->setTextSize(2); gfx->setTextColor(C_WHITE);
  gfx->setCursor(SL_X + SL_W - Layout_TextW(blbuf, 2), ROW_BRIGHT);
  gfx->print(blbuf);

  gfx->fillRoundRect(SL_X, SL_Y, SL_W, SL_H, SL_H / 2, C_DKGRAY);
  int fillW = SL_W * bl / 100;
  gfx->fillRoundRect(SL_X, SL_Y, fillW, SL_H, SL_H / 2, C_CYAN);
  gfx->fillCircle(SL_X + fillW, SL_Y + SL_H / 2, SL_KNOB_R, C_WHITE);

  // --- WiFi + where to configure it ---
  const bool connected = WiFi_IsConnected();
  const bool accessPoint = WiFi_IsAP();
  gfx->setTextSize(2); gfx->setTextColor(C_GRAY);
  gfx->setCursor(SL_X, ROW_WIFI); gfx->print("WiFi: ");
  if (connected) {
    gfx->setTextColor(C_GREEN);
    gfx->print(WiFi_SSID());
    gfx->setTextColor(C_WHITE);
    gfx->setCursor(SL_X, ROW_IP); gfx->print(WiFi_IP());
  } else if (accessPoint) {
    gfx->setTextColor(C_YELLOW);
    gfx->print(AP_SSID);
    gfx->setTextSize(1); gfx->setTextColor(C_CYAN);
    gfx->setCursor(SL_X, ROW_WEB); gfx->print(PORTAL_IP);
  } else {
    gfx->setTextColor(C_YELLOW);
    gfx->print(T(S_NOT_CONNECTED));
  }

  // --- Buzzer buttons ---
  const int buzzerY = buzzerRowY(connected, accessPoint);
  constexpr int iconTop = 3;
  constexpr int captionTop = iconTop + kBuzzerSpeakerIconSize;
  constexpr uint8_t captionSize = 2;
  constexpr int lineHeight = LY_CHAR_H(captionSize);
  for (int i = 0; i < kBuzzerButtonCount; ++i) {
    const auto& button = s_buzzerButtons[i];
    const bool enabled = button.get();
    const int x = buzzerButtonX(i);
    const uint16_t foreground = enabled ? C_WHITE : C_GRAY;
    gfx->fillRoundRect(x, buzzerY, kBuzzerButtonSize, kBuzzerButtonSize, 12,
                       enabled ? C_CYAN : C_DKGRAY);
    gfx->drawBitmap(x + (kBuzzerButtonSize - kBuzzerSpeakerIconSize) / 2, buzzerY + iconTop,
                    enabled ? kBuzzerVolumeUp : kBuzzerVolumeOff,
                    kBuzzerSpeakerIconSize, kBuzzerSpeakerIconSize, foreground);

    // Keep the detail at size 2 and wrap it. Only shrink an unbreakable
    // title when the active typeface makes it too wide.
    constexpr int captionWidth = kBuzzerButtonSize - 4;
    const uint8_t titleSize = Layout_TextW(button.title, captionSize) > captionWidth
                            ? 1 : captionSize;
    char detail[24];
    snprintf(detail, sizeof(detail), "%s %s", button.detail, button.lastWord);
    const bool wrap = Layout_TextW(detail, captionSize) > captionWidth;
    const int lineCount = wrap ? 3 : 2;
    const int lineY = buzzerY + captionTop
                    + (kBuzzerButtonSize - captionTop - lineCount * lineHeight) / 2;
    UI_TextCenteredIn(button.title, x, kBuzzerButtonSize,
                      lineY + (lineHeight - LY_CHAR_H(titleSize)) / 2, foreground, titleSize);
    UI_TextCenteredIn(wrap ? button.detail : detail, x, kBuzzerButtonSize,
                      lineY + lineHeight, foreground, captionSize);
    if (wrap) {
      UI_TextCenteredIn(button.lastWord, x, kBuzzerButtonSize,
                        lineY + 2 * lineHeight, foreground, captionSize);
    }
  }

  // --- Buttons ---
  gfx->fillRoundRect(BTN_X, FORGET_WIFI_Y, BTN_W, BTN_H, 12, C_ORANGE);
  UI_TextCentered("Forget WiFi", FORGET_WIFI_Y + BTN_H / 2 - 8, C_BLACK, 2);
}
