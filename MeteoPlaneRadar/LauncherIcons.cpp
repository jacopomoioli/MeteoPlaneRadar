#include "LauncherIcons.h"
#include <stddef.h>
#include "Config.h"
#include "UI.h"

namespace {

struct Point {
  int8_t x, y;
};

struct Icon {
  int cx, cy;
  uint16_t color;

  void line(Point from, Point to) const {
    // Offset the second stroke across the line rather than along it.
    const int dx = from.x - to.x;
    const int dy = from.y - to.y;
    const int shiftX = dx * dx < dy * dy;
    const int shiftY = 1 - shiftX;
    gfx->drawLine(cx + from.x, cy + from.y, cx + to.x, cy + to.y, color);
    gfx->drawLine(cx + from.x + shiftX, cy + from.y + shiftY,
                  cx + to.x + shiftX, cy + to.y + shiftY, color);
  }

  template <size_t N>
  void path(const Point (&points)[N]) const {
    for (size_t i = 1; i < N; ++i) line(points[i - 1], points[i]);
  }

  void ring(int radius) const {
    gfx->drawCircle(cx, cy, radius, color);
    gfx->drawCircle(cx, cy, radius - 1, color);
  }

  void triangle(Point a, Point b, Point c) const {
    gfx->fillTriangle(cx + a.x, cy + a.y, cx + b.x, cy + b.y,
                      cx + c.x, cy + c.y, color);
  }
};

void drawClock(const Icon& icon) {
  icon.ring(16);
  icon.line({0, -9}, {0, 0});
  icon.line({0, 0}, {6, 4});
  icon.line({0, -12}, {0, -11});
  icon.line({0, 11}, {0, 12});
  icon.line({-12, 0}, {-11, 0});
  icon.line({11, 0}, {12, 0});
}

void drawAircraft(const Icon& icon) {
  gfx->fillRoundRect(icon.cx - 2, icon.cy - 16, 5, 31, 2, icon.color);
  // Swept main wings and tailplane, viewed from above.
  icon.triangle({0, -7}, {-16, 3}, {0, 3});
  icon.triangle({-16, 3}, {-16, 6}, {0, 3});
  icon.triangle({0, -7}, {16, 3}, {0, 3});
  icon.triangle({16, 3}, {16, 6}, {0, 3});
  icon.triangle({0, 7}, {-7, 12}, {0, 11});
  icon.triangle({0, 7}, {7, 12}, {0, 11});
}

void drawStation(const Icon& icon) {
  const int cx = icon.cx;
  const int cy = icon.cy;
  const uint16_t color = icon.color;
  // Solar arrays on the ends of the truss, with the modules at its center.
  icon.line({-8, -1}, {8, -1});
  static constexpr int panelLeft[] = {-16, 8};
  for (int offset : panelLeft) {
    const int x = cx + offset;
    gfx->drawRect(x, cy - 13, 9, 27, color);
    gfx->drawRect(x + 1, cy - 12, 7, 25, color);
    gfx->fillRect(x + 1, cy - 5, 7, 2, color);
    gfx->fillRect(x + 1, cy + 4, 7, 2, color);
  }
  gfx->fillRoundRect(cx - 3, cy - 8, 7, 17, 2, color);
  gfx->fillRect(cx - 1, cy - 12, 3, 25, color);
}

void drawRadar(const Icon& icon) {
  icon.ring(16);
  icon.ring(9);
  icon.line({0, 0}, {12, -10});
  gfx->fillCircle(icon.cx - 11, icon.cy - 5, 1, icon.color);
  gfx->fillCircle(icon.cx + 3, icon.cy + 4, 1, icon.color);
}

void drawForecast(const Icon& icon) {
  // Trace only the visible side of the sun behind the cloud.
  static constexpr Point sun[] = {
    {-8, 2}, {-11, 0}, {-12, -3}, {-12, -5}, {-10, -8}, {-7, -9},
    {-4, -9}, {-1, -7}, {0, -4}
  };
  static constexpr Point cloud[] = {
    {-8, 13}, {-11, 12}, {-13, 10}, {-13, 7}, {-12, 5}, {-10, 3},
    {-7, 2}, {-5, 2}, {-4, -1}, {-1, -3}, {2, -4}, {5, -4}, {8, -3},
    {10, -1}, {11, 2}, {11, 4}, {14, 4}, {16, 6}, {16, 10}, {14, 12},
    {11, 13}, {-8, 13}
  };
  icon.path(sun);
  icon.path(cloud);
  icon.line({-6, -16}, {-6, -13});
  icon.line({-16, -12}, {-14, -10});
  icon.line({-17, -4}, {-16, -4});
  icon.line({3, -13}, {1, -11});
}

void drawQuota(const Icon& icon) {
  // Two open progress rings, matching the quota screen's pair of gauges.
  static constexpr Point weekly[] = {
    {0, -16}, {6, -15}, {11, -11}, {15, -6}, {16, 0}, {15, 6},
    {11, 11}, {6, 15}, {0, 16}, {-6, 15}, {-11, 11}, {-15, 6}, {-16, 0}
  };
  static constexpr Point shortWindow[] = {
    {0, -10}, {4, -9}, {7, -7}, {9, -4}, {10, 0}, {9, 4},
    {7, 7}, {4, 9}, {0, 10}
  };
  icon.path(weekly);
  icon.path(shortWindow);
}

void drawPrinter(const Icon& icon) {
  // Gantry frame, toolhead with its nozzle, and a part on the bed.
  static constexpr Point frame[] = {{-14, 14}, {-14, -15}, {14, -15}, {14, 14}};
  icon.path(frame);
  icon.line({-17, 14}, {17, 14});
  icon.line({-14, -7}, {14, -7});
  gfx->fillRoundRect(icon.cx - 5, icon.cy - 11, 11, 9, 2, icon.color);
  icon.triangle({-3, -2}, {3, -2}, {0, 2});
  gfx->fillRect(icon.cx - 7, icon.cy + 5, 15, 7, icon.color);
}

void drawRocket(const Icon& icon) {
  static constexpr Point hull[] = {
    {-5, 8}, {-6, 1}, {-5, -6}, {-3, -12}, {0, -17}, {3, -12}, {5, -6}, {6, 1}, {5, 8}, {-5, 8}
  };
  icon.path(hull);
  gfx->fillCircle(icon.cx, icon.cy - 5, 2, icon.color);
  static constexpr Point leftFin[] = {{-6, 1}, {-11, 7}, {-11, 13}, {-5, 8}};
  static constexpr Point rightFin[] = {{6, 1}, {11, 7}, {11, 13}, {5, 8}};
  icon.path(leftFin);
  icon.path(rightFin);
  icon.triangle({-3, 11}, {3, 11}, {0, 17});
}

void drawGear(const Icon& icon) {
  static constexpr Point teeth[] = {
    {-3, -12}, {-3, -16}, {3, -16}, {3, -12}, {6, -11}, {9, -14},
    {14, -9}, {11, -6}, {12, -3}, {16, -3}, {16, 3}, {12, 3},
    {11, 6}, {14, 9}, {9, 14}, {6, 11}, {3, 12}, {3, 16},
    {-3, 16}, {-3, 12}, {-6, 11}, {-9, 14}, {-14, 9}, {-11, 6},
    {-12, 3}, {-16, 3}, {-16, -3}, {-12, -3}, {-11, -6}, {-14, -9},
    {-9, -14}, {-6, -11}, {-3, -12}
  };
  icon.path(teeth);
  icon.ring(6);
}

}  // namespace

void LauncherIcon_Draw(uint8_t screenId, int cx, int cy, uint16_t color) {
  const Icon icon{cx, cy, color};
  switch (screenId) {
    case SCREEN_CLOCK_I:    drawClock(icon);    break;
    case SCREEN_PLANES_I:   drawAircraft(icon); break;
    case SCREEN_ISS_I:      drawStation(icon);  break;
    case SCREEN_METEO_I:    drawRadar(icon);    break;
    case SCREEN_FORECAST_I: drawForecast(icon); break;
    case SCREEN_CHATGPT_I:  drawQuota(icon);    break;
    case SCREEN_PRINTER_I:  drawPrinter(icon);  break;
    case SCREEN_STARSHIP_I: drawRocket(icon);   break;
    case SCREEN_SETTINGS_I: drawGear(icon);     break;
  }
}
