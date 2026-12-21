#pragma once
#include <stddef.h>

struct ISSPosition {
  double latitude;
  double longitude;
  double altitudeKm;
};

bool ISS_ParseUtc(const char* text, double& utc, const char** end = nullptr);

// A working window of NASA's CCSDS OEM. The mutable, NUL-terminated body is
// split in place. Times are Unix UTC seconds and state vectors use km and km/s.
class ISSOrbit {
public:
  bool load(char* body, double now);
  bool position(double utc, ISSPosition& out) const;
  double end() const { return count ? samples[count - 1].utc : 0; }

private:
  struct Sample {
    double utc;
    float position[3];
    float velocity[3];
  };
  static constexpr size_t CAPACITY = 128;
  Sample samples[CAPACITY];
  size_t count = 0;
};
