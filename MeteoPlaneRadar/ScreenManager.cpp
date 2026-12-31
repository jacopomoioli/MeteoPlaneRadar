// Screen navigation and alert lifecycle. Petr / chiptron.cz and contributors.
#include "ScreenManager.h"
#include "ScreenRegistry.h"
#include "ScreenLauncher.h"
#include "ScreenSchedule.h"
#include "Gestures.h"
#include "ScreenPlanes.h"
#include "ScreenWeather.h"
#include "ScreenChatGPT.h"
#include "ScreenStarship.h"
#include "StarshipData.h"
#include "BambuPrinter.h"
#include "ADSB.h"
#include "NightMode.h"
#include "PlaneWatch.h"
#include "StormWatch.h"
#include "WebConfig.h"
#include "Settings.h"
#include "UI.h"
#include "Display_ST7701.h"
#include <cstring>

static int s_screen = SCREEN_PLANES_I;
static unsigned long s_touchPauseUntil = 0;   // auto-cycling paused until this

// How long a deliberate gesture holds the cycling off. Scaled to the cycling
// interval and clamped at both ends - see the note in Config.h.
static unsigned long autoRotatePauseMs() {
  const uint16_t secs = ScreenSchedule_Seconds(s_screen, Settings_AutoRotateSec());
  if (secs == 0) return 0;
  unsigned long p = (unsigned long)secs * 1000UL * AUTO_ROTATE_PAUSE_FACTOR;
  if (p < AUTO_ROTATE_PAUSE_MIN_MS) p = AUTO_ROTATE_PAUSE_MIN_MS;
  if (p > AUTO_ROTATE_PAUSE_MAX_MS) p = AUTO_ROTATE_PAUSE_MAX_MS;
  return p;
}

// =============================================================================
//  Screen manager
//
//  Disabled screens are skipped by the launcher, step navigation and automatic
//  cycling. Settings is always reachable; storm watch and aircraft alerts
//  can temporarily make their screens visible.
// =============================================================================

static int orderStep(int idx, int dir) {
  for (uint8_t order = 0; order < SCREEN_N; ++order) {
    if (ScreenAt(order).id == idx) return ScreenAt((order + dir + SCREEN_N) % SCREEN_N).id;
  }
  return ScreenAt(0).id;
}

// --- Aircraft-nearby alert state (0.8.0) ---
// While it runs, the aircraft screen is on display for a few seconds with the
// triggering aircraft's detail open; then the screen it interrupted comes back.
static bool          s_alertOn = false;
static unsigned long s_alertUntil = 0;
static int           s_alertReturn = -1;

// What is actually on the display, for the web status page.
// Settings_Screen() only follows the user's own choices (it is what is restored
// at boot), not the automatic cycling or an alert.
int  MPR_CurrentScreen() { return s_screen; }

// Reachable at all: has a dot, a long press stops on it. 0.8.0 adds two ways
// for a screen that is switched off to turn up anyway - the weather radar
// while a storm is near (when the user asked for that), and the aircraft
// screen for the length of an alert.
// With the date or live option selected, the screen is only shown while the
// next calendar entry has a defined date or an ongoing launch is followed.
static bool starshipAllowed() {
  const uint8_t mode = Settings_StarshipShow();
  if (mode == STARSHIP_SHOW_DATE) return StarshipLaunches_HasDate(StarshipData_Launches());
  if (mode == STARSHIP_SHOW_LIVE) return StarshipData_Live() != nullptr;
  return true;
}

// With the active-only option on, the printer screen is hidden while the
// printer is idle, finished, failed or disconnected.
static bool printerAllowed() {
  return !Settings_PrinterActiveOnly() || BambuPrinter_Active();
}

static bool screenVisible(int i) {
  if (i == SCREEN_STARSHIP_I && !starshipAllowed()) return false;
  if (i == SCREEN_PRINTER_I && !printerAllowed()) return false;
  if (Settings_ScreenEnabled((uint8_t)i)) return true;
  if (i == SCREEN_METEO_I && Settings_StormOnly() && StormWatch_Active()) return true;
  if (i == SCREEN_PLANES_I && s_alertOn) return true;
  return false;
}

// Part of the AUTOMATIC cycling. Narrower than visible: with "radar only when
// a storm is coming" the weather screen is skipped while the sky is clear even
// though a long press still reaches it, and with the aircraft alert on, the
// aircraft screen only ever appears through the alert.
static bool inRotation(int i) {
  if (i == SCREEN_SETTINGS_I) return false;
  if (i == SCREEN_STARSHIP_I && !starshipAllowed()) return false;
  if (i == SCREEN_PRINTER_I && !printerAllowed()) return false;
  if (i == SCREEN_METEO_I && Settings_StormOnly()) return StormWatch_Active();
  if (i == SCREEN_PLANES_I && Settings_PlaneAlert()) return false;
  return Settings_ScreenEnabled((uint8_t)i);
}

static int visibleList(int* out) {
  int n = 0;
  for (uint8_t order = 0; order < SCREEN_N; ++order) {
    const int id = ScreenAt(order).id;
    if (screenVisible(id)) out[n++] = id;
  }
  return n;
}

static int firstVisible() {
  int visible[SCREEN_N];
  return visibleList(visible) ? visible[0] : SCREEN_SETTINGS_I;
}

// --- Hiding the dots (0.9.1) --------------------------------------------------
// With Settings_DotsHideSec() set, the dots show after a switch or a touch and
// go away that many seconds later. Every screen redraws in full and reserves
// the band under the dots, so hiding them is simply drawing without them - no
// partial repaint, nothing for a screen to fill in.
//   - the Settings screen keeps them: that is where the user finds their way
//   - an aircraft alert brings up the radar without dots
//   - at night the automatic cycling switches without them; a long press, the
//     web remote or a touch still shows them
static bool          s_dotsOn = true;     // shown since s_dotsSince
static unsigned long s_dotsSince = 0;
static bool          s_dotsAuto = false;  // the next enterActive() is the cycling
static int           s_drawnNavigation[SCREEN_N];
static int           s_drawnNavigationCount = 0;

static void dotsShow(bool on) { s_dotsOn = on; s_dotsSince = millis(); }

static bool dotsWanted(int n) {
  if (n <= 1) return false;              // one screen - a single dot says nothing
  if (s_screen == SCREEN_PLANES_I && ScreenPlanes_PhotoExpanded()) return false;
  const uint8_t hide = Settings_DotsHideSec();
  if (hide == 0) return true;
  if (s_screen == SCREEN_SETTINGS_I) return true;
  return s_dotsOn && (millis() - s_dotsSince) < (unsigned long)hide * 1000UL;
}

static int navigationList(int* visible) {
  const int count = visibleList(visible);
  return ScreenLauncher_Open() || dotsWanted(count) ? count : 0;
}

static void drawActive() {
  s_drawnNavigationCount = navigationList(s_drawnNavigation);
  if (ScreenLauncher_Open()) {
    ScreenLauncher_Draw(s_drawnNavigation, s_drawnNavigationCount, s_screen);
  } else {
    ScreenById(s_screen)->draw();
    if (s_drawnNavigationCount) {
      ScreenDots_Draw(s_drawnNavigation, s_drawnNavigationCount, s_screen);
    }
  }
  gfx->flush();    // hand the framebuffer over; Canvas16 switches to the other
}

// Redraw when the dots time out or the set of available screens changes.
static void dotsTick() {
  int visible[SCREEN_N];
  const int count = navigationList(visible);
  if (count != s_drawnNavigationCount ||
      memcmp(visible, s_drawnNavigation, count * sizeof(visible[0])) != 0) drawActive();
}

static void enterActive() {
  // A switch shows the dots - unless it is the night-time cycling.
  dotsShow(!(s_dotsAuto && Settings_IsNight()));
  s_dotsAuto = false;
  ScreenLauncher_Show(LauncherPanel::None);
  Gestures_Clear();
  const auto* screen = ScreenById(s_screen);
  if (screen->enter) screen->enter();
  drawActive();
}

// Used by the launcher and the web remote control. Keep the saved choice a
// stable ID, regardless of the screen's position in the launcher.
static bool gotoScreen(int idx) {
  if (!ScreenById(idx) || !screenVisible(idx) || idx == s_screen) return false;
  s_screen = idx;
  Settings_SetScreen((uint8_t)s_screen);
  Serial.printf("Screen: %d\n", s_screen);
  enterActive();
  return true;
}

// dir -1 = previous, +1 = next. Walks over disabled screens; the guard stops it
// looping forever if somehow nothing is enabled at all.
static bool switchScreen(int dir) {
  int next = s_screen;
  for (int guard = 0; guard < SCREEN_N; guard++) {
    next = orderStep(next, dir);
    if (screenVisible(next)) break;
  }
  return gotoScreen(next);
}

static bool activeTick() {
  return ScreenById(s_screen)->tick();
}

static void activeChangeRange(int dir) {
  const auto changeRange = ScreenById(s_screen)->changeRange;
  if (changeRange) changeRange(dir);
}

static bool activeTap(int x, int y) {
  const auto tap = ScreenById(s_screen)->tap;
  return tap && tap(x, y);
}

// The aircraft detail gets the first chance at its own gestures.
static bool activeModalOpen() {
  return (s_screen == SCREEN_PLANES_I) && ScreenPlanes_DetailOpen();
}

// The user touched the glass (or the browser) during an aircraft alert: they
// are driving now. The alert stops counting down and nothing is switched back
// behind their back.
static void alertTakenOver(bool keepDetail = false) {
  if (!s_alertOn) return;
  s_alertOn = false;
  ScreenPlanes_AlertEnd(keepDetail);
}

static bool nearCenter(int x, int y, int radius) {
  const int dx = x - LCD_WIDTH / 2;
  const int dy = y - LCD_HEIGHT / 2;
  return dx * dx + dy * dy <= radius * radius;
}

static bool launcherHit(int y) {
  if (!ScreenLauncher_InTopBand(y)) return false;
  if (s_screen == SCREEN_PLANES_I && ScreenPlanes_PhotoExpanded()) return false;
  int visible[SCREEN_N];
  return visibleList(visible) > 1;
}

static bool doubleTapAt(int x, int y) {
  if (ScreenLauncher_Open() || NightMode_ScreenOff() || s_alertOn || activeModalOpen() ||
      launcherHit(y)) return false;
  if (s_screen == SCREEN_PLANES_I) return true;
  // Only the map accepts this gesture: taps on weather playback controls are
  // kept immediate and independent, even when they arrive close together.
  return s_screen == SCREEN_METEO_I && nearCenter(x, y, 132);
}

static bool swipeAircraftDetail(int dir) {
  if (!activeModalOpen()) return false;
  return ScreenPlanes_SwipeDetail(dir);
}

// Dispatch captured gestures on the drawing task. Merely touching the glass
// does not pause cycling; only actions that take manual control do.
static void dispatchTouch() {
  Gesture gesture;
  if (!Gestures_Take(gesture, doubleTapAt)) return;
  const auto kind = gesture.kind;
  const int x = gesture.x, y = gesture.y;
  const bool tap = kind == GestureKind::Tap;
  const bool overlay = ScreenLauncher_Open();
  // 0.9.2: the display is switched off, for the night or by hand. The touch only lights it
  // - it must not also switch a screen or select an aircraft in the dark - and
  // every touch after that keeps it lit for a while.
  if (NightMode_ScreenOff()) {
    Gestures_Clear();
    NightMode_Wake(DARK_WAKE_MS);
    return;
  }
  if (kind == GestureKind::Vertical && s_screen != SCREEN_PLANES_I &&
      s_screen != SCREEN_CHATGPT_I && s_screen != SCREEN_STARSHIP_I && !overlay) return;
  if (NightMode_InDarkWindow()) NightMode_Wake(DARK_WAKE_MS);

  dotsShow(true);
  if (overlay) {
    s_touchPauseUntil = millis() + autoRotatePauseMs();
    if (tap) {
      if (gotoScreen(ScreenLauncher_Tap(x, y))) return;
    } else if (kind == GestureKind::Hold) {
      ScreenLauncher_Show(LauncherPanel::None);
    }
    drawActive();
    return;
  }
  if (tap && launcherHit(y)) {
    alertTakenOver();
    s_touchPauseUntil = millis() + autoRotatePauseMs();
    // The weather playback button overlaps the lower edge of the band.
    if (s_screen != SCREEN_METEO_I || !ScreenWeather_HandleTap(x, y))
      ScreenLauncher_Show(LauncherPanel::Screens);
    drawActive();
    return;
  }

  const bool detailSwipe = kind == GestureKind::Horizontal && swipeAircraftDetail(gesture.direction);
  if (s_alertOn) {
    // Keep an alert's panel interactive when the user takes over, including
    // Follow, Watch, close and thumbnail taps.
    const bool detailTap = tap && activeModalOpen();
    alertTakenOver(detailTap || detailSwipe);
    if (tap && !detailTap) { drawActive(); return; }
  }

  if (!tap) s_touchPauseUntil = millis() + autoRotatePauseMs();
  switch (kind) {
    case GestureKind::Vertical:
      if (s_screen == SCREEN_CHATGPT_I) {
        ScreenChatGPT_SwitchProvider();
      } else if (s_screen == SCREEN_STARSHIP_I) {
        ScreenStarship_ChangeSpeed(gesture.direction);
      } else if (activeModalOpen()) {
        ScreenPlanes_CloseDetail();
      } else {
        ADSB_ToggleSource();
        ScreenPlanes_SourceChanged();
      }
      drawActive();
      break;
    case GestureKind::Horizontal:
      if (!detailSwipe) {
        if (activeModalOpen()) ScreenPlanes_CloseDetail();
        else if (s_screen == SCREEN_METEO_I) ScreenWeather_Swipe(gesture.direction);
        else activeChangeRange(gesture.direction);
      }
      drawActive();
      break;
    case GestureKind::Hold:
      if (s_screen == SCREEN_PLANES_I && ScreenPlanes_Hold(x, y)) {
        drawActive();
      } else if (nearCenter(x, y, 55) &&
                 !(s_screen == SCREEN_PLANES_I && ScreenPlanes_PhotoExpanded())) {
        ScreenLauncher_Show(LauncherPanel::Quick);
        drawActive();
      } else if (activeModalOpen()) {
        ScreenPlanes_CloseDetail();
        drawActive();
      } else {
        switchScreen(x < LCD_WIDTH / 2 ? -1 : +1);
      }
      break;
    case GestureKind::DoubleTap:
      if (s_screen == SCREEN_PLANES_I) {
        ScreenPlanes_ResetRange();
      } else if (s_screen == SCREEN_METEO_I) {
        Settings_SetMeteoRange(METEO_RANGE_DEFAULT_IDX);
        ScreenWeather_Enter();
      }
      drawActive();
      break;
    case GestureKind::Tap:
      if (activeTap(x, y)) {
        s_touchPauseUntil = millis() + autoRotatePauseMs();
        drawActive();
      }
      break;
    default:
      break;
  }
}

// --- Automatic cycling ------------------------------------------------------
// Pause after an interaction and while reading aircraft details. An empty
// tap on the map only brings back the dots.
static unsigned long s_lastRotate = 0;

static void autoRotateTick() {
  const uint16_t secs = ScreenSchedule_Seconds(s_screen, Settings_AutoRotateSec());
  if (secs == 0) return;
  if (s_screen == SCREEN_SETTINGS_I) return;      // never cycle away from settings

  unsigned long now = millis();

  // The alert runs its own clock and hands back to the cycling when done.
  if (s_alertOn || ScreenLauncher_Open()) { s_lastRotate = now; return; }
  if (Gestures_TapPending()) return;             // let a possible double tap finish

  // An open aircraft detail holds the cycling: the user is reading it. The
  // timer is kept fresh rather than stopped, so when the panel closes - by a
  // tap, or because the aircraft dropped out of the data - cycling resumes with
  // a full interval instead of switching away immediately.
  //
  // 0.8.4: unless the data behind the panel has gone stale. Then nobody is
  // reading anything live, and the cycling carries on - the panel is closed
  // so the screen does not come back to frozen numbers next time round.
  if (activeModalOpen()) {
    if (ScreenPlanes_PhotoExpanded() || !ADSB_DataStale()) { s_lastRotate = now; return; }
    if (now - s_lastRotate >= (unsigned long)secs * 1000UL) ScreenPlanes_CloseDetail();
  }

  // The same for a replay that is playing.
  if (s_screen == SCREEN_STARSHIP_I && ScreenStarship_Replaying()) { s_lastRotate = now; return; }

  // Signed difference, not "now < until": after 49.7 days millis() wraps, and
  // a plain comparison then held the cycling for as long as the device had
  // been up when it was last touched (0.9.2).
  if ((long)(now - s_touchPauseUntil) < 0) return;
  if (now - s_lastRotate < (unsigned long)secs * 1000UL) return;
  s_lastRotate = now;

  // Step to the next screen that takes part in the cycling.
  int next = s_screen;
  bool found = false;
  for (int guard = 0; guard < SCREEN_N; guard++) {
    next = orderStep(next, +1);
    if (inRotation(next)) { found = true; break; }
  }
  if (!found || next == s_screen) return;
  s_screen = next;
  s_dotsAuto = true;
  enterActive();
}

// --- Aircraft-nearby alert (0.8.0) ---------------------------------------------
static void endAlert() {
  ScreenPlanes_AlertEnd();
  s_alertOn = false;
  if (s_screen == SCREEN_PLANES_I) {
    int r = s_alertReturn;
    if (!ScreenById(r) || !screenVisible(r) || r == SCREEN_PLANES_I) {
      // The screen we came from is gone (switched off meanwhile) - take the
      // first one that is still there.
      r = firstVisible();
    }
    s_screen = r;
    s_dotsAuto = true;                   // nobody asked for it - like the cycling
    enterActive();
  }
  // A full interval on the screen we returned to, not whatever was left of it.
  s_lastRotate = millis();
}

static void planeAlertTick() {
  if (!Settings_PlaneAlert()) {
    if (s_alertOn) endAlert();
    return;
  }
  const unsigned long now = millis();
  if (s_alertOn) {
    if ((long)(now - s_alertUntil) >= 0) endAlert();
    return;
  }
  // 0.9.2: display switched off for the night and alerts not allowed to light
  // it - an aircraft nobody can see is not worth taking the screen for.
  if (NightMode_ManualOff()) return;
  if (NightMode_InDarkWindow() && !Settings_DarkAlerts()) return;
  // Never interrupt the settings screen, the aircraft screen itself, an open
  // detail, or someone who has just been swiping around.
  if (s_screen == SCREEN_PLANES_I || s_screen == SCREEN_SETTINGS_I) return;
  if (ScreenLauncher_Open() || Gestures_TapPending()) return;
  if ((long)(now - s_touchPauseUntil) < 0) return;   // wrap-safe, see above

  char hex[8];
  float km = 0;
  bool win = false;
  if (!PlaneWatch_Take(hex, sizeof(hex), &km, &win)) return;

  Serial.printf("Aircraft %s: %s, %.1f km\n", hex, win ? "in view" : "nearby", km);
  s_alertReturn = s_screen;
  s_alertOn = true;
  s_alertUntil = now + (unsigned long)Settings_PlaneAlertSec() * 1000UL;
  s_screen = SCREEN_PLANES_I;
  Gestures_Clear();
  ScreenPlanes_Enter();
  ScreenPlanes_AlertBegin(hex, km, win);
  dotsShow(false);                       // the alert's screen, not a choice
  drawActive();
}

bool ScreenManager_AlertActive() { return s_alertOn; }

void ScreenManager_Begin(bool portalActive) {
  s_screen = Settings_Screen();
  if (!ScreenById(s_screen) || !screenVisible(s_screen)) {
    // The stored screen was switched off since the last run - start on the
    // first one that is actually enabled.
    s_screen = firstVisible();
  }
  if (!portalActive) ScreenManager_Resume();
}

void ScreenManager_Resume() {
  s_lastRotate = millis();
  s_touchPauseUntil = 0;
  enterActive();
}

void ScreenManager_Input() {
  dispatchTouch();

  // The same actions, asked for from the web instead of the glass. They are
  // carried out here rather than in the request handler for the same reason a
  // gesture is - drawing must not happen from anywhere else.
  {
    const int scr = WebConfig_TakeScreen();
    const int step = WebConfig_TakeScreenStep();
    const int rng = WebConfig_TakeRangeStep();
    if (scr >= 0 || step || rng) {
      Gestures_Clear();
      ScreenLauncher_Show(LauncherPanel::None);
      alertTakenOver();
      s_touchPauseUntil = millis() + autoRotatePauseMs();
    }
    if (scr >= 0) {
      if (activeModalOpen()) ScreenPlanes_CloseDetail();
      if (!gotoScreen(scr)) drawActive();
    }
    if (step) {
      if (activeModalOpen()) ScreenPlanes_CloseDetail();
      if (!switchScreen(step)) drawActive();
    }
    if (rng) {
      activeChangeRange(rng);
      drawActive();
    }
  }
}

void ScreenManager_SourceChanged() {
  alertTakenOver();
  ScreenPlanes_SourceChanged();
  if (s_screen == SCREEN_PLANES_I) drawActive();
}

void ScreenManager_Tick(bool locating) {
  // Redrawing is decoupled from reading the touch and capped at ~12 FPS.
  static unsigned long lastDraw = 0;
  static bool wantDraw = false;
  if (s_screen != SCREEN_CHATGPT_I && (Settings_BuzzerQuotaReset() || Settings_BuzzerQuotaEmpty()))
    ScreenChatGPT_Tick();
  // The Starship filters depend on the calendar and live window, so keep its
  // data ticking while the screen is hidden by one of them.
  if (s_screen != SCREEN_STARSHIP_I && Settings_ScreenEnabled(SCREEN_STARSHIP_I) &&
      Settings_StarshipShow() != STARSHIP_SHOW_ALWAYS)
    StarshipData_Tick();
  // Keep the underlying feed running, but let the overlay decide when to
  // redraw. Closing it always draws the current screen with fresh data.
  if (!locating || (s_screen != SCREEN_PLANES_I && s_screen != SCREEN_METEO_I)) {
    const bool changed = activeTick();
    if (!ScreenLauncher_Open()) wantDraw |= changed;
  }
  // Leave a screen whose live condition has ended: the Starship launch / date
  // filters or the active-only printer filter can hide the active screen.
  if (!screenVisible(s_screen) && !s_alertOn && !ScreenLauncher_Open()) {
    s_screen = firstVisible();
    s_dotsAuto = true;
    enterActive();
    wantDraw = false;
    lastDraw = millis();
  }
  if (ScreenLauncher_Open()) wantDraw |= ScreenLauncher_Tick();
  if (wantDraw && millis() - lastDraw >= 80) {
    wantDraw = false;
    drawActive();
    lastDraw = millis();
  }

  autoRotateTick();
  planeAlertTick();
  dotsTick();                            // the screen dots time out (0.9.1)
}
