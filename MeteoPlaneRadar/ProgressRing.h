#pragma once
#include <stdint.h>

// Anti-aliased progress ring with round ends, filled clockwise from the top.
// It is drawn over black. fraction is clamped to 0..1; both radii are edges.
// topLabel and bottomLabel clear that many pixels to each side of the vertical
// back to the track colour, so text there stays readable; 0 leaves the ring whole.
void ProgressRing_Draw(int cx, int cy, int outer, int inner, float fraction,
                       uint16_t track, uint16_t color, int topLabel = 0, int bottomLabel = 0);
