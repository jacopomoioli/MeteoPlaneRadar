// =============================================================================
//  MeteoPlaneRadar
//  tar1090 actual range outline (data/outline.json).
//
//  Fetched in the background from the same data directory as the configured
//  tar1090 aircraft.json. One request is made at a time; the last good outline
//  stays on screen when a refresh fails.
// =============================================================================
#pragma once
#include <Arduino.h>

// Call while the aircraft radar screen is active. enabled = web setting,
// aircraftUrl = configured tar1090 aircraft.json URL, tar1090Source = active
// feed. Returns true when the cached geometry changed and the screen should
// redraw.
bool RangeOutline_Tick(bool enabled, const char* aircraftUrl, bool tar1090Source);

// Forget the cached outline and ignore any request already in flight.
void RangeOutline_Reset();

// Current outline polygon, in source order. False when none is available.
int  RangeOutline_PointCount();
bool RangeOutline_Point(int index, float* lat, float* lon);

// Derive .../outline.json from the .../aircraft.json URL. Exposed for tests.
bool RangeOutline_OutlineUrl(const char* aircraftUrl, char* out, size_t cap);
