#include "Touch.h"
#include "Gestures.h"
#include "LauncherWheel.h"
#include "ScreenLauncher.h"
#include "RadarLayout.h"
#include <cassert>
#include <initializer_list>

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

static void checkLauncherWheel() {
  static_assert(ScreenLauncher_InTopBand(0) && ScreenLauncher_InTopBand(79));
  static_assert(!ScreenLauncher_InTopBand(-1) && !ScreenLauncher_InTopBand(80));
  using namespace LauncherWheel;
  assert(Sector::At(0, 1).Contains(0, OuterRadius));
  for (int count = 2; count <= 9; ++count) {
    const Sector top = Sector::At(0, count);
    assert(top.content.x == 0 && top.content.y == -ContentRadius);
    assert(!top.Contains(0, 1 - InnerRadius));
    assert(top.Contains(0, -InnerRadius));
    assert(top.Contains(0, -OuterRadius));
    assert(!top.Contains(0, -OuterRadius - 1));
    if (count > 2) {
      assert(Sector::At(1, count).content.x > 0);
      assert(Sector::At(count - 1, count).content.x < 0);
    }

    for (int index = 0; index < count; ++index) {
      const Sector sector = Sector::At(index, count);
      for (int other = 0; other < count; ++other) {
        assert(Sector::At(other, count).Contains(sector.content.x, sector.content.y) ==
               (index == other));
      }

      // Both neighbors leave a black separator across the full annular width.
      const Sector next = Sector::At((index + 1) % count, count);
      for (int radius : {InnerRadius + 1, ContentRadius, OuterRadius - 1}) {
        const int x = (int)lroundf(-sector.endY * radius);
        const int y = (int)lroundf(sector.endX * radius);
        assert(!sector.Contains(x, y));
        assert(!next.Contains(x, y));
      }

      // Check the largest built-in size-2 label widths (AA fonts are narrower)
      // in every position; screen ordering is configurable.
      const int topSingle = ContentTop(sector, 1, 16);
      const int topDouble = ContentTop(sector, 2, 16);
      for (int iconTop : {topSingle, topDouble}) {
        assert(sector.FitsRect(sector.content.x - IconSize / 2, iconTop,
                               IconSize, IconSize, 6));
      }
      const int singleLabel = topSingle + IconSize + IconGap;
      const int doubleLabel = topDouble + IconSize + IconGap;
      if (count <= 7) {
        assert(sector.FitsRect(sector.content.x - 48, singleLabel, 96, 16, 6));  // Settings
      } else {
        // Eight wedges fit the smooth font; longer names in nine, and the
        // pixel font, drop to size 1.
        if (count == 8) assert(sector.FitsRect(sector.content.x - 40, singleLabel, 80, 16, 6));
        const int smallLabel = ContentTop(sector, 1, 8) + IconSize + IconGap;
        assert(sector.FitsRect(sector.content.x - 24, smallLabel, 48, 8, 6));
      }
      if (count <= 8) {
        assert(sector.FitsRect(sector.content.x - 42, doubleLabel, 84, 16, 6));  // Weather
        assert(sector.FitsRect(sector.content.x - 30, doubleLabel + 16 + LineGap,
                               60, 16, 6));  // radar
      } else {
        const int smallLabel = ContentTop(sector, 2, 8) + IconSize + IconGap;
        assert(sector.FitsRect(sector.content.x - 21, smallLabel, 42, 8, 6));
        assert(sector.FitsRect(sector.content.x - 15, smallLabel + 8 + LineGap, 30, 8, 6));
      }
    }
  }
}

int main() {
  checkLauncherWheel();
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

  // A browser single tap is already classified, even at a double-tap target.
  uint32_t ticket = 0;
  assert(!Gestures_Remote({GestureKind::None, 10, 10, 0}, ticket));
  assert(Gestures_Remote({GestureKind::Tap, 130, 120, 0}, ticket));
  assert(Gestures_RemotePending(ticket));
  assert(get().kind == GestureKind::Tap && !Gestures_TapPending());
  assert(Gestures_RemotePending(ticket));  // dispatch can still change this loop's frame
  Gestures_Pump();
  assert(!Gestures_RemotePending(ticket));

  // Arrival and dispatch latency cannot change a browser tap pair.
  assert(Gestures_Remote({GestureKind::DoubleTap, 134, 122, 0}, ticket, 130, 120));
  testMillis += 2 * TOUCH_DOUBLE_TAP_MS;
  assert(get().kind == GestureKind::DoubleTap && !Gestures_TapPending());
  Gestures_Pump();
  assert(!Gestures_RemotePending(ticket));

  // Where no double tap is supported, dispatch both and settle after the second.
  assert(Gestures_Remote({GestureKind::DoubleTap, 244, 22, 0}, ticket, 240, 20));
  auto remote = get();
  assert(remote.kind == GestureKind::Tap && remote.x == 240);
  Gestures_Pump();
  assert(Gestures_RemotePending(ticket));
  remote = get();
  assert(remote.kind == GestureKind::Tap && remote.x == 244);
  Gestures_Pump();
  assert(!Gestures_RemotePending(ticket));

  assert(Gestures_Remote({GestureKind::Horizontal, 300, 240, -1}, ticket));
  remote = get();
  assert(remote.kind == GestureKind::Horizontal && remote.direction == -1);
  assert(Gestures_Remote({GestureKind::Hold, 240, 240, 0}, ticket));
  touch(240, 20);
  assert(get().kind == GestureKind::None && Gestures_RemotePending(ticket));
  release();
  assert(get().kind == GestureKind::Tap && Gestures_RemotePending(ticket));
  remote = get();
  assert(remote.kind == GestureKind::Hold && remote.x == 240 && remote.y == 240);
  Gestures_Pump();
  assert(!Gestures_RemotePending(ticket));

  // Clearing the screen also drops gestures still waiting in the queue.
  assert(Gestures_Remote({GestureKind::Tap, 100, 100, 0}, ticket));
  Gestures_Clear();
  Gestures_Pump();
  assert(get().kind == GestureKind::None && !Gestures_RemotePending(ticket));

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
