#pragma once
#include <stdint.h>

// UI task only. The returned frame is valid until the next feed publication.
bool AircraftMap_Tick(int rangeKm);
const uint16_t* AircraftMap_Frame(int rangeKm);
// The built-in fallback remains dark while a light frame is being prepared.
bool AircraftMap_IsLight(int rangeKm);
