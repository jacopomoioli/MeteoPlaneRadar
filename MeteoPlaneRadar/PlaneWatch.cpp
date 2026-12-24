// =============================================================================
//  MeteoPlaneRadar
//  Aircraft-nearby watch - see PlaneWatch.h.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "PlaneWatch.h"
#include "ADSB.h"
#include "Settings.h"
#include "Config.h"
#include "Status.h"
#include "Geo.h"
#include <WiFi.h>
#include <string.h>

static unsigned long s_next = 15000;      // after the boot settles

struct Seen { char hex[8]; unsigned long at; };
static Seen s_seen[PLANE_ALERT_MEMORY];
static int  s_seenPos = 0;

static bool seenRecently(const char* hex) {
  const unsigned long now = millis();
  for (const Seen& s : s_seen)
    if (s.hex[0] && strcmp(s.hex, hex) == 0 && now - s.at < PLANE_ALERT_FORGET_MS) return true;
  return false;
}
static void remember(const char* hex) {
  Seen& s = s_seen[s_seenPos];
  strncpy(s.hex, hex, sizeof(s.hex) - 1);
  s.hex[sizeof(s.hex) - 1] = '\0';
  s.at = millis();
  s_seenPos = (s_seenPos + 1) % PLANE_ALERT_MEMORY;
}

// The radius worth asking for: the alert circle, or the window if it reaches
// further.
static float watchRadiusKm() {
  float r = 5.0f;
  if (Settings_PlaneAlert()) {
    r = max(r, (float)Settings_PlaneAlertKm());
    if (Settings_WindowOn()) r = max(r, (float)Settings_WindowKm());
  }
  if (Settings_SquawkAlert() && Settings_BuzzerSquawk()) {
    constexpr float ranges[] = PLANE_RANGES_KM;
    constexpr uint8_t lastRange = sizeof(ranges) / sizeof(ranges[0]) - 1;
    r = max(r, ranges[min(Settings_PlaneRange(), lastRange)]);
  }
  return r;
}

struct AlertFilter {
  double lat, lon;
  uint16_t nearKm, windowKm, width, azimuth, low, high;
  bool window, callsign;

  bool operator==(const AlertFilter& f) const {
    return lat == f.lat && lon == f.lon && nearKm == f.nearKm && windowKm == f.windowKm &&
           width == f.width && azimuth == f.azimuth && low == f.low && high == f.high &&
           window == f.window && callsign == f.callsign;
  }

  bool passes(const Aircraft& a) const {
    if (callsign && !a.callsign[0]) return false;
    return (low == 0 && high >= 60000) || a.altFt <= 0 ||
           (a.altFt >= low && a.altFt <= high);
  }
};

void PlaneWatch_Tick(bool planesShowing) {
  const bool nearby = Settings_PlaneAlert();
  const bool squawk = Settings_SquawkAlert() && Settings_BuzzerSquawk();
  if (!nearby && !squawk) return;
  if (planesShowing) return;                        // the screen fetches itself
  const unsigned long now = millis();
  if ((long)(now - s_next) < 0) return;
  if (WiFi.status() != WL_CONNECTED) { s_next = now + PLANE_WATCH_PERIOD_MS; return; }

  ADSB_Request(Settings_Lat(), Settings_Lon(), watchRadiusKm(), [](bool ok) {
    s_next = millis() + (ok ? PLANE_WATCH_PERIOD_MS : PLANE_WATCH_PERIOD_MS * 2);
    if (ok) Status_Set(ST_PLANEWATCH, "OK, %d within %.0f km", ADSB_Count(), watchRadiusKm());
    else    Status_Set(ST_PLANEWATCH, "retry in %lu s", ADSB_PauseLeftMs() / 1000UL);
  });
}

bool PlaneWatch_Take(char* hex, size_t hexCap, float* km, bool* inWindow) {
  if (!Settings_PlaneAlert()) return false;
  // An aircraft from data a minute old is no longer where the list says - an
  // alert would point at an empty patch of sky.
  if (ADSB_DataStale()) return false;
  const AlertFilter filter{
    Settings_Lat(), Settings_Lon(), Settings_PlaneAlertKm(), Settings_WindowKm(),
    Settings_WindowWidth(), Settings_WindowAz(), Settings_AltMinFt(), Settings_AltMaxFt(),
    Settings_WindowOn(), Settings_OnlyWithCallsign()
  };
  static AlertFilter lastFilter{};
  static uint32_t lastRevision;
  static bool checked = false;
  static unsigned long checkedAt, recheckAfter;
  const auto now = millis();
  const auto revision = ADSB_Revision();
  if (checked && revision == lastRevision && filter == lastFilter &&
      now - checkedAt < recheckAfter) return false;

  const Aircraft* list = ADSB_List();
  const int n = ADSB_Count();
  const double eastKm = 111.0 * cos(filter.lat * 0.017453292519943);
  const float near2 = (float)filter.nearKm * filter.nearKm;
  const float window2 = (float)filter.windowKm * filter.windowKm;
  // Skip aircraft already shown so one parked in the window does not
  // block alerts for everyone else.
  int best = -1;
  bool bestIsWin = false;
  float best2 = 1e9f;
  for (int i = 0; i < n; i++) {
    const Aircraft& a = list[i];
    if (a.onGround || !a.hex[0] || !filter.passes(a) || seenRecently(a.hex)) continue;
    const float dx = (a.lon - filter.lon) * eastKm;
    const float dy = (a.lat - filter.lat) * 111.0;
    const float d2 = dx * dx + dy * dy;
    bool w = false;
    if (filter.window && d2 <= window2) {
      const float bearing = atan2f(dx, dy) * 57.2957795f;
      w = Geo_AngleDiff(bearing, filter.azimuth) <= filter.width * 0.5f;
    }
    if (!w && d2 > near2) continue;
    if (best < 0 || (w && !bestIsWin) || (w == bestIsWin && d2 < best2)) {
      best = i;
      bestIsWin = w;
      best2 = d2;
    }
  }
  checked = best < 0;
  if (checked) {
    lastFilter = filter;
    lastRevision = revision;
    checkedAt = now;
    recheckAfter = ADSB_STALE_MS;
    for (const Seen& entry : s_seen) {
      const auto age = now - entry.at;
      if (entry.hex[0] && age < PLANE_ALERT_FORGET_MS)
        recheckAfter = min(recheckAfter, PLANE_ALERT_FORGET_MS - age);
    }
    return false;
  }
  strncpy(hex, list[best].hex, hexCap - 1);
  hex[hexCap - 1] = '\0';
  if (km) *km = sqrtf(best2);
  if (inWindow) *inWindow = bestIsWin;
  remember(list[best].hex);
  return true;
}
