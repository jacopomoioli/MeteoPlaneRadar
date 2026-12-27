#pragma once
#include <stdint.h>

struct MapKey {
  double lat, lon;
  int rangeKm, bearing;
  int style = 0;  // 0: Dark, 1: Positron, 2: Voyager
};

// Feed worker only. Pixel buffers hold 480 x 480 RGB565 pixels.
// savedAt is the snapshot's Unix timestamp in seconds.
// On a failed load, discard the pixel buffer contents; savedAt is unchanged.
bool MapCache_Load(const MapKey& key, uint16_t* pixels, uint32_t& savedAt);
bool MapCache_Save(const MapKey& key, const uint16_t* pixels, uint32_t savedAt);
