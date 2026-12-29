// A full globe is some 140,000 pixels of floating point, so this file is built
// for speed. It never handles NaN or infinity.
#pragma GCC optimize("O3", "fast-math")
#include "StarshipGlobe.h"
#include <esp_heap_caps.h>
#include <string.h>
#include "Canvas16.h"
#include "StarshipWorldMap.h"
#include "UI.h"

namespace {

constexpr int MAP_W = 1024, MAP_H = 512;
constexpr size_t FRAME_BYTES = size_t{LCD_WIDTH} * LCD_HEIGHT * 2;

uint16_t* frame() { return static_cast<Canvas16*>(gfx)->getFramebuffer(); }

inline float smaller(float a, float b) { return a < b ? a : b; }
inline float larger(float a, float b) { return a > b ? a : b; }
inline float unit(float value) { return value < 0 ? 0 : value > 1 ? 1 : value; }
int column(float value) { return value < 0 ? 0 : value > LCD_WIDTH ? LCD_WIDTH : static_cast<int>(value); }
int row(float value) { return value < 0 ? 0 : value > LCD_HEIGHT ? LCD_HEIGHT : static_cast<int>(value); }

// Ordered dithering hides the steps of RGB565 in the slow gradients.
inline uint16_t dithered(float r, float g, float b, int x, int y) {
  static constexpr uint8_t pattern[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  const int step = pattern[(y & 3) << 2 | (x & 3)];
  const int red = smaller(r + step * 0.5f, 255);
  const int green = smaller(g + step * 0.25f, 255);
  const int blue = smaller(b + step * 0.5f, 255);
  return (red & 0xF8) << 8 | (green & 0xFC) << 3 | blue >> 3;
}

// Polynomial atan2, good to about 0.01 degrees; it runs twice for every pixel.
inline float fastAtan2(float y, float x) {
  const float ax = fabsf(x), ay = fabsf(y);
  const float a = ax > ay ? ay / ax : ay > 0 ? ax / ay : 0;
  const float s = a * a;
  float angle = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) angle = 1.57079637f - angle;
  if (x < 0) angle = 3.14159274f - angle;
  return y < 0 ? -angle : angle;
}

inline int landAt(int x, int y) {
  x &= MAP_W - 1;
  return STARSHIP_WORLD[(y * MAP_W + x) >> 2] >> ((x & 3) * 2) & 3;
}

// Land coverage at a point of the unit sphere, 0..1.
inline float landCoverage(float x, float y, float z) {
  float u = (fastAtan2(y, x) * 0.159154943f + 0.5f) * MAP_W - 0.5f;
  float v = (0.5f - fastAtan2(z, sqrtf(x * x + y * y)) * 0.318309886f) * MAP_H - 0.5f;
  v = smaller(larger(v, 0), MAP_H - 1.01f);
  if (u < 0) u += MAP_W;
  const int left = u, top = v;
  const float fu = u - left, fv = v - top;
  const float upper = landAt(left, top) * (1 - fu) + landAt(left + 1, top) * fu;
  const float lower = landAt(left, top + 1) * (1 - fu) + landAt(left + 1, top + 1) * fu;
  return unit(((upper * (1 - fv) + lower * fv) / 3 - 0.5f) * 2.2f + 0.5f);
}

}  // namespace

StarshipCamera::StarshipCamera(float cx, float cy, float radius, float lat, float lon)
    : cx(cx), cy(cy), radius(radius), up(Starship_Unit(lat, lon)) {
  const float flat = hypotf(up.x, up.y);
  east = {-up.y / flat, up.x / flat, 0};
  north = {-up.z * east.y, up.z * east.x, flat};
}

bool StarshipCamera::project(const StarshipVector& p, float height, float& x, float& y) const {
  const float right = (p.x * east.x + p.y * east.y) * height;
  const float above = (p.x * north.x + p.y * north.y + p.z * north.z) * height;
  x = cx + right * radius;
  y = cy - above * radius;
  return p.x * up.x + p.y * up.y + p.z * up.z > 0 || right * right + above * above > 1;
}

void StarshipGlobe_Draw(float cx, float cy, float radius, float lat, float lon,
                        const StarshipVector& sun) {
  static uint16_t* saved = nullptr;
  static bool savedValid = false;
  static float savedView[8];
  uint16_t* fb = frame();
  if (!fb) return;
  if (!saved) saved = static_cast<uint16_t*>(heap_caps_malloc(FRAME_BYTES, MALLOC_CAP_SPIRAM));

  const float view[8] = {cx, cy, radius, lat, lon, sun.x, sun.y, sun.z};
  bool same = saved && savedValid;
  // A quarter of a degree of travel, or about one of sunlight, is not visible.
  for (int i = 0; i < 8 && same; ++i)
    same = fabsf(view[i] - savedView[i]) <= (i == 3 || i == 4 ? 0.25f : 0.02f);
  if (same) {
    memcpy(fb, saved, FRAME_BYTES);
    return;
  }

  memset(fb, 0, FRAME_BYTES);
  const StarshipCamera c(cx, cy, radius, lat, lon);
  const float glow = radius * 0.06f, reach = radius + glow;
  const float sunRight = sun.x * c.east.x + sun.y * c.east.y;
  const float sunAbove = sun.x * c.north.x + sun.y * c.north.y + sun.z * c.north.z;
  for (int j = row(cy - reach); j < row(cy + reach + 1); ++j) {
    const float above = (cy - j) / radius;
    const float chord = reach * reach - above * above * radius * radius;
    if (chord <= 0) continue;
    const float half = sqrtf(chord);
    uint16_t* pixels = fb + j * LCD_WIDTH;
    const StarshipVector base{above * c.north.x, above * c.north.y, above * c.north.z};
    for (int i = column(cx - half); i < column(cx + half + 1); ++i) {
      const float right = (i - cx) / radius;
      const float squared = right * right + above * above;
      if (squared >= 1) {
        // Atmosphere, brighter on the sunlit side.
        const float distance = sqrtf(squared);
        const float day = (right * sunRight + above * sunAbove) / distance;
        float a = 1 - (distance - 1) * radius / glow;
        if (a <= 0) continue;
        a = a * a * unit(0.25f + day * 1.2f);
        pixels[i] = dithered(70 * a, 140 * a, 215 * a, i, j);
        continue;
      }
      const float toward = sqrtf(1 - squared);
      const float x = right * c.east.x + base.x + toward * c.up.x;
      const float y = right * c.east.y + base.y + toward * c.up.y;
      const float z = base.z + toward * c.up.z;
      const float land = landCoverage(x, y, z);
      const float day = unit((x * sun.x + y * sun.y + z * sun.z) * 5 + 0.5f);
      const float light = (0.24f + 0.76f * day) * (0.5f + 0.5f * toward);
      const float ice = unit((fabsf(z) - 0.9f) * 14);
      const float edge = 1 - toward;
      const float haze = edge * edge * edge * (0.2f + 0.8f * day);
      pixels[i] = dithered((14 + (104 + 100 * ice) * land) * light + 70 * haze,
                           (52 + (72 + 100 * ice) * land) * light + 130 * haze,
                           (92 + (4 + 134 * ice) * land) * light + 190 * haze, i, j);
    }
  }
  if (saved) {
    memcpy(saved, fb, FRAME_BYTES);
    memcpy(savedView, view, sizeof(view));
    savedValid = true;
  }
}

void StarshipGlobe_Shade(int top, int bottom, bool strongestAtTop) {
  uint16_t* fb = frame();
  if (!fb) return;
  for (int y = row(top); y < row(bottom); ++y) {
    float strength = static_cast<float>(y - top) / (bottom - top);
    if (strongestAtTop) strength = 1 - strength;
    const int keep = 256 - static_cast<int>(unit(strength * 1.7f) * 215);
    uint16_t* pixels = fb + y * LCD_WIDTH;
    for (int x = 0; x < LCD_WIDTH; ++x) {
      const uint16_t color = pixels[x];
      if (!color) continue;
      pixels[x] = ((color >> 11) * keep + 160) >> 8 << 11 |
                  (((color >> 5) & 63) * keep + 160) >> 8 << 5 | ((color & 31) * keep + 160) >> 8;
    }
  }
}
