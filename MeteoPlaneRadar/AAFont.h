// =============================================================================
//  MeteoPlaneRadar
//  Anti-aliased bitmap fonts (0.8.0) - used by the clock screen.
//
//  The built-in GLCD font is 5x7 pixels. Scaled up eight times for the clock it
//  is a staircase of 8x8 blocks, which is what "the digits look square" was
//  about. These glyphs are rendered from real outlines (Inter, Poppins) at the
//  size they are shown, with 16 levels of coverage per pixel, and blended into
//  whatever is already in the framebuffer - so the edges are smooth on black
//  and on anything else.
//
//  ClockFonts.h stores the rasterized glyphs, packed by tools/pack_clock_fonts.py.
//  Text is UTF-8, so place names can retain their accents.
//  A character the font does not have is skipped rather than drawn as a box.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#pragma once
#include <Arduino.h>

struct AAGlyph {
  static constexpr uint32_t RunLengthFlag = 0x80000000u;
  uint32_t off;      // byte offset, with RunLengthFlag set for compressed glyphs
  uint16_t cp;       // Unicode code point
  uint8_t  w, h;     // bitmap size
  int8_t   dx;       // from the pen position to the left edge of the bitmap
  int8_t   dy;       // from the baseline to the TOP of the bitmap (negative = up)
  uint8_t  adv;      // pen advance
};

struct AAFont {
  const uint8_t* bits;     // raw or compressed glyphs, two pixels per decoded byte
  const AAGlyph* glyphs;   // sorted by code point
  uint16_t count;
  uint8_t  ascent;         // height of the digits above the baseline
};

// Width of a UTF-8 string in pixels.
int  AAFont_TextW(const AAFont* f, const char* utf8);

// Draw with the baseline at y. Returns the pen position after the last glyph.
int  AAFont_Draw(const AAFont* f, const char* utf8, int x, int baselineY, uint16_t color,
                 uint8_t scale = 100);

// Centred horizontally on cx. Scale is a percentage from 1 to 100.
void AAFont_DrawCentered(const AAFont* f, const char* utf8, int cx, int baselineY, uint16_t color,
                          uint8_t scale = 100);

// The three sizes of one typeface. nullptr for CLOCK_FONT_PIXEL - the caller
// then draws with the built-in font exactly as before.
struct AAFontSet {
  const AAFont* big;     // HH:MM
  const AAFont* mid;     // temperature, precipitation
  const AAFont* small;   // date, wind
};
const AAFontSet* AAFont_ClockSet(uint8_t clockFont);

// --- Every other screen (0.8.5) ---------------------------------------------
//
// The typeface chosen in the web UI now applies everywhere, not only to the
// clock. It is done underneath the drawing code rather than in it: Canvas16
// sends every print() through AAText_Print(), which draws the string in the
// smooth face that stands in for the built-in font's text size (1..5).
//
// The layout was built for the 6x8 px built-in cell, and the smooth text is
// made to respect it: capitals are as tall as the built-in ones, the baseline
// sits where the built-in one does, and a string is never WIDER than the
// built-in font would have drawn it - one that would be is squeezed to fit.
// So every rectangle the screens reserve and every column they line up
// still holds. Layout_TextW() returns the real (usually narrower) width, so
// centred text stays centred.
bool AAText_Enabled();                 // a smooth face is selected

// Width print() will produce for this string at this text size.
int  AAText_Width(const uint8_t* s, size_t n, uint8_t size);
// Draws at the print() cursor (top-left of the 6x8 cell) and returns the
// width drawn. bg != fg fills the cell background like the built-in font does.
int  AAText_Print(const uint8_t* s, size_t n, int x, int y, uint8_t size,
                  uint16_t fg, uint16_t bg);

// Text with capitals `capHeight` pixels tall (at most 14), for sizes between
// the fixed ones above. Scaled down from the size 3 face, baseline at y.
// Only with a smooth face selected: the width is 0 otherwise.
int  AAText_ScaledWidth(const char* s, int capHeight);
void AAText_DrawScaled(const char* s, int x, int baselineY, int capHeight, uint16_t color);
