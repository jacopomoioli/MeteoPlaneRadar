#include "FeedJobs.h"
#include "Route.h"
#include "Settings.h"
#include "Status.h"
#include "NetSink.h"
#include <cassert>

static FeedJob* job;
bool FeedJob::submit(void (*run)(), void (*done)()) {
  assert(!pending);
  pending = true;
  job = this;
  work = run;
  publish = done;
  return true;
}
void FeedJobs_Publish() {
  assert(job && job->pending);
  job->work();
  job->pending = false;
  auto publish = job->publish;
  job = nullptr;
  publish();
}
void Status_Set(StatusSlot, const char*, ...) {}
uint8_t Settings_RouteSrc() { return ROUTE_SRC_DB; }
void Settings_SetRouteSrc(uint8_t) { assert(false); }
bool Net_HeapOk(const char*) { return true; }
long Net_ReadBody(HTTPClient&, uint8_t* buf, size_t cap, const char*, void (*)(), bool, uint32_t) {
  constexpr char response[] = R"({"response":{"flightroute":{"callsign_iata":"DL109",
    "origin":{"iata_code":"MAD","latitude":40.47,"longitude":-3.56},
    "destination":{"iata_code":"ATL","latitude":33.63,"longitude":-84.42}}}})";
  assert(sizeof(response) < cap);
  memcpy(buf, response, sizeof(response));
  return sizeof(response) - 1;
}

int main() {
  assert(!Route_ForLabel("DAL109", 40, -4, false) && !job);
  assert(!Route_ForLabel("BAD/", 40, -4, true) && !job);
  assert(!Route_ForLabel("DAL109", 40, -4, true) && job);
  assert(Route_GetState() == ROUTE_IDLE);
  Route_Select("DAL110", 40, -4);
  FeedJobs_Publish();
  assert(Route_GetState() == ROUTE_WAIT);
  const auto* label = Route_ForLabel("DAL109", 40, -4, false);
  assert(label && !strcmp(label->flight, "DL109") && !strcmp(label->codes, "MAD-ATL"));
  Route_Tick();
  FeedJobs_Publish();
  assert(Route_GetState() == ROUTE_OK);
  Route_Clear();
  assert(!Route_ForLabel("DAL111", 40, -4, true) && !job);
  testMillis += 15000;
  assert(!Route_ForLabel("DAL111", 40, -4, true) && job);
  Route_Select("DAL111", 40, -4);
  FeedJobs_Publish();
  Route_Tick();
  assert(!job && Route_GetState() == ROUTE_OK);
  testMillis += 1200001;
  assert(!Route_ForLabel("DAL109", 40, -4, false));
}
