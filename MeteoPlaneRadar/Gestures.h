#pragma once
#include <stdint.h>

enum class GestureKind : uint8_t { None, Tap, DoubleTap, Hold, Horizontal, Vertical };

struct Gesture {
  GestureKind kind;
  int x, y;
  int direction;   // +1 for left/up, -1 for right/down
};

// Capture only; safe to call while a transfer owns the drawing task.
void Gestures_Pump();
// The predicate opts specific tap targets into double-tap detection. All
// other taps are delivered immediately, without a double-tap delay.
bool Gestures_Take(Gesture& gesture, bool (*doubleTapAt)(int, int));
bool Gestures_TapPending();
// The browser resolves tap timing before sending. For a double-tap candidate,
// firstX/firstY identify the first tap; the screen still decides what it accepts.
bool Gestures_Remote(const Gesture& gesture, uint32_t& ticket, int firstX = 0, int firstY = 0);
bool Gestures_RemotePending(uint32_t ticket);
void Gestures_Clear();
