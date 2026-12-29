// =============================================================================
//  MeteoPlaneRadar
//  Anti-aliased bitmap fonts - see AAFont.h.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "AAFont.h"
#include "ClockFonts.h"
#include "Canvas16.h"
#include "Config.h"
#include "UI.h"
#include "Settings.h"
#include "Layout.h"     // Layout_NoteText (TEXT_CHECK)
#include <math.h>
#include <string.h>

// Next code point from a UTF-8 string. Malformed bytes come back one by one as
// themselves, which the glyph lookup then simply does not find.
static uint32_t nextCp(const char*& s) {
  const uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  // The built-in font's degree sign is the single byte 0xF8 (OUTSIDE_DEG_TEXT
  // in Config.h). As UTF-8 it is not a valid lead byte, so it cannot be
  // mistaken for anything else - map it to the real degree sign.
  if (c == 0xF8) return 0xB0;
  if ((c & 0xE0) == 0xC0 && (*s & 0xC0) == 0x80) {
    return ((uint32_t)(c & 0x1F) << 6) | ((uint8_t)*s++ & 0x3F);
  }
  if ((c & 0xF0) == 0xE0 && (s[0] & 0xC0) == 0x80 && (s[1] & 0xC0) == 0x80) {
    uint32_t cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)((uint8_t)s[0] & 0x3F) << 6) |
                  ((uint8_t)s[1] & 0x3F);
    s += 2;
    return cp;
  }
  return c;
}

static const AAGlyph* find(const AAFont* f, uint32_t cp) {
  int lo = 0, hi = (int)f->count - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    const uint16_t m = f->glyphs[mid].cp;
    if (m == cp) return &f->glyphs[mid];
    if (m < cp) lo = mid + 1; else hi = mid - 1;
  }
  return nullptr;
}

int AAFont_TextW(const AAFont* f, const char* s) {
  if (!f || !s) return 0;
  int w = 0;
  while (*s) {
    const AAGlyph* g = find(f, nextCp(s));
    if (g) w += g->adv;
  }
  return w;
}

// Blend fg over bg with coverage a = 0..15, per RGB565 channel.
static inline uint16_t blend(uint16_t bg, uint16_t fg, uint8_t a) {
  if (a >= 15) return fg;
  const uint32_t rb = bg >> 11, gb = (bg >> 5) & 0x3F, bb = bg & 0x1F;
  const uint32_t rf = fg >> 11, gf = (fg >> 5) & 0x3F, bf = fg & 0x1F;
  const uint32_t r = (rb * (15 - a) + rf * a) / 15;
  const uint32_t g = (gb * (15 - a) + gf * a) / 15;
  const uint32_t b = (bb * (15 - a) + bf * a) / 15;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// Draws up to the terminator or `end`. maxW > 0 squeezes the pen positions so
// the whole string stays within maxW pixels (the glyphs themselves keep their
// shape; only the spacing gives).
static int drawRun(const AAFont* f, const char* s, const char* end, int x, int y,
                    uint16_t color, int maxW, uint8_t scale = 100);

int AAFont_Draw(const AAFont* f, const char* s, int x, int y, uint16_t color, uint8_t scale) {
  const int end = drawRun(f, s, nullptr, x, y, color, 0, scale);
#if TEXT_CHECK
  // The ink of these glyphs, top to bottom - the clock digits have no
  // descenders, so a fixed cell would claim pixels they never touch.
  if (f && s) {
    int top = 0, bot = 0;
    for (const char* p = s; *p;) {
      const AAGlyph* g = find(f, nextCp(p));
      if (!g || !g->h) continue;
      if (g->dy < top) top = g->dy;
      if (g->dy + g->h > bot) bot = g->dy + g->h;
    }
    Layout_NoteText(x, y + top * scale / 100, end - x, (bot - top) * scale / 100, s, strlen(s));
  }
#endif
  return end;
}

static int runWidth(const AAFont* f, const char* s, const char* end) {
  int w = 0;
  while (*s && (!end || s < end)) {
    const AAGlyph* g = find(f, nextCp(s));
    if (g) w += g->adv;
  }
  return w;
}

// Packets hold 1-128 bytes. The high bit selects a repeat packet; its one
// payload byte is repeated. A literal packet carries each byte in order.
// Only one row is unpacked at a time, keeping stack use independent of height.
class GlyphBitmap {
 public:
  GlyphBitmap(const uint8_t* bits, uint32_t offset)
      : next(bits + (offset & ~AAGlyph::RunLengthFlag)),
        compressed(offset & AAGlyph::RunLengthFlag) {}

  const uint8_t* row(int width, int firstNibble) {
    if (!compressed) {
      const uint8_t* current = next;
      next += (width + firstNibble) / 2;
      return current;
    }

    // With an odd width the final byte of a row also holds the first
    // pixel of the next row. Keep that byte across the packet reads.
    if (firstNibble) pixels[0] = carry;
    const int bytes = (width + firstNibble + 1) / 2;
    for (int i = firstNibble; i < bytes;) {
      if (!remaining) {
        const uint8_t control = *next++;
        remaining = (control & 0x7f) + 1;
        repeated = control & 0x80;
        if (repeated) value = *next++;
      }
      const int count = min(bytes - i, remaining);
      if (repeated) memset(pixels + i, value, count);
      else {
        memcpy(pixels + i, next, count);
        next += count;
      }
      i += count;
      remaining -= count;
    }
    carry = pixels[bytes - 1];
    return pixels;
  }

 private:
  const uint8_t* next;
  const bool compressed;
  int remaining = 0;
  bool repeated = false;
  uint8_t value = 0, carry = 0;
  uint8_t pixels[128];  // at most 255 pixels per row, plus a shared nibble
};

static inline uint8_t coverage(const uint8_t* row, int pixel) {
  const uint8_t packed = row[pixel >> 1];
  return (pixel & 1) ? (packed & 0x0F) : (packed >> 4);
}

static inline unsigned lerp256(unsigned a, unsigned b, unsigned weight) {
  return a * (256 - weight) + b * weight;
}

static int drawRun(const AAFont* f, const char* s, const char* end, int x, int y,
                    uint16_t color, int maxW, uint8_t scale) {
  if (!f || !s || !scale) return x;
  const int natural = (maxW > 0) ? runWidth(f, s, end) : 0;
  const bool squeeze = (maxW > 0 && natural > maxW);
  const bool shrink = scale < 100;
  const int x0start = x;
  int pen = 0;
  // Blending needs to READ the framebuffer. Canvas16 hands it out; on any other
  // target fall back to treating the background as black, which is what every
  // screen that uses these fonts draws on anyway.
  Canvas16* cv = static_cast<Canvas16*>(gfx);
  uint16_t* fb = cv ? cv->getFramebuffer() : nullptr;
  const int W = gfx->width(), H = gfx->height();

  while (*s && (!end || s < end)) {
    const AAGlyph* g = find(f, nextCp(s));
    if (!g) continue;
    if (squeeze) x = x0start + (int)((long)pen * maxW / natural);
    GlyphBitmap bitmap(f->bits, g->off);
    const int x0 = shrink ? x0start + (pen + g->dx) * scale / 100 : x + g->dx;
    const int y0 = y + g->dy * scale / 100;
    const int width = g->w * scale / 100, height = g->h * scale / 100;
    const uint8_t* rowPixels = nullptr;
    uint8_t previousRow[128];
    int row = 0;
    for (int j = 0; width && j < height; j++) {
      const int yy = y0 + j;
      // Interpolate coverage at the destination pixel centres. Keep only the
      // two source rows being sampled so compressed glyphs still stream.
      const int sy = shrink ? (100 * j + 50) * 256 / scale - 128 : j * 256;
      const int upperY = sy >> 8;
      const int lowerY = shrink ? min(upperY + 1, g->h - 1) : upperY;
      const int upperFirst = (upperY * g->w) & 1, lowerFirst = (lowerY * g->w) & 1;
      while (row <= lowerY) {
        if (row == lowerY && upperY != lowerY)
          memcpy(previousRow, rowPixels, (g->w + upperFirst + 1) / 2);
        rowPixels = bitmap.row(g->w, (row * g->w) & 1);
        ++row;
      }
      const uint8_t* upperRow = upperY == lowerY ? rowPixels : previousRow;
      for (int i = 0; i < width; i++) {
        uint8_t a;
        if (shrink) {
          const int sx = (100 * i + 50) * 256 / scale - 128;
          const int left = sx >> 8, right = min(left + 1, g->w - 1);
          const unsigned upper = lerp256(coverage(upperRow, upperFirst + left),
                                         coverage(upperRow, upperFirst + right), sx & 255);
          const unsigned lower = lerp256(coverage(rowPixels, lowerFirst + left),
                                         coverage(rowPixels, lowerFirst + right), sx & 255);
          a = (lerp256(upper, lower, sy & 255) + 32768) >> 16;
        } else {
          a = coverage(rowPixels, lowerFirst + i);
        }
        if (!a) continue;
        const int xx = x0 + i;
        if (xx < 0 || xx >= W || yy < 0 || yy >= H) continue;
        if (fb) {
          uint16_t* px = fb + (int32_t)yy * W + xx;
          *px = blend(*px, color, a);
        } else {
          gfx->drawPixel(xx, yy, blend(0, color, a));
        }
      }
    }
    x += g->adv;
    pen += g->adv;
  }
  if (squeeze) x = x0start + maxW;
  return shrink ? x0start + pen * scale / 100 : x;
}

void AAFont_DrawCentered(const AAFont* f, const char* s, int cx, int y, uint16_t color,
                          uint8_t scale) {
  const int width = AAFont_TextW(f, s) * scale / 100;
  AAFont_Draw(f, s, cx - width / 2, y, color, scale);
}

static const AAFontSet SET_INTER   = { &FONT_INTER_L,   &FONT_INTER_M,   &FONT_INTER_S };
static const AAFontSet SET_POPPINS = { &FONT_POPPINS_L, &FONT_POPPINS_M, &FONT_POPPINS_S };
static const AAFontSet SET_THIN    = { &FONT_THIN_L,    &FONT_THIN_M,    &FONT_THIN_S };

const AAFontSet* AAFont_ClockSet(uint8_t clockFont) {
  switch (clockFont) {
    case CLOCK_FONT_INTER:   return &SET_INTER;
    case CLOCK_FONT_POPPINS: return &SET_POPPINS;
    case CLOCK_FONT_THIN:    return &SET_THIN;
    default:                 return nullptr;
  }
}

// -----------------------------------------------------------------------------
//  Every other screen (0.8.5) - see AAFont.h
// -----------------------------------------------------------------------------
struct TextSet { const AAFont* t[5]; };
static const TextSet TEXT_INTER   = {{ &FONT_INTER_T1,   &FONT_INTER_T2,   &FONT_INTER_T3,   &FONT_INTER_T4,   &FONT_INTER_T5 }};
static const TextSet TEXT_POPPINS = {{ &FONT_POPPINS_T1, &FONT_POPPINS_T2, &FONT_POPPINS_T3, &FONT_POPPINS_T4, &FONT_POPPINS_T5 }};
static const TextSet TEXT_THIN    = {{ &FONT_THIN_T1,    &FONT_THIN_T2,    &FONT_THIN_T3,    &FONT_THIN_T4,    &FONT_THIN_T5 }};

static const AAFont* textFont(uint8_t size) {
  if (size < 1 || size > 5) return nullptr;
  const TextSet* t = nullptr;
  switch (Settings_ClockFont()) {
    case CLOCK_FONT_INTER:   t = &TEXT_INTER;   break;
    case CLOCK_FONT_POPPINS: t = &TEXT_POPPINS; break;
    case CLOCK_FONT_THIN:    t = &TEXT_THIN;    break;
    default: return nullptr;
  }
  return t->t[size - 1];
}

bool AAText_Enabled() { return Settings_ClockFont() != CLOCK_FONT_PIXEL; }

// What the built-in font would take: 6 px per byte and size step. Per BYTE,
// not per character, so a UTF-8 string - which the built-in font would have
// drawn as two glyphs per accented letter - is allowed a little more room,
// never less.
static int monoWidth(size_t n, uint8_t size) { return (int)n * 6 * size; }

int AAText_Width(const uint8_t* s, size_t n, uint8_t size) {
  const AAFont* f = textFont(size);
  if (!f) return monoWidth(n, size);
  const char* p = (const char*)s;
  const int w = runWidth(f, p, p + n);
  const int m = monoWidth(n, size);
  return w < m ? w : m;
}

int AAText_Print(const uint8_t* s, size_t n, int x, int y, uint8_t size,
                 uint16_t fg, uint16_t bg) {
  const AAFont* f = textFont(size);
  if (!f) return 0;
  const char* p = (const char*)s;
  const int w = AAText_Width(s, n, size);
  if (bg != fg) gfx->fillRect(x, y, w, 8 * size, bg);
  // The built-in glyphs stand on row 7 of the 8-row cell.
  drawRun(f, p, p + n, x, y + 7 * size, fg, monoWidth(n, size));
  return w;
}

int AAText_ScaledWidth(const char* s, int capHeight) {
  const AAFont* f = textFont(3);
  return f ? (int)ceilf((float)AAFont_TextW(f, s) * capHeight / f->ascent) : 0;
}

void AAText_DrawScaled(const char* s, int x, int y, int capHeight, uint16_t color) {
  const AAFont* f = textFont(3);
  if (!f || !s) return;
  constexpr int CELL = 24;   // room for capitals of 14 px
  static float cover[CELL][CELL];   // only the drawing task gets here
  uint16_t* fb = static_cast<Canvas16*>(gfx)->getFramebuffer();
  if (!fb) return;
  const int W = gfx->width(), H = gfx->height();
  const float k = min(1.0f, (float)capHeight / f->ascent);
#if TEXT_CHECK
  Layout_NoteText(x, y - capHeight, AAText_ScaledWidth(s, capHeight), capHeight, s, strlen(s));
#endif
  float pen = x;
  while (*s) {
    const AAGlyph* g = find(f, nextCp(s));
    if (!g) continue;
    const float left = pen + g->dx * k, top = y + g->dy * k;
    pen += g->adv * k;
    const int x0 = (int)floorf(left), y0 = (int)floorf(top);
    const int w = (int)ceilf(left + g->w * k) - x0, h = (int)ceilf(top + g->h * k) - y0;
    if (!g->w || w > CELL || h > CELL) continue;
    for (int j = 0; j < h; ++j) memset(cover[j], 0, w * sizeof(float));

    // Every source pixel shares its coverage among the pixels it lands on.
    GlyphBitmap bitmap(f->bits, g->off);
    for (int j = 0; j < g->h; ++j) {
      int n = (j * g->w) & 1;
      const uint8_t* p = bitmap.row(g->w, n);
      const float ya = top - y0 + j * k, yb = ya + k;
      for (int i = 0; i < g->w; ++i, ++n) {
        const uint8_t a = (n & 1) ? (p[n >> 1] & 0x0F) : (p[n >> 1] >> 4);
        if (!a) continue;
        const float xa = left - x0 + i * k, xb = xa + k;
        for (int v = (int)ya; v < h && v < yb; ++v) {
          const float dy = min(yb, v + 1.0f) - max(ya, (float)v);
          for (int u = (int)xa; u < w && u < xb; ++u)
            cover[v][u] += a * dy * (min(xb, u + 1.0f) - max(xa, (float)u));
        }
      }
    }
    for (int j = 0; j < h; ++j) {
      const int yy = y0 + j;
      if (yy < 0 || yy >= H) continue;
      for (int i = 0; i < w; ++i) {
        const int xx = x0 + i;
        const int a = (int)(cover[j][i] + 0.5f);
        if (a <= 0 || xx < 0 || xx >= W) continue;
        uint16_t* px = fb + (int32_t)yy * W + xx;
        *px = blend(*px, color, a);
      }
    }
  }
}
