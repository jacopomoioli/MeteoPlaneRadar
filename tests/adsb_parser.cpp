#include "ADSBParser.h"
#include "PlaneIcon.h"
#include <cassert>
#include <cstring>

uint8_t PlaneIcon_Classify(const char*, const char*) { return PI_GENERIC; }
static Aircraft aircraft[ADSB_MAX];

static int parse(const char* body, bool local) {
  JsonDocument filter, doc;
  ADSB_BuildFilter(filter);
  auto err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
  assert(!err);
  return ADSB_ParseAircraft(doc[local ? "aircraft" : "ac"].as<JsonArrayConst>(),
                            local, 41, 12, 10, aircraft);
}

int main() {
  assert(parse(R"({"ac":[
    {"lat":"41.1","lon":12,"hex":"abc123","flight":"  BA123  ","alt_baro":1200,
     "track":0,"true_heading":90,"gs":"210.5","baro_rate":0,"seen_pos":3.5,"squawk":21},
    {"lat":41,"lon":12,"alt_baro":"ground"},
    {"lat":"NaN","lon":12}, {"lat":41,"lon":"12X"}, {"lon":12}
  ]})", false) == 1);
  const Aircraft& a = aircraft[0];
  assert(!strcmp(a.hex,"abc123") && !strcmp(a.callsign,"BA123"));
  assert(a.hasSpeed && a.gsKt == 210.5f && a.hasBaroRate && a.baroRate == 0);
  assert(a.hasAltitude && a.altFt == 1200 && a.seenPosSec == 3.5f);
  assert(a.hasTrack && a.hasGroundTrack && a.track == 0 && !strcmp(a.squawk,"0021"));
  assert(parse(R"({"aircraft":[
    {"lat":41,"lon":12,"seen_pos":45},
    {"lat":42,"lon":12},
    {"lat":41,"lon":12,"true_heading":60,"gs":"unknown"}
  ]})", true) == 1);
  assert(a.hasTrack && !a.hasGroundTrack && a.track == 60);
  assert(!a.hasSpeed && !a.hasAltitude && !a.hasBaroRate && !a.seenPosSec);
  assert(!a.callsign[0] && !a.hex[0] && !a.squawk[0]);
  assert(parse(R"({"ac":[]})", false) == 0);
}
