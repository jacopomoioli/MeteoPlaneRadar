#include "ScreenLauncher.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "LauncherIcons.h"
#include "LauncherWheel.h"
#include "SmoothDraw.h"
#include "Layout.h"
#include "NightMode.h"
#include "Outside.h"
#include "ScreenPlanes.h"
#include "ScreenRegistry.h"
#include "Settings.h"
#include "UI.h"

static constexpr int CENTER_X = LCD_WIDTH / 2;
static constexpr int CENTER_Y = LCD_HEIGHT / 2;
static constexpr int SLIDER_X = CENTER_X - 115;
static constexpr int SLIDER_W = 230;
static constexpr int SLIDER_Y = CENTER_Y - 10;

using namespace LauncherWheel;

struct Wedge {
  int id;
  Sector sector;
};
static LauncherPanel s_panel = LauncherPanel::None;
static Wedge s_wedges[SCREEN_N];
static int s_wedgeCount = 0;
static int s_drawnMinute = -1;

bool ScreenLauncher_Open() { return s_panel != LauncherPanel::None; }
void ScreenLauncher_Show(LauncherPanel panel) {
  if (s_panel != panel) s_wedgeCount = 0;
  s_panel = panel;
}

static int localMinute() {
  if (!Outside_TimeValid()) return -1;
  const time_t now = time(nullptr);
  struct tm local;
  if (!localtime_r(&now, &local)) return -1;
  return local.tm_hour * 60 + local.tm_min;
}

bool ScreenLauncher_Tick() {
  return s_panel == LauncherPanel::Screens && localMinute() != s_drawnMinute;
}

static float clamped(float value) { return value <= 0 ? 0 : value >= 1 ? 1 : value; }

static void drawWedgeLayer(const Sector& sector, int inset, uint16_t color) {
  const int outer = OuterRadius - inset;
  const int inner = InnerRadius + inset;
  const float margin = SeparatorHalfWidth + inset;
  const int reach = outer + 1;
  for (int y = -reach; y <= reach; ++y) {
    const int half = DiskHalfWidth(reach * reach, y);
    if (half < 0) continue;
    // One pixel outside the geometric row, so the edge coverage is included.
    const Span row = sector.ClipRow(y, inset - 1, {-half, half});
    if (row.first > row.last) continue;
    const float fy = y;
    for (int x = row.first - 1; x <= row.last + 1; ++x) {
      if (x < -half || x > half) continue;
      const float fx = x;
      const float distance = sqrtf(fx * fx + fy * fy);
      float coverage = clamped(outer + 0.5f - distance);
      if (coverage <= 0) continue;
      coverage *= clamped(distance - inner + 0.5f);
      if (coverage <= 0) continue;
      if (sector.hasSides) {
        coverage *= clamped(sector.startX * fx + sector.startY * fy - margin + 0.5f);
        if (coverage <= 0) continue;
        coverage *= clamped(sector.endX * fx + sector.endY * fy - margin + 0.5f);
        if (coverage <= 0) continue;
      }
      Smooth_Pixel(CENTER_X + x, CENTER_Y + y, color, coverage);
    }
  }
}

static void drawWedgeContent(const Wedge& wedge, uint16_t color) {
  const Sector& sector = wedge.sector;
  const char* name = ScreenById(wedge.id)->name;
  const char* space = wedge.id == SCREEN_METEO_I ? strchr(name, ' ') : nullptr;
  char first[16];
  const char* labels[2] = {name, nullptr};
  if (space) {
    snprintf(first, sizeof(first), "%.*s", (int)(space - name), name);
    labels[0] = first;
    labels[1] = space + 1;
  }
  const int lines = space ? 2 : 1;
  const int cx = sector.content.x;
  uint8_t size = 2;
  int top = ContentTop(sector, lines, LY_CHAR_H(size));

  // Measure the horizontal labels against the actual sector, including the
  // arc beside diagonal wedges. The smaller size is a fallback for wide text.
  for (int line = 0; line < lines; ++line) {
    const int width = Layout_TextW(labels[line], size);
    const int y = top + IconSize + IconGap + line * (LY_CHAR_H(size) + LineGap);
    if (!sector.FitsRect(cx - (width + 1) / 2, y, width, LY_CHAR_H(size), 6)) {
      size = 1;
      top = ContentTop(sector, lines, LY_CHAR_H(size));
      break;
    }
  }

  LauncherIcon_Draw(wedge.id, CENTER_X + cx, CENTER_Y + top + IconSize / 2, color);
  for (int line = 0; line < lines; ++line) {
    const int y = top + IconSize + IconGap + line * (LY_CHAR_H(size) + LineGap);
    UI_TextCenteredIn(labels[line], CENTER_X + cx - OuterRadius, 2 * OuterRadius,
                      CENTER_Y + y, color, size);
  }
}

static void drawWheelCenter() {
  s_drawnMinute = localMinute();
  char clock[16] = "--:--";
  if (s_drawnMinute >= 0)
    snprintf(clock, sizeof(clock), "%02d:%02d", s_drawnMinute / 60, s_drawnMinute % 60);
  UI_TextCentered(clock, CENTER_Y - 28, C_WHITE, 4);

  const int closeWidth = Layout_TextW("Close", 2) + 18;
  gfx->drawRoundRect(CENTER_X - closeWidth / 2, CENTER_Y + 12, closeWidth, 24, 8, C_DKGRAY);
  UI_TextCentered("Close", CENTER_Y + 16, C_GRAY, 2);
}

static void drawScreens(const int* visible, int count, int active) {
  s_wedgeCount = count;
  for (int i = 0; i < count; ++i) {
    const Wedge wedge{visible[i], Sector::At(i, count)};
    s_wedges[i] = wedge;
    const bool selected = wedge.id == active;
    drawWedgeLayer(wedge.sector, 0, selected ? C_CYAN : C_GRAY);
    drawWedgeLayer(wedge.sector, selected ? 2 : 1,
                   selected ? UI_Blend565(C_DKGRAY, C_CYAN, 2) : C_DKGRAY);
    drawWedgeContent(wedge, selected ? C_CYAN : C_WHITE);
  }
  drawWheelCenter();
}

struct QuickButton {
  int x, y, width, height;
};
static constexpr QuickButton DAY_NIGHT_BUTTON{CENTER_X - 115, CENTER_Y + 18, 230, 46};
static constexpr QuickButton SCREENS_BUTTON{CENTER_X - 116, CENTER_Y + 76, 110, 46};
static constexpr QuickButton CLOSE_BUTTON{CENTER_X + 6, CENTER_Y + 76, 110, 46};
static constexpr QuickButton OFF_BUTTON{CENTER_X - 75, CENTER_Y + 134, 150, 46};

static void drawButton(const QuickButton& button, const char* text, bool enabled = true) {
  Smooth_Card(button.x, button.y, button.width, button.height, 9, C_DKGRAY, 1);
  UI_TextCenteredIn(text, button.x, button.width, button.y + button.height / 2 - 8,
                    enabled ? C_WHITE : C_GRAY, 2);
}

static void drawQuick() {
  UI_TextCentered("Quick controls", CENTER_Y - 105, C_CYAN, 3);
  char text[24];
  const uint8_t brightness = Settings_Backlight();
  snprintf(text, sizeof(text), "Brightness: %u%%", (unsigned)brightness);
  UI_TextCentered(text, CENTER_Y - 48, C_WHITE, 2);
  Smooth_Card(SLIDER_X, SLIDER_Y - 3, SLIDER_W, 7, 3, C_GRAY, 1);
  Smooth_Disc(SLIDER_X + (SLIDER_W - 1) * brightness / 100, SLIDER_Y, 9, C_CYAN);
  const bool automatic = Settings_NightAuto();
  drawButton(DAY_NIGHT_BUTTON, automatic ? "Day/night: auto" :
             (Settings_IsNight() ? "Switch to day" : "Switch to night"), !automatic);
  drawButton(SCREENS_BUTTON, "Screens");
  drawButton(CLOSE_BUTTON, "Close");
  drawButton(OFF_BUTTON, "Screen off");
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
    const int dx = x - CENTER_X;
    const int dy = y - CENTER_Y;
    if (dx * dx + dy * dy < InnerRadius * InnerRadius) {
      ScreenLauncher_Show(LauncherPanel::None);
      return -1;
    }
    for (int i = 0; i < s_wedgeCount; ++i) {
      if (s_wedges[i].sector.Contains(dx, dy)) {
        const int id = s_wedges[i].id;
        ScreenLauncher_Show(LauncherPanel::None);
        return id;
      }
    }
  } else if (s_panel == LauncherPanel::Quick) {
    if (x >= SLIDER_X - 15 && x <= SLIDER_X + SLIDER_W + 15 && abs(y - SLIDER_Y) <= 23) {
      const int brightness = constrain((x - SLIDER_X) * 100 / SLIDER_W, 10, 100);
      Settings_SetBacklight((uint8_t)brightness);
      NightMode_Apply();
    } else if (hit(DAY_NIGHT_BUTTON, x, y)) {
      NightMode_Toggle();
    } else if (hit(SCREENS_BUTTON, x, y)) {
      ScreenLauncher_Show(LauncherPanel::Screens);
    } else if (hit(CLOSE_BUTTON, x, y)) {
      ScreenLauncher_Show(LauncherPanel::None);
    } else if (hit(OFF_BUTTON, x, y)) {
      ScreenLauncher_Show(LauncherPanel::None);
      NightMode_SwitchOff();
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
  const bool lightMap = active == SCREEN_PLANES_I && ScreenPlanes_LightMap();
  for (int i = 0; i < count; ++i) {
    const int x = first + i * gap;
    if (visible[i] == active) {
      if (lightMap) gfx->fillCircle(x, LY_DOTS, 5, C_DKGRAY);
      gfx->fillCircle(x, LY_DOTS, 4, C_WHITE);
    } else {
      gfx->drawCircle(x, LY_DOTS, 4, lightMap ? C_DKGRAY : C_GRAY);
    }
  }
}
