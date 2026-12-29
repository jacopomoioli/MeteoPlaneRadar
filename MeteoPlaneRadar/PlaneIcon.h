// =============================================================================
//  MeteoPlaneRadar
//  Aircraft icons by type (0.8.0).
//
//  ICAO type codes select a specific silhouette when available. Type lists,
//  prefixes, and the ADS-B emitter category select the broader fallbacks.
//
//  The result is cached in Aircraft::icon at parse time, so drawing a hundred
//  aircraft twelve times a second costs no string compares.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#pragma once
#include <Arduino.h>

enum PlaneIconKind : uint8_t {
  PI_GENERIC = 0,   // the original arrow
  PI_LIGHT,         // Cessna, Piper, ultralights - small, straight high wing
  PI_TWINPROP,      // Dash 8, ATR, King Air, L410
  PI_BIZJET,        // Learjet, Citation, Falcon, Gulfstream - rear engines
  PI_REGIONAL,      // CRJ, ERJ, E-Jets, Fokker 100, BAe 146
  PI_NARROW,        // A320 family, B737, B757
  PI_WIDE,          // A330, A350, B767, B777, B787, MD-11
  PI_QUAD,          // A340, A380, B747
  PI_MILTRANS,      // C-130, C-160, A400M - high wing, four props
  PI_FREIGHTER,     // An-124, C-5, C-17, Il-76 - heavy, high wing jets
  PI_FIGHTER,       // delta / swept fighters and jet trainers
  PI_HELI,          // rotorcraft
  PI_TILTROTOR,     // V-22, AW609
  PI_GLIDER,        // sailplanes, motor gliders
  PI_BALLOON,       // lighter than air
  PI_DRONE,         // UAV
  PI_A319, PI_A320, PI_A321,
  PI_B737, PI_B738, PI_B739,
  PI_A330, PI_A350, PI_A380,
  PI_UNKNOWN_TRACK,
  PI_KIND_N
};

// type = ICAO type designator ("" if unknown), cat = emitter category ("" if
// unknown). Case does not matter.
uint8_t PlaneIcon_Classify(const char* type, const char* cat);

// Draw the icon centred on (x, y), nose along trackDeg (0 = up, clockwise,
// already corrected for the map rotation). hasTrack = false draws the
// "direction unknown" circle as before, whatever the kind.
// 0.9.9: zoom enlarges the whole icon about its centre (the detail panel draws
// it three times the size of the one on the radar).
void PlaneIcon_Draw(int x, int y, float trackDeg, bool hasTrack, uint8_t kind, uint16_t col,
                    float zoom = 1.0f, bool strongOutline = false);

// Centre to the furthest point of the icon at zoom 1 (0.9.9).
float PlaneIcon_Radius(uint8_t kind, bool hasTrack);

// PNG sprite for the web legend, in PlaneIconKind order.
const uint8_t* PlaneIcon_Legend(size_t& length);
