#pragma once
#include <stdint.h>

// Draw a screen glyph in a centered 36 x 36 px box. Unknown IDs draw nothing.
void LauncherIcon_Draw(uint8_t screenId, int cx, int cy, uint16_t color);
