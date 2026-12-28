#include "ProgressRing.h"
#include <math.h>
#include "UI.h"

static float coverage(float distance) {
  return distance <= 0 ? 0 : distance >= 1 ? 1 : distance;
}

void ProgressRing_Draw(int cx, int cy, int outer, int inner, float fraction,
                       uint16_t track, uint16_t color, int topLabel, int bottomLabel) {
  const float middle = (outer + inner) / 2.0f;
  const float half = (outer - inner) / 2.0f;
  fraction = fminf(fmaxf(fraction, 0), 1);
  const bool full = fraction >= 1, empty = fraction <= 0;
  const float angle = fraction * 2 * PI;
  const float endX = sinf(angle), endY = -cosf(angle);
  const float capX = endX * middle, capY = endY * middle;
  // Square roots are needed only at the edges; most pixels are well inside.
  const int solidInner = (inner + 1) * (inner + 1);
  const int solidOuter = (outer - 1) * (outer - 1);
  const float capReach = (half + 1) * (half + 1);

  auto pixel = [&](int x, int y) {
    const int squared = x * x + y * y;
    float ring = 1;
    if (squared < solidInner || squared > solidOuter) {
      ring = coverage(half + 0.5f - fabsf(sqrtf(squared) - middle));
      if (ring <= 0) return;
    }
    float filled = full ? 1 : 0;
    if (!full && !empty) {
      const bool afterStart = x >= 0;
      const bool beforeEnd = endX * y - endY * x <= 0;
      if (fraction <= 0.5f ? afterStart && beforeEnd : afterStart || beforeEnd) {
        filled = 1;
      } else {
        const float start = x * x + (y + middle) * (y + middle);
        const float end = (x - capX) * (x - capX) + (y - capY) * (y - capY);
        const float nearest = fminf(start, end);
        if (nearest < capReach) filled = coverage(half + 0.5f - sqrtf(nearest));
      }
    }
    // Clear a round-ended stretch of the ring behind a label.
    const int label = y < 0 ? topLabel : bottomLabel;
    if (filled > 0 && label > 0 && abs(x) <= label + 1) {
      const float along = middle * atan2f(abs(x), abs(y));
      const float beyond = fmaxf(along - (label - half), 0);
      const float across = sqrtf(squared) - middle;
      const float cleared = coverage(half + 0.5f - sqrtf(beyond * beyond + across * across));
      // At the rim the ring's own coverage already does the smoothing.
      filled = beyond > 0 ? fminf(filled, 1 - cleared) : 0;
    }
    const uint16_t blended = UI_Blend565(track, color, lroundf(filled * 15));
    gfx->drawPixel(cx + x, cy + y, UI_Blend565(C_BLACK, blended, lroundf(ring * 15)));
  };
  for (int y = -outer; y <= outer; ++y) {
    const int last = lroundf(sqrtf(outer * outer - y * y)) + 1;
    const int hole = (inner - 1) * (inner - 1) - y * y;
    const int first = hole > 0 ? static_cast<int>(sqrtf(hole)) : 0;
    for (int x = first; x <= last; ++x) {
      pixel(x, y);
      if (x) pixel(-x, y);
    }
  }
}
