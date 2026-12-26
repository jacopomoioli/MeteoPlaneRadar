#pragma once
#include "ADSB.h"
#include <ArduinoJson.h>

void ADSB_BuildFilter(JsonDocument& filter);
int ADSB_ParseAircraft(JsonArrayConst ac, bool local, double lat, double lon,
                       float radiusKm, Aircraft (&out)[ADSB_MAX]);
