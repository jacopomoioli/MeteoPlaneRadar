#pragma once
// Platform types used by the host tests.
#include <stdint.h>
#include <stddef.h>
#include <algorithm>
#include <array>
#include <string>
#include <cstring>
using String = std::string;
using std::min;
using std::max;
inline unsigned long testMillis = 10000;
inline unsigned long millis() { return testMillis; }
struct TestSerial {
  template<class... Args> void printf(const char*, Args...) {}
  void println(const char*) {}
};
inline TestSerial Serial;
