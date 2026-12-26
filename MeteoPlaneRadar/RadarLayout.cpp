#include "RadarLayout.h"
#include <string.h>

namespace {
constexpr RadarDensityPolicy BUSY     {8,        1, 0, 1, false, false};
constexpr RadarDensityPolicy CLEAN    {15,       1, 1, 1, false, false};
constexpr RadarDensityPolicy NORMAL   {25,       2, 2, 2, true,  false};
constexpr RadarDensityPolicy DETAILED {ADSB_MAX, 2, 3, 3, true,  true};

// In the busiest automatic band, keep ordinary traffic as icons and leave the
// remaining room for priority callsigns.
constexpr RadarDensityPolicy MINIMAL {0, 1, 0, 0, false, false};
}

RadarDensityPolicy RadarLayout_Density(uint8_t setting, int visibleAircraft) {
  switch (setting) {
    case 1: return MINIMAL;
    case 2: return CLEAN;
    case 3: return NORMAL;
    case 4: return DETAILED;
  }
  if (visibleAircraft <= 8) return DETAILED;
  if (visibleAircraft <= 15) return NORMAL;
  if (visibleAircraft <= 25) return CLEAN;
  if (visibleAircraft <= 40) return BUSY;
  return MINIMAL;
}

bool RadarLayout_ClaimLabel(RadarLabelAnchor anchor, int width, int height,
                           uint8_t previousSlot, RadarLabelClaim claim,
                           RadarLabelPlacement& placed) {
  if (width <= 0 || height <= 0) return false;
  constexpr int padding = 2;
  const int gap = anchor.clearance + padding + 2;
  const int left = anchor.x - gap - width, right = anchor.x + gap;
  const int above = anchor.y - gap - height, below = anchor.y + gap;
  const int centerX = anchor.x - width / 2, centerY = anchor.y - height / 2;
  const RadarLabelPlacement candidates[] = {
    {centerX, below, 0}, {centerX, above, 1},
    {right, centerY, 2}, {left, centerY, 3},
    {right, below, 4}, {left, below, 5},
    {right, above, 6}, {left, above, 7},
  };
  const auto trySlot = [&](const RadarLabelPlacement& candidate) {
    if (!claim(candidate.x - padding, candidate.y - padding,
               width + 2 * padding, height + 2 * padding)) return false;
    placed = candidate;
    return true;
  };

  if (previousSlot < sizeof(candidates) / sizeof(candidates[0]) &&
      trySlot(candidates[previousSlot])) return true;
  for (const auto& candidate : candidates) {
    if (candidate.slot != previousSlot && trySlot(candidate)) return true;
  }
  return false;
}

uint8_t RadarLabelHistory::PreviousSlot(const char* hex) const {
  if (!hex[0]) return RADAR_LABEL_NO_SLOT;
  for (int i = 0; i < counts_[previous_]; ++i) {
    const Entry& entry = frames_[previous_][i];
    if (strcmp(entry.hex, hex) == 0) return entry.slot;
  }
  return RADAR_LABEL_NO_SLOT;
}

void RadarLabelHistory::Remember(const char* hex, uint8_t slot) {
  const int current = 1 - previous_;
  if (!hex[0] || counts_[current] >= ADSB_MAX) return;
  Entry& entry = frames_[current][counts_[current]++];
  strncpy(entry.hex, hex, sizeof(entry.hex) - 1);
  entry.hex[sizeof(entry.hex) - 1] = '\0';
  entry.slot = slot;
}

void RadarLabelHistory::EndFrame() {
  counts_[previous_] = 0;
  previous_ = 1 - previous_;
}
