#pragma once

#include "Config.h"

struct RadarDensityPolicy {
  int ordinaryLabels;
  uint8_t ordinaryTextSize;
  uint8_t cityTier;
  uint8_t airportTier;
  bool showLogos;
  bool showRunways;
};

// The setting is 0 for automatic density, or 1–4 for Minimal through Detailed.
RadarDensityPolicy RadarLayout_Density(uint8_t setting, int visibleAircraft);

struct RadarLabelAnchor {
  int x, y;
  int clearance;  // Distance from the anchor to the edge of its marker.
};

struct RadarLabelPlacement {
  int x, y;  // Unpadded text origin.
  uint8_t slot;
};

constexpr uint8_t RADAR_LABEL_NO_SLOT = 255;
using RadarLabelClaim = bool (*)(int x, int y, int width, int height);

// Try the previous slot first, followed by the remaining positions around the
// marker. The caller supplies the shared collision and screen-boundary check.
bool RadarLayout_ClaimLabel(RadarLabelAnchor anchor, int width, int height,
                           uint8_t previousSlot, RadarLabelClaim claim,
                           RadarLabelPlacement& placed);

// Only successful positions from the immediately preceding radar frame are
// remembered. ICAO addresses remain stable when the feed reorders its list.
class RadarLabelHistory {
 public:
  uint8_t PreviousSlot(const char* hex) const;
  void Remember(const char* hex, uint8_t slot);
  void EndFrame();

 private:
  struct Entry {
    char hex[8];
    uint8_t slot;
  };
  Entry frames_[2][ADSB_MAX];
  int previous_ = 0;
  int counts_[2] = {};
};
