#include "SmoothDraw.h"
#include <math.h>
#include "Canvas16.h"
#include "UI.h"

static float clamped(float value) { return value <= 0 ? 0 : value >= 1 ? 1 : value; }

void Smooth_Pixel(int x, int y, uint16_t color, float coverage) {
  if (coverage <= 0 || x < 0 || x >= LCD_WIDTH || y < 0 || y >= LCD_HEIGHT) return;
  uint16_t& pixel = static_cast<Canvas16*>(gfx)->getFramebuffer()[y * LCD_WIDTH + x];
  pixel = UI_Blend565(pixel, color, lroundf(clamped(coverage) * 15));
}

void Smooth_Disc(float cx, float cy, float radius, uint16_t color, float opacity) {
  for (int y = floorf(cy - radius); y <= ceilf(cy + radius); ++y)
    for (int x = floorf(cx - radius); x <= ceilf(cx + radius); ++x)
      Smooth_Pixel(x, y, color, opacity * clamped(radius + 0.5f - hypotf(x - cx, y - cy)));
}

void Smooth_Ring(float cx, float cy, float radius, float width, uint16_t color) {
  const float reach = radius + width / 2 + 1;
  for (int y = floorf(cy - reach); y <= ceilf(cy + reach); ++y)
    for (int x = floorf(cx - reach); x <= ceilf(cx + reach); ++x)
      Smooth_Pixel(x, y, color, clamped(width / 2 + 0.5f - fabsf(hypotf(x - cx, y - cy) - radius)));
}

void Smooth_Line(float x0, float y0, float x1, float y1, float width, uint16_t color,
                 float opacity) {
  const float dx = x1 - x0, dy = y1 - y0, length = hypotf(dx, dy);
  if (length <= 0) return;
  const float reach = width / 2 + 1;
  for (int y = floorf(fminf(y0, y1) - reach); y <= ceilf(fmaxf(y0, y1) + reach); ++y) {
    for (int x = floorf(fminf(x0, x1) - reach); x <= ceilf(fmaxf(x0, x1) + reach); ++x) {
      const float along = ((x - x0) * dx + (y - y0) * dy) / length;
      if (along < 0 || along >= length) continue;
      const float across = fabsf((x - x0) * dy - (y - y0) * dx) / length;
      Smooth_Pixel(x, y, color, opacity * clamped(width / 2 + 0.5f - across));
    }
  }
}

void Smooth_Triangle(float x0, float y0, float x1, float y1, float x2, float y2,
                     uint16_t color, float opacity) {
  const float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
  if (fabsf(area) < 0.001f) return;
  const float sign = area > 0 ? 1.0f : -1.0f;
  auto edgeDistance = [&](float ax, float ay, float bx, float by, float px, float py) {
    const float ex = bx - ax, ey = by - ay;
    const float length = hypotf(ex, ey);
    if (length <= 0) return 0.0f;
    return sign * ((ex * (py - ay) - ey * (px - ax)) / length);
  };
  const int minX = floorf(fminf(x0, fminf(x1, x2))) - 1;
  const int maxX = ceilf(fmaxf(x0, fmaxf(x1, x2))) + 1;
  const int minY = floorf(fminf(y0, fminf(y1, y2))) - 1;
  const int maxY = ceilf(fmaxf(y0, fmaxf(y1, y2))) + 1;
  for (int y = minY; y <= maxY; ++y) {
    for (int x = minX; x <= maxX; ++x) {
      const float d0 = edgeDistance(x0, y0, x1, y1, x, y);
      const float d1 = edgeDistance(x1, y1, x2, y2, x, y);
      const float d2 = edgeDistance(x2, y2, x0, y0, x, y);
      const float in = fminf(d0, fminf(d1, d2));
      Smooth_Pixel(x, y, color, opacity * clamped(in + 0.5f));
    }
  }
}

void Smooth_Pill(int x, int y, int width, int height, uint16_t color) {
  Smooth_Card(x, y, width, height, height / 2.0f, color, 1);
}

void Smooth_Card(int x, int y, int width, int height, float radius, uint16_t color, float opacity) {
  for (int row = 0; row < height; ++row) {
    const float down = row + 0.5f;
    const float beyondY = fmaxf(fmaxf(radius - down, down - (height - radius)), 0);
    for (int column = 0; column < width; ++column) {
      const float along = column + 0.5f;
      const float beyondX = fmaxf(fmaxf(radius - along, along - (width - radius)), 0);
      const float edge = (beyondX > 0 && beyondY > 0) || radius * 2 >= height
          ? clamped(radius + 0.5f - hypotf(beyondX, beyondY)) : 1;
      Smooth_Pixel(x + column, y + row, color, opacity * edge);
    }
  }
}
