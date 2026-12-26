#include "Touch.h"
#include "Gestures.h"
#include "RadarLayout.h"
#include <cassert>

static TouchData sample;
void Touch_Read(TouchData* out) { *out = sample; }

static void touch(int x, int y, int elapsed = 10) {
  testMillis += elapsed;
  sample = {uint16_t(x), uint16_t(y), 1};
  Gestures_Pump();
}
static void release() {
  testMillis += TOUCH_RELEASE_MS;
  sample = {};
  Gestures_Pump();
}
static Gesture get() {
  Gesture g{};
  Gestures_Take(g, [](int, int y) { return y > 30; });
  return g;
}

int main() {
  touch(240, 18);
  release();
  assert(get().kind == GestureKind::Tap);
  touch(130, 120);
  release();
  assert(get().kind == GestureKind::None && Gestures_TapPending());
  touch(136, 124);
  release();
  assert(get().kind == GestureKind::DoubleTap && !Gestures_TapPending());
  touch(240, 240);
  touch(246, 245, 520);
  release();
  auto hold = get();
  assert(hold.kind == GestureKind::Hold && hold.x == 240);
  touch(350, 240);
  touch(177, 235);
  release();
  auto swipe = get();
  assert(swipe.kind == GestureKind::Horizontal && swipe.direction == 1);
  touch(250, 150);
  touch(251, 300);
  release();
  assert(get().kind == GestureKind::Vertical);
  touch(128, 120);
  Gestures_Clear();
  release();
  assert(get().kind == GestureKind::None && !Gestures_TapPending());
  touch(100, 120);
  release();
  assert(get().kind == GestureKind::None);
  testMillis += TOUCH_DOUBLE_TAP_MS;
  assert(get().kind == GestureKind::Tap);

  // Remote gestures from the web preview enter the same recognizer path.
  assert(!Gestures_Remote(GestureKind::DoubleTap, 10, 10, 0));
  assert(Gestures_Remote(GestureKind::Tap, 240, 20, 0));
  testMillis += 5;
  Gestures_Pump();
  assert(get().kind == GestureKind::Tap);

  assert(Gestures_Remote(GestureKind::Tap, 130, 120, 0));
  assert(Gestures_Remote(GestureKind::Tap, 134, 122, 0));
  testMillis += 5;
  Gestures_Pump();
  assert(get().kind == GestureKind::None && Gestures_TapPending());
  testMillis += 5;
  Gestures_Pump();
  assert(get().kind == GestureKind::DoubleTap && !Gestures_TapPending());

  assert(Gestures_Remote(GestureKind::Horizontal, 300, 240, -1));
  testMillis += 5;
  Gestures_Pump();
  auto remote = get();
  assert(remote.kind == GestureKind::Horizontal && remote.direction == -1);
  assert(Gestures_Remote(GestureKind::Hold, 240, 240, 0));
  testMillis += 5;
  Gestures_Pump();
  remote = get();
  assert(remote.kind == GestureKind::Hold && remote.x == 240 && remote.y == 240);

  // Clearing the screen also drops gestures still waiting in the queue.
  assert(Gestures_Remote(GestureKind::Tap, 100, 100, 0));
  Gestures_Clear();
  testMillis += 5;
  Gestures_Pump();
  assert(get().kind == GestureKind::None);

  assert(RadarLayout_Density(0, 8).showRunways);
  assert(!RadarLayout_Density(0, 9).showRunways);
  assert(RadarLayout_Density(0, 15).showLogos);
  assert(!RadarLayout_Density(0, 16).showLogos);
  assert(RadarLayout_Density(0, 25).ordinaryLabels == 15);
  assert(RadarLayout_Density(0, 26).ordinaryLabels == 8);
  assert(RadarLayout_Density(0, 40).ordinaryLabels == 8);
  assert(RadarLayout_Density(0, 41).ordinaryLabels == 0);
  assert(RadarLayout_Density(1, 1).ordinaryLabels == 0);
  assert(RadarLayout_Density(4, 90).ordinaryLabels == ADSB_MAX);
  RadarLabelHistory history;
  RadarLabelPlacement result{};
  const RadarLabelAnchor anchor{240, 240, 20};
  assert(RadarLayout_ClaimLabel(anchor, 60, 16, RADAR_LABEL_NO_SLOT,
    [](int, int y, int, int) { return y < 240; }, result));
  assert(result.slot == 1);
  history.Remember("abc123", result.slot);
  history.EndFrame();
  assert(RadarLayout_ClaimLabel(anchor, 60, 16, history.PreviousSlot("abc123"),
    [](int, int, int, int) { return true; }, result));
  assert(result.slot == 1);
  history.EndFrame();
  assert(history.PreviousSlot("abc123") == RADAR_LABEL_NO_SLOT);
}
