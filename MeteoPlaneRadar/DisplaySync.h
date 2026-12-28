#pragma once
#include <atomic>

// Flash operations can stall PSRAM reads used by the RGB bounce buffers.
// The feed worker only signals; the UI task owns the panel driver.
namespace DisplaySync {
inline std::atomic<bool> savingMap{false};
inline std::atomic<bool> requested{false};

inline void request() { requested.store(true); }
inline bool needed() {
  return requested.exchange(false) || savingMap.load();
}
}
