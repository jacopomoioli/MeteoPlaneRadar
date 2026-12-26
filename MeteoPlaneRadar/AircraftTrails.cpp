// =============================================================================
//  MeteoPlaneRadar
//  Recent position history for aircraft on the radar.
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "AircraftTrails.h"
#include "Settings.h"
#include <esp_timer.h>
#include <esp_heap_caps.h>

// Keep spare tracks for aircraft briefly absent from a snapshot. Sample at
// most once per five seconds, even when a gesture forces an immediate fetch.
constexpr int TRAIL_TRACKS = ADSB_MAX * 2;
constexpr uint32_t TRAIL_SAMPLE_S = 5;
constexpr uint32_t TRAIL_GAP_S = 45;
constexpr int TRAIL_POINTS = PLANE_TRAIL_MAX_MIN * 60 / TRAIL_SAMPLE_S + 1;
struct TrailPoint {
  float lat, lon;
  uint32_t time;
};
struct AircraftTrail {
  char hex[8];
  uint32_t lastSeen;
  int next, count;
  TrailPoint points[TRAIL_POINTS];
};
static AircraftTrail* s_trails = nullptr;

static uint32_t trailTime() { return esp_timer_get_time() / 1000000; }

void AircraftTrails_Clear() {
  if (!s_trails) return;
  free(s_trails);
  s_trails = nullptr;
}

void AircraftTrails_Record(const Aircraft* aircraft, int count) {
  if (!Settings_PlaneTrailMin() || !count) return;
  if (!s_trails) {
    s_trails = static_cast<AircraftTrail*>(
        heap_caps_calloc(TRAIL_TRACKS, sizeof(AircraftTrail), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!s_trails) return;
  }
  const uint32_t now = trailTime();
  for (int i = 0; i < count; i++) {
    const Aircraft& a = aircraft[i];
    if (!a.hex[0]) continue;
    AircraftTrail* track = nullptr;
    AircraftTrail* oldest = &s_trails[0];
    for (int j = 0; j < TRAIL_TRACKS; j++) {
      AircraftTrail& candidate = s_trails[j];
      if (!strcmp(candidate.hex, a.hex)) {
        track = &candidate;
        break;
      }
      if (!candidate.hex[0] || (oldest->hex[0] && candidate.lastSeen < oldest->lastSeen))
        oldest = &candidate;
    }
    if (!track) {
      track = oldest;
      strcpy(track->hex, a.hex);
      track->next = track->count = 0;
    } else if (now - track->lastSeen > TRAIL_GAP_S) {
      // Start a new trail after a long gap in observations.
      track->next = track->count = 0;
    }
    track->lastSeen = now;
    const int latest = (track->next + TRAIL_POINTS - 1) % TRAIL_POINTS;
    if (track->count && now - track->points[latest].time < TRAIL_SAMPLE_S) continue;
    track->points[track->next] = {a.lat, a.lon, now};
    track->next = (track->next + 1) % TRAIL_POINTS;
    if (track->count < TRAIL_POINTS) track->count++;
  }
}

void ADSB_VisitTrail(const char* hex, void (*visit)(float, float, void*), void* context) {
  const uint32_t duration = Settings_PlaneTrailMin() * 60UL;
  if (!s_trails || !duration || !hex[0]) return;
  for (int i = 0; i < TRAIL_TRACKS; i++) {
    const AircraftTrail& track = s_trails[i];
    if (strcmp(track.hex, hex)) continue;
    const uint32_t now = trailTime();
    int index = track.next;
    for (int j = 0; j < track.count; j++) {
      index = (index + TRAIL_POINTS - 1) % TRAIL_POINTS;
      const TrailPoint& point = track.points[index];
      if (now - point.time > duration) break;
      visit(point.lat, point.lon, context);
    }
    return;
  }
}
