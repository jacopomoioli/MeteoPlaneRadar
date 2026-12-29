#pragma once
#include <stdint.h>

// UI task only. The returned frame is valid until the next feed publication.
bool AircraftMap_Tick(int rangeKm);
const uint16_t* AircraftMap_Frame(int rangeKm);
// Contrast follows the displayed frame, including during a style switch.
bool AircraftMap_IsLight(int rangeKm);
