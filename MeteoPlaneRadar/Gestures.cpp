#include <Arduino.h>
#include "Config.h"
#include "Gestures.h"
#include "Touch.h"

struct CapturedGesture {
  Gesture gesture;
  unsigned long pressed, released;
};

static CapturedGesture s_ready{};
static CapturedGesture s_tap{};
static bool s_down = false;
static bool s_ignoreContact = false;
static int s_startX, s_startY, s_lastX, s_lastY;
static int s_travelX, s_travelY;
static unsigned long s_started, s_lastSeen, s_lastPump;

// Gestures sent from the web preview. The handler only pushes and Gestures_Pump
// injects one when the real glass is quiet, so the existing double-tap logic
// and dispatchTouch() see them exactly as if a finger had produced them.
constexpr int kRemoteQueueSize = 8;
struct RemoteGesture {
  GestureKind kind;
  int16_t x, y;
  int8_t dir;
};
static RemoteGesture s_remote[kRemoteQueueSize]{};
static uint8_t s_remoteHead = 0;
static uint8_t s_remoteCount = 0;

bool Gestures_Remote(GestureKind kind, int x, int y, int dir) {
  if (kind != GestureKind::Tap && kind != GestureKind::Hold &&
      kind != GestureKind::Horizontal && kind != GestureKind::Vertical) return false;
  if (s_remoteCount >= kRemoteQueueSize) return false;
  const uint8_t tail = (s_remoteHead + s_remoteCount) % kRemoteQueueSize;
  s_remote[tail] = {kind, (int16_t)x, (int16_t)y, (int8_t)dir};
  ++s_remoteCount;
  return true;
}

static void pumpRemote(unsigned long now) {
  if (s_down || s_ready.gesture.kind != GestureKind::None || s_remoteCount == 0) return;
  const RemoteGesture& g = s_remote[s_remoteHead];
  Gesture result{g.kind, g.x, g.y, g.dir};
  s_remoteHead = (s_remoteHead + 1) % kRemoteQueueSize;
  --s_remoteCount;
#if TOUCH_DEBUG
  const char* names[] = {"ignored", "tap", "double tap", "hold", "horizontal", "vertical"};
  Serial.printf("TOUCH: remote (%d,%d) -> %s\n", result.x, result.y, names[(uint8_t)result.kind]);
#endif
  s_ready = {result, now, now};
}

void Gestures_Pump() {
  const unsigned long now = millis();
  if (now - s_lastPump < 5) return;
  s_lastPump = now;

  TouchData touch;
  Touch_Read(&touch);
  if (touch.points > 0) {
    if (!s_down) {
      s_down = true;
      s_startX = touch.x;
      s_startY = touch.y;
      s_started = now;
      s_travelX = s_travelY = 0;
    }
    s_lastX = touch.x;
    s_lastY = touch.y;
    s_lastSeen = now;
    const int travelX = abs(s_lastX - s_startX);
    const int travelY = abs(s_lastY - s_startY);
    if (travelX > s_travelX) s_travelX = travelX;
    if (travelY > s_travelY) s_travelY = travelY;
    return;
  }

  if (!s_down) {
    pumpRemote(now);
    return;
  }

  // Both controllers can skip samples mid-drag. Require continuous silence.
  if (now - s_lastSeen < TOUCH_RELEASE_MS) return;
  s_down = false;
  if (s_ignoreContact) {
    s_ignoreContact = false;
    return;
  }
  const int dx = s_lastX - s_startX;
  const int dy = s_lastY - s_startY;
  const unsigned long duration = s_lastSeen - s_started;
  Gesture result{GestureKind::None, s_lastX, s_lastY, 0};
  if (duration <= 700 && abs(dy) >= 70 && abs(dx) <= 90 && abs(dy) > abs(dx)) {
    result.kind = GestureKind::Vertical;
    result.direction = dy < 0 ? +1 : -1;
  } else if (duration <= 700 && abs(dx) >= 70 && abs(dy) <= 90) {
    result.kind = GestureKind::Horizontal;
    result.direction = dx < 0 ? +1 : -1;
  } else if (s_travelX < 60 && s_travelY < 60) {
    result.kind = duration >= 500 ? GestureKind::Hold : GestureKind::Tap;
    // A hold targets what the user originally put their finger on.
    if (result.kind == GestureKind::Hold) {
      result.x = s_startX;
      result.y = s_startY;
    }
  }

#if TOUCH_DEBUG
  const char* names[] = {"ignored", "tap", "double tap", "hold", "horizontal", "vertical"};
  Serial.printf("TOUCH: start=(%d,%d) end=(%d,%d) dx=%d dy=%d %lums -> %s\n",
                s_startX, s_startY, s_lastX, s_lastY, dx, dy, duration, names[(uint8_t)result.kind]);
#endif

  if (result.kind != GestureKind::None) s_ready = {result, s_started, s_lastSeen};
}

static bool nearFirstTap(int x, int y, unsigned long pressed) {
  const int dx = x - s_tap.gesture.x;
  const int dy = y - s_tap.gesture.y;
  return pressed - s_tap.released <= TOUCH_DOUBLE_TAP_MS &&
         dx * dx + dy * dy <= TOUCH_DOUBLE_TAP_RADIUS * TOUCH_DOUBLE_TAP_RADIUS;
}

bool Gestures_Take(Gesture& gesture, bool (*doubleTapAt)(int, int)) {
  const Gesture& ready = s_ready.gesture;
  if (Gestures_TapPending()) {
    if (ready.kind == GestureKind::Tap) {
      if (doubleTapAt(ready.x, ready.y) && nearFirstTap(ready.x, ready.y, s_ready.pressed)) {
        gesture = ready;
        gesture.kind = GestureKind::DoubleTap;
        s_ready = {};
        s_tap = {};
        return true;
      }
      // A second tap elsewhere is a new gesture. Deliver the first tap now.
    } else if (ready.kind == GestureKind::None) {
      if (millis() - s_tap.released < TOUCH_DOUBLE_TAP_MS) return false;
      if (s_down && nearFirstTap(s_startX, s_startY, s_started)) return false;
    } else {
      s_tap = {};   // a swipe or hold takes precedence over an unresolved tap
    }
    if (Gestures_TapPending()) {
      gesture = s_tap.gesture;
      s_tap = {};
      return true;
    }
  }

  if (ready.kind == GestureKind::None) return false;
  if (ready.kind == GestureKind::Tap && doubleTapAt(ready.x, ready.y)) {
    s_tap = s_ready;
    s_ready = {};
    return false;
  }
  gesture = ready;
  s_ready = {};
  return true;
}

bool Gestures_TapPending() { return s_tap.gesture.kind == GestureKind::Tap; }

void Gestures_Clear() {
  s_ready = {};
  s_tap = {};
  s_remoteHead = s_remoteCount = 0;  // no stale remote gesture on the new screen
  s_ignoreContact = s_down;  // a held finger must lift before acting on the new screen
}
