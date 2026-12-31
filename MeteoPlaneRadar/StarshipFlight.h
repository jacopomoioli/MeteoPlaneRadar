#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>

// Starship flights: the event timeline, telemetry, recorded flights and the
// estimates used when live data is missing. No Arduino dependencies.

struct StarshipVector { float x, y, z; };

enum class StarshipMark : uint8_t {
  None, Liftoff, BoosterEnd, Insertion, Deorbit, Entry, Landing
};

struct StarshipEvent {
  int32_t t;              // seconds from liftoff
  char label[26];
  const char* phase;      // flight phase it starts, nullptr to leave it unchanged
  StarshipMark mark;
};

struct StarshipTelemetry {
  float altitude = 0, speed = 0;        // km, km/h
  bool hasAltitude = false, hasSpeed = false;
  uint64_t boosterEngines = 0;          // one bit per running engine
  uint8_t shipEngines = 0;
  bool hasBooster = false, hasShip = false;
  float boosterFuel = -1, shipFuel = -1;   // 0..1, negative when unknown
  bool fuelEstimated = false;
  float lat = 0, lon = 0;
  bool hasPosition = false, positionEstimated = false;
};

constexpr int STARSHIP_MAX_EVENTS = 48;
constexpr int STARSHIP_BOOSTER_ENGINES = 33;
constexpr int STARSHIP_SHIP_ENGINES = 6;

struct StarshipTimeline {
  StarshipEvent events[STARSHIP_MAX_EVENTS];
  int count = 0;

  // Takes SpaceX's own description of the event.
  void add(int32_t t, const char* description);
  void sort();
  const StarshipEvent* find(StarshipMark mark) const;   // the last one
};

// What the screen shows about one moment of a flight.
struct StarshipMoment {
  const char* phase;
  const StarshipEvent* next;
  float progress;        // from the previous event to the next one
  bool offPlan;          // came down well before the timeline said
  float boosterEnd;      // when the booster is down
};
StarshipMoment Starship_Moment(const StarshipTimeline& timeline, const StarshipTelemetry& telemetry,
                               float met, bool over);

// --- Recorded flights ---------------------------------------------------------
int Starship_RecordingCount();
int Starship_RecordingFlight(int recording);
const char* Starship_RecordingNote(int recording);
double Starship_RecordingLiftoff(int recording);   // Unix time
float Starship_RecordingEnd(int recording);
void Starship_RecordingTimeline(int recording, StarshipTimeline& timeline);
StarshipTelemetry Starship_RecordingAt(int recording, float met);
StarshipVector Starship_RecordingPosition(int recording, float met);

// --- Estimates ----------------------------------------------------------------
// Ground position from flight 15's track, fitted to this flight's timeline.
// False when the flight does not follow the same profile.
bool Starship_EstimatePosition(float met, const StarshipTimeline& timeline, StarshipVector& out);
// Propellant from the engine-seconds burned so far.
void Starship_EstimateFuel(StarshipTelemetry& telemetry, float boosterSeconds, float shipSeconds);

// --- Geometry -----------------------------------------------------------------
StarshipVector Starship_Unit(float lat, float lon);
void Starship_LatLon(const StarshipVector& position, float& lat, float& lon);
StarshipVector Starship_Sun(double utc);           // within about a degree
