// =============================================================================
//  MeteoPlaneRadar
//  Shared UI helpers - colours, global gfx, interface.
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#pragma once
#include <Arduino_GFX_Library.h>

// Colours (RGB565)
#define C_BLACK  0x0000
#define C_RED    0xF800
#define C_GREEN  0x07E0
#define C_WHITE  0xFFFF
#define C_YELLOW 0xFFE0
#define C_GRAY   0x8410
#define C_DKGRAY 0x2124
#define C_CYAN   0x05FF
#define C_BLUE   0x001F
#define C_ORANGE 0xFC00   // altitude band 2-6 km

// Blend an RGB565 pixel using a four-bit opacity.
static inline uint16_t UI_Blend565(uint16_t bg, uint16_t fg, unsigned alpha) {
  if (alpha == 0) return bg;
  if (alpha == 15) return fg;
  const unsigned back = 15 - alpha;
  const unsigned r = ((bg >> 11) * back + (fg >> 11) * alpha + 7) / 15;
  const unsigned g = (((bg >> 5) & 63) * back + ((fg >> 5) & 63) * alpha + 7) / 15;
  const unsigned b = ((bg & 31) * back + (fg & 31) * alpha + 7) / 15;
  return (r << 11) | (g << 5) | b;
}

// Global display (defined in the .ino).
extern Arduino_GFX* gfx;

// Draw a WiFi QR code (for joining the AP). open=true -> open network.
void UI_DrawWifiQR(const char* ssid, const char* password, bool open,
                   int x, int y, int size_px);

// Horizontally centred text (size 1-4).
void UI_TextCentered(const char* text, int cy, uint16_t color, uint8_t size);

// Text centred inside the rectangle [x, x+w) - used for labels above the map.
void UI_TextCenteredIn(const char* text, int x, int w, int cy,
                       uint16_t color, uint8_t size);

// Half the width of the display circle at height y - i.e. how much room a line
// of text actually has there. On a round panel the usable width shrinks fast
// towards the top, so anything near the edge has to be measured, not assumed.

// The clock + outside temperature line, centred under the screen dots. Draws
// nothing when neither is known yet, and refuses to draw text that would not
// fit inside the circle rather than letting it run off the edge.
void UI_DrawStatusLine(int cy);

// 0.9.7: what a data screen shows while it has nothing to show. Waiting for
// WiFi or for the first answer: "Loading...". The last attempt failed:
// "Source unavailable" and when the next try is - never a "Loading..." that
// stays up for ever because the server is down.
struct SrcHealth;
void UI_NoData(const char* title, const SrcHealth& h);
// "next try in 4 min" / "retrying now", for the line above.
void UI_RetryText(const SrcHealth& h, char* out, size_t cap);

// The forecast screen calls this from Tick() to redraw when the time or
// outside temperature changes between forecast updates.
bool UI_StatusLineChanged();
