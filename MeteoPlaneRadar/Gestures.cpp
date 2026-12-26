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

// The browser groups taps before they enter the queue, so network delays never
// enter the glass recognizer's clock. The queue stays on the drawing loop.
constexpr int kRemoteQueueSize = 8;
struct RemoteGesture {
  Gesture gesture;
  int firstX, firstY;
};
static RemoteGesture s_remote[kRemoteQueueSize]{};
static uint8_t s_remoteHead = 0;
static uint8_t s_remoteCount = 0;
static uint32_t s_remoteIssued = 0;
static uint32_t s_remoteCompleted = 0;
static uint32_t s_remoteDrawn = 0;

bool Gestures_Remote(const Gesture& gesture, uint32_t& ticket, int firstX, int firstY) {
  if (gesture.kind == GestureKind::None || s_remoteCount >= kRemoteQueueSize) return false;
  const uint8_t tail = (s_remoteHead + s_remoteCount) % kRemoteQueueSize;
  s_remote[tail] = {gesture, firstX, firstY};
  ++s_remoteCount;
  ticket = ++s_remoteIssued;
  return true;
}

bool Gestures_RemotePending(uint32_t ticket) {
  // Outstanding tickets are consecutive, including across uint32_t wrap.
  return ticket - s_remoteDrawn - 1 < s_remoteIssued - s_remoteDrawn;
}

static bool nearTap(int x, int y, int firstX, int firstY) {
  const int dx = x - firstX;
  const int dy = y - firstY;
  return dx * dx + dy * dy <= TOUCH_DOUBLE_TAP_RADIUS * TOUCH_DOUBLE_TAP_RADIUS;
}

static bool takeRemote(Gesture& gesture, bool (*doubleTapAt)(int, int)) {
  if (s_down || s_remoteCount == 0) return false;
  RemoteGesture& entry = s_remote[s_remoteHead];
  gesture = entry.gesture;
  if (gesture.kind == GestureKind::DoubleTap &&
      (!nearTap(gesture.x, gesture.y, entry.firstX, entry.firstY) ||
       !doubleTapAt(entry.firstX, entry.firstY) || !doubleTapAt(gesture.x, gesture.y))) {
    // Let each tap act normally outside a double-tap target.
    gesture = {GestureKind::Tap, entry.firstX, entry.firstY, 0};
    entry.gesture.kind = GestureKind::Tap;
    return true;
  }
  s_remoteHead = (s_remoteHead + 1) % kRemoteQueueSize;
  --s_remoteCount;
  ++s_remoteCompleted;
#if TOUCH_DEBUG
  const char* names[] = {"ignored", "tap", "double tap", "hold", "horizontal", "vertical"};
  Serial.printf("TOUCH: remote (%d,%d) -> %s\n", gesture.x, gesture.y, names[(uint8_t)gesture.kind]);
#endif
  return true;
}

void Gestures_Pump() {
  // The previous loop's input and screen redraw have both finished. A preview
  // request must wait until here even for actions that draw in the screen tick.
  s_remoteDrawn = s_remoteCompleted;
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

  // Both controllers can skip samples mid-drag. Require continuous silence.
  if (!s_down || now - s_lastSeen < TOUCH_RELEASE_MS) return;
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
  return pressed - s_tap.released <= TOUCH_DOUBLE_TAP_MS &&
         nearTap(x, y, s_tap.gesture.x, s_tap.gesture.y);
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

  if (ready.kind == GestureKind::None) return takeRemote(gesture, doubleTapAt);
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
  s_remoteCompleted = s_remoteIssued;
  s_ignoreContact = s_down;  // a held finger must lift before acting on the new screen
}
