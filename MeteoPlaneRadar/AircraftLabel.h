#pragma once
#include "ADSB.h"
#include "Route.h"
#include "Settings.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Each enabled field contributes at most one line. Keep the entire block
// together when testing positions against markers and other map labels.
struct AircraftLabel {
  char lines[7][16] = {};
  int count = 0;
  int columns = 0;

  AircraftLabel(const Aircraft& a, uint8_t fields, bool metric, const RouteInfo* route) {
    if (fields & PLANE_LABEL_CALLSIGN) add(a.callsign[0] ? a.callsign : a.hex);
    if (route && (fields & PLANE_LABEL_FLIGHT)) add(route->flight);
    if (route && (fields & PLANE_LABEL_ROUTE)) add(route->codes);
    if (fields & PLANE_LABEL_REGISTRATION) add(a.reg);
    if (fields & PLANE_LABEL_TYPE) add(a.type);
    char value[16];
    if ((fields & PLANE_LABEL_ALTITUDE) && a.hasAltitude && isfinite(a.altFt)) {
      snprintf(value, sizeof(value), "%.0f%s", a.altFt * (metric ? 0.3048f : 1.0f),
               metric ? "m" : "ft");
      add(value);
    }
    if ((fields & PLANE_LABEL_SPEED) && a.hasSpeed && isfinite(a.gsKt)) {
      snprintf(value, sizeof(value), "%.0f%s", a.gsKt * (metric ? 1.852f : 1.0f),
               metric ? "km/h" : "kt");
      add(value);
    }
  }

 private:
  void add(const char* text) {
    if (!*text) return;
    for (int i = 0; i < count; ++i)
      if (!strcmp(lines[i], text)) return;
    snprintf(lines[count], sizeof(lines[count]), "%s", text);
    const int length = strlen(lines[count++]);
    if (length > columns) columns = length;
  }
};
