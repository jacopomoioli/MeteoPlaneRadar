#pragma once
#include <stdint.h>

// Anti-aliased shapes blended over what is already in the frame. Coordinates
// are pixel positions; a whole number is the centre of that pixel.
void Smooth_Pixel(int x, int y, uint16_t color, float coverage);
void Smooth_Disc(float cx, float cy, float radius, uint16_t color, float opacity = 1);
void Smooth_Ring(float cx, float cy, float radius, float width, uint16_t color);
// Consecutive segments of a polyline meet without a darker joint.
void Smooth_Line(float x0, float y0, float x1, float y1, float width, uint16_t color,
                 float opacity = 1);
void Smooth_Triangle(float x0, float y0, float x1, float y1, float x2, float y2,
                     uint16_t color, float opacity = 1);
void Smooth_Pill(int x, int y, int width, int height, uint16_t color);
void Smooth_Card(int x, int y, int width, int height, float radius, uint16_t color, float opacity);
