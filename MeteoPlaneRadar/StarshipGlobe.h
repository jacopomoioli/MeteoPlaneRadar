#pragma once
#include "StarshipFlight.h"

// Orthographic view of the Earth from above a point.
class StarshipCamera {
 public:
  StarshipCamera(float cx, float cy, float radius, float lat, float lon);
  // False when the globe hides the point. height is in Earth radii from the centre.
  bool project(const StarshipVector& point, float height, float& x, float& y) const;

 private:
  friend void StarshipGlobe_Draw(float, float, float, float, float, const StarshipVector&);
  float cx, cy, radius;
  StarshipVector east, north, up;
};

// Fills the whole frame with the globe on black, lit by the Sun. An unchanged
// view is copied from the previous drawing.
void StarshipGlobe_Draw(float cx, float cy, float radius, float lat, float lon,
                        const StarshipVector& sun);
// Darken the rows from top to bottom - 1 behind text, fading out away from the rim.
void StarshipGlobe_Shade(int top, int bottom, bool strongestAtTop);
