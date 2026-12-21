#pragma once
#include <stdint.h>

struct Aircraft;

struct PlanePhoto {
  const uint16_t* pixels;
  uint16_t width, height;
  char photographer[40];
};

// Called only by the UI. A null selection clears the current detail while
// retaining the last result in case it is reopened.
void PlanePhoto_Select(const Aircraft* aircraft);
// Queues the next missing tier for the current selection: the thumbnail first,
// then the high-res copy, which then downloads on its own without waiting for
// a tap on it.
void PlanePhoto_Tick();
const PlanePhoto* PlanePhoto_Get();
const PlanePhoto* PlanePhoto_GetExpanded();
