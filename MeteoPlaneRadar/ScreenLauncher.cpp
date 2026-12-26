#include "ScreenLauncher.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Layout.h"
#include "NightMode.h"
#include "ScreenRegistry.h"
#include "Settings.h"
#include "UI.h"

static constexpr int CENTER_X = LCD_WIDTH / 2;
static constexpr int CENTER_Y = LCD_HEIGHT / 2;
static constexpr int ORBIT_R = 150;
static constexpr int TILE_R = 54;
static constexpr int CLOSE_R = 42;
static constexpr int SLIDER_X = CENTER_X - 115;
static constexpr int SLIDER_W = 230;
static constexpr int SLIDER_Y = CENTER_Y - 10;

struct Tile {
  int id, x, y;
};
static LauncherPanel s_panel = LauncherPanel::None;
static Tile s_tiles[SCREEN_N];
static int s_tileCount = 0;

bool ScreenLauncher_Open() { return s_panel != LauncherPanel::None; }
void ScreenLauncher_Show(LauncherPanel panel) { s_panel = panel; }

static bool inCircle(int x, int y, int cx, int cy, int r) {
  const int dx = x - cx;
  const int dy = y - cy;
  return dx * dx + dy * dy <= r * r;
}

static void tileLabel(const char* label, int x, int y, uint16_t color) {
  constexpr int w = 2 * TILE_R;
  // The long weather label is the only multi-word screen name.
  const char* space = strchr(label, ' ');
  if (space) {
    char first[16];
    snprintf(first, sizeof(first), "%.*s", (int)(space - label), label);
    UI_TextCenteredIn(first, x - TILE_R, w, y - 17, color, 2);
    UI_TextCenteredIn(space + 1, x - TILE_R, w, y + 1, color, 2);
  } else {
    UI_TextCenteredIn(label, x - TILE_R, w, y - 8, color, 2);
  }
}

static void drawScreens(const int* visible, int count, int active) {
  s_tileCount = count;
  gfx->drawCircle(CENTER_X, CENTER_Y, ORBIT_R, C_DKGRAY);
  for (int i = 0; i < count; ++i) {
    const float angle = 6.2831853f * i / count;
    const int x = CENTER_X + (int)lroundf(ORBIT_R * sinf(angle));
    const int y = CENTER_Y - (int)lroundf(ORBIT_R * cosf(angle));
    const bool selected = visible[i] == active;
    s_tiles[i] = {visible[i], x, y};
    gfx->fillCircle(x, y, TILE_R, C_DKGRAY);
    gfx->drawCircle(x, y, TILE_R, selected ? C_CYAN : C_GRAY);
    tileLabel(ScreenById(visible[i])->name, x, y, selected ? C_CYAN : C_WHITE);
  }
  gfx->drawCircle(CENTER_X, CENTER_Y, CLOSE_R, C_GRAY);
  tileLabel("Close", CENTER_X, CENTER_Y, C_WHITE);
}

struct QuickButton {
  int x, y, width, height;
};
static constexpr QuickButton DAY_NIGHT_BUTTON{CENTER_X - 115, CENTER_Y + 18, 230, 46};
static constexpr QuickButton SCREENS_BUTTON{CENTER_X - 116, CENTER_Y + 76, 110, 46};
static constexpr QuickButton CLOSE_BUTTON{CENTER_X + 6, CENTER_Y + 76, 110, 46};

static void drawButton(const QuickButton& button, const char* text, bool enabled = true) {
  gfx->fillRoundRect(button.x, button.y, button.width, button.height, 9, C_DKGRAY);
  UI_TextCenteredIn(text, button.x, button.width, button.y + button.height / 2 - 8,
                    enabled ? C_WHITE : C_GRAY, 2);
}

static void drawQuick() {
  UI_TextCentered("Quick controls", CENTER_Y - 105, C_CYAN, 3);
  char text[24];
  const uint8_t brightness = Settings_Backlight();
  snprintf(text, sizeof(text), "Brightness: %u%%", (unsigned)brightness);
  UI_TextCentered(text, CENTER_Y - 48, C_WHITE, 2);
  gfx->fillRoundRect(SLIDER_X, SLIDER_Y - 3, SLIDER_W, 7, 3, C_GRAY);
  gfx->fillCircle(SLIDER_X + (SLIDER_W - 1) * brightness / 100, SLIDER_Y, 9, C_CYAN);
  const bool automatic = Settings_NightAuto();
  drawButton(DAY_NIGHT_BUTTON, automatic ? "Day/night: auto" :
             (Settings_IsNight() ? "Switch to day" : "Switch to night"), !automatic);
  drawButton(SCREENS_BUTTON, "Screens");
  drawButton(CLOSE_BUTTON, "Close");
}

void ScreenLauncher_Draw(const int* visible, int count, int active) {
  gfx->fillScreen(C_BLACK);
  Layout_Begin();
  if (s_panel == LauncherPanel::Screens) drawScreens(visible, count, active);
  else if (s_panel == LauncherPanel::Quick) drawQuick();
}

static bool hit(const QuickButton& button, int x, int y) {
  return x >= button.x && x < button.x + button.width &&
         y >= button.y && y < button.y + button.height;
}

int ScreenLauncher_Tap(int x, int y) {
  if (s_panel == LauncherPanel::Screens) {
    for (int i = 0; i < s_tileCount; ++i) {
      const auto& tile = s_tiles[i];
      if (inCircle(x, y, tile.x, tile.y, TILE_R)) {
        s_panel = LauncherPanel::None;
        return tile.id;
      }
    }
    if (inCircle(x, y, CENTER_X, CENTER_Y, CLOSE_R)) s_panel = LauncherPanel::None;
  } else if (s_panel == LauncherPanel::Quick) {
    if (x >= SLIDER_X - 15 && x <= SLIDER_X + SLIDER_W + 15 && abs(y - SLIDER_Y) <= 23) {
      const int brightness = constrain((x - SLIDER_X) * 100 / SLIDER_W, 10, 100);
      Settings_SetBacklight((uint8_t)brightness);
      NightMode_Apply();
    } else if (hit(DAY_NIGHT_BUTTON, x, y)) {
      NightMode_Toggle();
    } else if (hit(SCREENS_BUTTON, x, y)) {
      s_panel = LauncherPanel::Screens;
    } else if (hit(CLOSE_BUTTON, x, y)) {
      s_panel = LauncherPanel::None;
    }
  }
  return -1;
}

static int dotGap(int count) {
  // Keep the full dots inside the visible chord, including a safety margin.
  const float radius = LCD_WIDTH / 2.0f - 10;
  const float dy = CENTER_Y - LY_DOTS;
  const int half = (int)sqrtf(radius * radius - dy * dy);
  return count > 1 ? min(20, 2 * half / (count - 1)) : 20;
}

void ScreenDots_Draw(const int* visible, int count, int active) {
  const int gap = dotGap(count);
  const int first = CENTER_X - (count - 1) * gap / 2;
  for (int i = 0; i < count; ++i) {
    const int x = first + i * gap;
    if (visible[i] == active) gfx->fillCircle(x, LY_DOTS, 4, C_WHITE);
    else                      gfx->drawCircle(x, LY_DOTS, 4, C_GRAY);
  }
}

bool ScreenDots_Hit(int x, int y, int count) {
  return count > 1 && abs(x - CENTER_X) <= (count - 1) * dotGap(count) / 2 + 14 &&
         abs(y - LY_DOTS) <= 10;  // stay above the status / screen-specific controls
}
