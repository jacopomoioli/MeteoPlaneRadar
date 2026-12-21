#include "ISSOrbit.h"
#include "TimeUtil.h"
#include <math.h>
#include <initializer_list>
#include <stdlib.h>
#include <string.h>

static constexpr int TRACK_MARGIN_SEC = 3600;
static constexpr int CACHE_SEC = 6 * 3600;
static constexpr int MAX_SAMPLE_GAP_SEC = 300;
static constexpr double RAD = 0.017453292519943295;

bool ISS_ParseUtc(const char* text, double& utc, const char** end) {
  // Read ISO UTC without scanf's optional %n support on embedded libc.
  int fields[6] = {};
  constexpr int WIDTHS[] = {4, 2, 2, 2, 2, 2};
  constexpr char SEPARATORS[] = "--T::";
  for (int i = 0; i < 6; ++i) {
    for (int j = 0; j < WIDTHS[i]; ++j) {
      if (*text < '0' || *text > '9') return false;
      fields[i] = fields[i] * 10 + (*text++ - '0');
    }
    if (i < 5 && *text++ != SEPARATORS[i]) return false;
  }
  if (fields[0] < 2000 || fields[0] > 2099 || fields[1] < 1 || fields[1] > 12 ||
      fields[2] < 1 || fields[2] > 31 || fields[3] > 23 || fields[4] > 59 || fields[5] > 60)
    return false;

  utc = TimeUtil_UtcToEpoch(fields[0], fields[1], fields[2], fields[3], fields[4], fields[5]);
  if (*text == '.') {
    double scale = 0.1;
    while (*++text >= '0' && *text <= '9') {
      utc += (*text - '0') * scale;
      scale *= 0.1;
    }
  }
  if (*text == 'Z') ++text;
  if (end) *end = text;
  return true;
}

bool ISSOrbit::load(char* body, double now) {
  count = 0;
  bool station = false, earth = false, eme2000 = false, utcTime = false;
  double usableStart = 0, usableStop = 0;

  // Scan the metadata and only decode the vectors near now. NASA includes
  // roughly 15 days of data, with a vector approximately every four minutes.
  for (char* line = body; line && *line;) {
    char* next = strchr(line, '\n');
    if (next) *next++ = '\0';
    if (char* cr = strchr(line, '\r')) *cr = '\0';

    if (strcmp(line, "META_START") == 0) {
      // The public file has a single segment. Stop at any segment boundary so
      // interpolation never joins samples from distinct segments.
      if (count) break;
      station = earth = eme2000 = utcTime = false;
      usableStart = usableStop = 0;
    } else if (char* value = strchr(line, '=')) {
      *value++ = '\0';
      size_t keyLen = strlen(line);
      while (keyLen && line[keyLen - 1] == ' ') line[--keyLen] = '\0';
      while (*value == ' ') ++value;
      if (strcmp(line, "OBJECT_ID") == 0) station = strcmp(value, "1998-067-A") == 0;
      else if (strcmp(line, "CENTER_NAME") == 0) earth = strcmp(value, "Earth") == 0;
      else if (strcmp(line, "REF_FRAME") == 0) eme2000 = strcmp(value, "EME2000") == 0;
      else if (strcmp(line, "TIME_SYSTEM") == 0) utcTime = strcmp(value, "UTC") == 0;
      else if (strcmp(line, "USEABLE_START_TIME") == 0) ISS_ParseUtc(value, usableStart);
      else if (strcmp(line, "USEABLE_STOP_TIME") == 0) ISS_ParseUtc(value, usableStop);
    } else if (*line >= '0' && *line <= '9' && station && earth && eme2000 && utcTime) {
      Sample sample;
      const char* vector;
      if (ISS_ParseUtc(line, sample.utc, &vector) &&
          sample.utc >= now - TRACK_MARGIN_SEC &&
          sample.utc >= usableStart && (!usableStop || sample.utc <= usableStop)) {
        if (sample.utc > now + CACHE_SEC || count == CAPACITY) break;
        if (count && sample.utc <= samples[count - 1].utc) return false;
        float* p = sample.position;
        float* v = sample.velocity;
        for (float* components : {p, v}) {
          for (int i = 0; i < 3; ++i) {
            char* next;
            components[i] = strtof(vector, &next);
            if (next == vector) return false;
            vector = next;
          }
        }
        double radius = sqrt(p[0]*p[0] + p[1]*p[1] + p[2]*p[2]);
        double speed = sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
        if (!(radius > 6300 && radius < 8000 && speed > 6 && speed < 9)) return false;
        samples[count++] = sample;
      }
    }
    line = next;
  }
  ISSPosition current;
  return position(now, current);
}

bool ISSOrbit::position(double utc, ISSPosition& out) const {
  if (count < 2 || utc < samples[0].utc || utc > end()) return false;
  size_t lo = 0, hi = count - 1;
  while (hi - lo > 1) {
    const size_t mid = (lo + hi) / 2;
    if (utc < samples[mid].utc) hi = mid;
    else lo = mid;
  }
  const Sample& a = samples[lo];
  const Sample& b = samples[hi];
  const double dt = b.utc - a.utc;
  if (dt <= 0 || dt > MAX_SAMPLE_GAP_SEC) return false;

  // Cubic Hermite interpolation in EME2000 using the published velocities.
  const double u = (utc - a.utc) / dt;
  const double u2 = u * u, u3 = u2 * u;
  double p[3];
  for (int i = 0; i < 3; ++i) {
    p[i] = (2*u3 - 3*u2 + 1) * a.position[i] + (u3 - 2*u2 + u) * dt * a.velocity[i]
         + (-2*u3 + 3*u2) * b.position[i] + (u3 - u2) * dt * b.velocity[i];
  }

  // IAU 1976 precession and GMST82. UTC approximates UT1 for this map.
  // Nutation and polar motion are below the resolution of the display.
  const double days = (utc - 946728000.0) / 86400.0;  // since J2000 noon
  const double t = days / 36525.0;
  const double zeta = t * (2306.2181 + t * (0.30188 + t * 0.017998)) * RAD / 3600;
  const double z = t * (2306.2181 + t * (1.09468 + t * 0.018203)) * RAD / 3600;
  const double theta = t * (2004.3109 + t * (-0.42665 - t * 0.041833)) * RAD / 3600;
  const double x1 = cos(zeta)*p[0] - sin(zeta)*p[1];
  const double y1 = sin(zeta)*p[0] + cos(zeta)*p[1];
  const double x2 = cos(theta)*x1 - sin(theta)*p[2];
  const double z2 = sin(theta)*x1 + cos(theta)*p[2];
  const double gmst = 280.46061837 + 360.98564736629*days + t*t*(0.000387933 - t/38710000);
  out.longitude = remainder((atan2(y1, x2) + z) / RAD - gmst, 360.0);

  // Bowring's geodetic latitude and altitude on the WGS84 ellipsoid.
  constexpr double A = 6378.137, B = 6356.752314245;
  constexpr double E2 = 1 - (B*B)/(A*A), EP2 = (A*A)/(B*B) - 1;
  const double r = hypot(x2, y1);
  const double beta = atan2(A*z2, B*r);
  const double sb = sin(beta), cb = cos(beta);
  const double lat = atan2(z2 + EP2*B*sb*sb*sb, r - E2*A*cb*cb*cb);
  const double sl = sin(lat);
  out.latitude = lat / RAD;
  out.altitudeKm = r*cos(lat) + z2*sl - A*sqrt(1 - E2*sl*sl);
  return true;
}
