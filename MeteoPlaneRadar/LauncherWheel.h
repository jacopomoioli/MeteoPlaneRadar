#pragma once
#include <math.h>

namespace LauncherWheel {

constexpr int OuterRadius = 222;
constexpr int InnerRadius = 78;
constexpr int SeparatorHalfWidth = 3;
constexpr int ContentRadius = 153;
constexpr int IconSize = 36;
constexpr int IconGap = 8;
constexpr int LineGap = 2;

struct Span {
  int first, last;  // Inclusive; first > last means empty.
};

struct Point {
  int x, y;
};

struct Sector {
  Point content;
  float startX, startY, endX, endY;  // Inward unit normals at the radial sides.
  bool hasSides;

  static Sector At(int index, int count) {
    constexpr float pi = 3.14159265358979323846f;
    const float halfAngle = pi / count;
    const float angle = 2 * halfAngle * index;
    const float start = angle - halfAngle;
    const float end = angle + halfAngle;
    return {{(int)lroundf(ContentRadius * sinf(angle)),
             (int)lroundf(-ContentRadius * cosf(angle))},
            cosf(start), sinf(start), -cosf(end), -sinf(end), count > 1};
  }

  Span ClipRow(int y, int inset, Span row) const {
    if (!hasSides) return row;
    const int margin = SeparatorHalfWidth + inset;
    row = ClipSide(row, y, startX, startY, margin);
    return ClipSide(row, y, endX, endY, margin);
  }

  bool Contains(int x, int y, int inset = 0) const {
    const int radiusSquared = x * x + y * y;
    if (radiusSquared < (InnerRadius + inset) * (InnerRadius + inset) ||
        radiusSquared > (OuterRadius - inset) * (OuterRadius - inset)) return false;
    const Span span = ClipRow(y, inset, {x, x});
    return span.first <= span.last;
  }

  bool FitsRect(int x, int y, int w, int h, int inset) const {
    const int right = x + w - 1;
    const int bottom = y + h - 1;
    // The outer circle and sides are convex. Check the nearest point to the
    // center as well, since the inner circle can cut through a rectangle.
    const int nearX = x > 0 ? x : (right < 0 ? right : 0);
    const int nearY = y > 0 ? y : (bottom < 0 ? bottom : 0);
    return nearX * nearX + nearY * nearY >= (InnerRadius + inset) * (InnerRadius + inset) &&
           Contains(x, y, inset) && Contains(right, y, inset) &&
           Contains(x, bottom, inset) && Contains(right, bottom, inset);
  }

private:
  static Span ClipSide(Span row, int y, float nx, float ny, int margin) {
    const float remaining = margin - ny * y;
    if (fabsf(nx) < 0.000001f) return remaining <= 0 ? row : Span{1, 0};
    if (nx > 0) {
      const int first = (int)ceilf(remaining / nx);
      if (first > row.first) row.first = first;
    } else {
      const int last = (int)floorf(remaining / nx);
      if (last < row.last) row.last = last;
    }
    return row;
  }
};

inline int DiskHalfWidth(int radiusSquared, int y) {
  const int remaining = radiusSquared - y * y;
  return remaining >= 0 ? (int)sqrtf((float)remaining) : -1;
}

inline int ContentTop(const Sector& sector, int lines, int lineHeight) {
  return sector.content.y - (IconSize + IconGap + lines * lineHeight + (lines - 1) * LineGap) / 2;
}

}  // namespace LauncherWheel
