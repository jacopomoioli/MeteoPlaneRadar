#pragma once
#include "StarshipParse.h"

struct SrcHealth;

// Starship calendar, and countdown and telemetry while a flight is under way.
// Call the tick while the Starship screen is showing.
void StarshipData_Tick();
double StarshipData_Now();                      // Unix time with fractions
const StarshipLaunches& StarshipData_Launches();
const SrcHealth& StarshipData_Health();         // of the launch calendar
const StarshipLive* StarshipData_Live();        // nullptr outside a flight
const char* StarshipData_StatusText();
