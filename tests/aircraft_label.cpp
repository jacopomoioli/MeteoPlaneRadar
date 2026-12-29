#include "AircraftLabel.h"
#include <cassert>

int main() {
  Aircraft a;
  strcpy(a.hex, "abc123");
  assert(AircraftLabel(a, 0, false, nullptr).count == 0);
  assert(AircraftLabel(a, 0x7e, false, nullptr).count == 0);
  const AircraftLabel fallback(a, PLANE_LABEL_CALLSIGN, false, nullptr);
  assert(fallback.count == 1 && !strcmp(fallback.lines[0], a.hex));

  strcpy(a.callsign, "DAL109");
  strcpy(a.reg, "N123AB");
  strcpy(a.type, "A330");
  a.hasAltitude = a.hasSpeed = true;
  a.altFt = 35000;
  a.gsKt = 450;
  RouteInfo route;
  strcpy(route.flight, "DL109");
  strcpy(route.codes, "MAD-ATL");
  const AircraftLabel full(a, 0x7f, false, &route);
  assert(full.count == 7 && full.columns == 7);
  const char* expected[] = {"DAL109", "DL109", "MAD-ATL", "N123AB", "A330", "35000ft", "450kt"};
  for (int i = 0; i < full.count; ++i) assert(!strcmp(full.lines[i], expected[i]));
  const AircraftLabel metric(a, PLANE_LABEL_SPEED | PLANE_LABEL_ALTITUDE, true, nullptr);
  assert(metric.count == 2 && !strcmp(metric.lines[0], "10668m") && !strcmp(metric.lines[1], "833km/h"));
  strcpy(a.callsign, a.reg);
  a.altFt = NAN;
  a.gsKt = INFINITY;
  const AircraftLabel partial(a, 0x7f, false, nullptr);
  assert(partial.count == 2 && !strcmp(partial.lines[1], "A330"));
}
