#include "ScreenStarship.h"
#include <WiFi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "AAFont.h"
#include "Layout.h"
#include "Outside.h"
#include "ProgressRing.h"
#include "Settings.h"
#include "SmoothDraw.h"
#include "SrcHealth.h"
#include "StarshipData.h"
#include "StarshipGlobe.h"
#include "UI.h"

namespace {

constexpr int CX = LCD_WIDTH / 2, CY = LCD_HEIGHT / 2;
constexpr uint16_t TRACK = 0x2105;
constexpr uint16_t SECONDARY = 0xBDF7;
constexpr uint16_t FAINT = 0x52CC;
constexpr uint16_t HULL = 0x18C3;
constexpr uint16_t BELL = 0x3A29;
constexpr uint16_t FIRE = 0xFB86;
constexpr uint16_t FLAME = 0xFF57;
constexpr uint16_t ICE = 0x8EBF;
constexpr uint16_t CONTROL = 0x3A09;
constexpr uint16_t CARD = 0x2966;

constexpr float PAD_LAT = 25.9968f, PAD_LON = -97.158f;   // Starbase, Texas

enum class Mode : uint8_t { Next, List, Replay, Live };
enum Page : uint8_t { PAGE_FLIGHT, PAGE_ENGINES, PAGE_GLOBE, PAGE_COUNT };
constexpr const char* PAGE_NAMES[PAGE_COUNT] = {"Flight", "Engines", "Globe"};
constexpr int SPEEDS[] = {1, 10, 60, 300};
constexpr int SPEED_COUNT = sizeof(SPEEDS) / sizeof(SPEEDS[0]);
constexpr float REPLAY_LEAD = 10, REPLAY_TAIL = 5;       // seconds around the recording

Mode s_mode = Mode::Next;
uint8_t s_page = PAGE_FLIGHT;
unsigned long s_lastDraw = 0;

int s_recording = 0;
int s_speed = 1;
bool s_paused = false;
double s_met = 0;                 // seconds since liftoff
unsigned long s_advancedAt = 0;

struct Button {
  int x, y, width, height;
  bool hit(int px, int py) const {
    constexpr int margin = 6;
    return px >= x - margin && px < x + width + margin && py >= y - margin && py < y + height + margin;
  }
};
constexpr Button LIST_BUTTON{CX - 85, 396, 170, 40};
constexpr Button BACK_BUTTON{CX - 60, 396, 120, 40};
constexpr Button EXIT_BUTTON{CX - 60, 418, 120, 36};
constexpr int ROW_X = 90, ROW_Y = 116, ROW_W = 300, ROW_H = 80, ROW_STEP = 90;

bool replayOver() { return s_met >= Starship_RecordingEnd(s_recording) + REPLAY_TAIL; }
bool exitShown() { return s_mode == Mode::Replay && (s_paused || replayOver()); }

void startReplay(int recording) {
  s_recording = recording;
  s_met = -REPLAY_LEAD;
  s_speed = 1;
  s_paused = false;
  s_page = PAGE_FLIGHT;
  s_advancedAt = millis();
  s_mode = Mode::Replay;
}

void updateMode() {
  const StarshipLive* live = StarshipData_Live();
  if (s_mode == Mode::Next && live) {
    s_mode = Mode::Live;
    s_page = PAGE_FLIGHT;
  } else if (s_mode == Mode::Live && !live) {
    s_mode = Mode::Next;
  }

  const unsigned long now = millis();
  if (s_mode == Mode::Replay && !s_paused) {
    s_met += (now - s_advancedAt) / 1000.0 * SPEEDS[s_speed];
    s_met = fmin(s_met, Starship_RecordingEnd(s_recording) + REPLAY_TAIL);
  } else if (s_mode == Mode::Live && (!live->held || s_advancedAt == 0)) {
    s_met = StarshipData_Now() - live->liftoff;   // a hold stops the count
  }
  s_advancedAt = now;
}

// --- One moment of a flight -----------------------------------------------------
struct FlightView {
  const StarshipTimeline* timeline;
  StarshipTelemetry telemetry;
  StarshipMoment moment;
  int flight;
  double liftoff;
  float met;
  bool live, stale, held, over;
};

// The timeline of the replay is kept, since reading it takes a while.
const StarshipTimeline& recordingTimeline() {
  static StarshipTimeline timeline;
  static int loaded = -1;
  if (loaded != s_recording) {
    Starship_RecordingTimeline(s_recording, timeline);
    loaded = s_recording;
  }
  return timeline;
}

bool positionAt(const FlightView& view, float met, StarshipVector& out) {
  if (view.live) return Starship_EstimatePosition(met, *view.timeline, out);
  out = Starship_RecordingPosition(s_recording, met);
  return true;
}

FlightView currentView() {
  FlightView view{};
  view.met = s_met;
  if (s_mode == Mode::Live) {
    const StarshipLive& live = *StarshipData_Live();
    const double now = StarshipData_Now();
    view.live = true;
    view.held = live.held;
    view.timeline = &live.timeline;
    view.telemetry = live.telemetry;
    view.flight = live.flight;
    view.liftoff = live.liftoff;
    const double age = now - live.telemetryAt;
    view.stale = view.met > 0 && age > 30;
    auto& t = view.telemetry;
    if (age > 600) t.hasAltitude = t.hasSpeed = t.hasBooster = t.hasShip = false;
    if (now - live.positionAt > 90) {
      StarshipVector position;
      t.hasPosition = positionAt(view, view.met, position);
      t.positionEstimated = true;
      if (t.hasPosition) Starship_LatLon(position, t.lat, t.lon);
    }
  } else {
    view.timeline = &recordingTimeline();
    view.telemetry = Starship_RecordingAt(s_recording, view.met);
    view.flight = Starship_RecordingFlight(s_recording);
    view.liftoff = Starship_RecordingLiftoff(s_recording);
    view.over = view.met >= Starship_RecordingEnd(s_recording);
  }
  view.moment = Starship_Moment(*view.timeline, view.telemetry, view.met, view.over);
  return view;
}

// --- Text -----------------------------------------------------------------------
void formatMet(float met, char* out, size_t cap) {
  const long s = met < 0 ? ceilf(-met) : met;
  snprintf(out, cap, "T%c%02ld:%02ld:%02ld", met < 0 ? '-' : '+', s / 3600, s / 60 % 60, s % 60);
}

void formatCount(float seconds, char* out, size_t cap) {
  const long s = ceilf(seconds);
  if (s >= 3600) snprintf(out, cap, "in %ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
  else snprintf(out, cap, "in %02ld:%02ld", s / 60, s % 60);
}

void formatAltitude(const StarshipTelemetry& t, char* out, size_t cap) {
  if (!t.hasAltitude) snprintf(out, cap, "--");
  else snprintf(out, cap, "%.*f", t.altitude < 99.95f ? 1 : 0, t.altitude);
}

void formatSpeed(const StarshipTelemetry& t, char* out, size_t cap) {
  const int speed = lroundf(t.speed);
  if (!t.hasSpeed) snprintf(out, cap, "--");
  else if (speed >= 1000) snprintf(out, cap, "%d,%03d", speed / 1000, speed % 1000);
  else snprintf(out, cap, "%d", speed);
}

// Shorten text to a width, so an unusually long name stays on the round screen.
void drawFitted(const char* text, int maxWidth, int y, uint16_t color, uint8_t size) {
  char line[48];
  snprintf(line, sizeof(line), "%s", text);
  size_t length = strlen(line);
  while (length > 4 && Layout_TextW(line, size) > maxWidth) {
    --length;
    while (length > 4 && line[length - 4] == ' ') --length;
    strcpy(line + length - 3, "...");
    length = strlen(line);
  }
  UI_TextCentered(line, y, color, size);
}

void drawLeft(const char* text, int x, int y, uint16_t color, uint8_t size) {
  UI_TextCenteredIn(text, x, Layout_TextW(text, size), y, color, size);
}

// The clock's digits, 52 px tall, with an optional unit after them. They have
// no decimal point or dash, so those are drawn.
void drawBigNumber(const char* text, const char* unit, int baseline, uint16_t color) {
  constexpr int capHeight = 52, dotGap = 6, dashWidth = 21;
  constexpr float dotRadius = 4;
  const AAFontSet* fonts = AAFont_ClockSet(Settings_ClockFont());
  const int unitWidth = unit ? Layout_TextW(unit, 3) + 10 : 0;
  if (!fonts) {
    const int width = Layout_TextW(text, 6);
    const int left = CX - (width + unitWidth) / 2;
    UI_TextCenteredIn(text, left, width, baseline - 42, color, 6);
    if (unit) drawLeft(unit, left + width + 10, baseline - 21, SECONDARY, 3);
    return;
  }
  const uint8_t scale = capHeight * 100 / fonts->big->ascent;
  auto advance = [&](char c) -> int {
    if (c == '.') return 2 * dotGap + 1;
    if (c == '-') return dashWidth + 10;
    const char digit[] = {c, 0};
    return AAFont_TextW(fonts->big, digit) * scale / 100;
  };
  int width = 0;
  for (const char* c = text; *c; ++c) width += advance(*c);
  int x = CX - (width + unitWidth) / 2;
  for (const char* c = text; *c; ++c) {
    if (*c == '.') {
      Smooth_Disc(x + dotGap, baseline - dotRadius, dotRadius, color);
    } else if (*c == '-') {
      Smooth_Pill(x + 5, baseline - capHeight / 2 - 4, dashWidth, 8, color);
    } else {
      const char digit[] = {*c, 0};
      AAFont_Draw(fonts->big, digit, x, baseline, color, scale);
    }
    x += advance(*c);
  }
  if (unit) drawLeft(unit, x + 10, baseline - 21, SECONDARY, 3);
}

void drawButton(const Button& button, const char* text) {
  Smooth_Card(button.x, button.y, button.width, button.height, button.height / 2.0f, CONTROL, 0.9f);
  UI_TextCenteredIn(text, button.x, button.width, button.y + button.height / 2 - 7, C_WHITE, 2);
}

// --- Flight pages ----------------------------------------------------------------
void drawHeader(const FlightView& view) {
  char line[40];
  uint16_t color = SECONDARY;
  if (view.live) {
    const char* state = view.held ? "on hold" : view.stale ? "no fresh data" : "live";
    snprintf(line, sizeof(line), "Flight %d - %s", view.flight, state);
    if (!view.held && !view.stale) color = FIRE;
  } else if (replayOver()) {
    snprintf(line, sizeof(line), "Flight %d - replay over", view.flight);
  } else if (s_paused) {
    snprintf(line, sizeof(line), "Flight %d - paused", view.flight);
  } else {
    snprintf(line, sizeof(line), "Flight %d - replay %dx", view.flight, SPEEDS[s_speed]);
  }
  UI_TextCentered(line, 68, color, 2);
  formatMet(view.met, line, sizeof(line));
  UI_TextCentered(line, 92, C_WHITE, 3);
}

// Page dots, which give way to the exit button of a paused replay.
void drawFooter() {
  if (exitShown()) {
    drawButton(EXIT_BUTTON, "Exit");
    return;
  }
  for (int i = 0; i < PAGE_COUNT; ++i) {
    const bool here = i == s_page;
    Smooth_Disc(CX + (i - PAGE_COUNT / 2) * 20, 440, here ? 4.5f : 3, here ? C_WHITE : FAINT);
  }
}

void drawFlightPage(const FlightView& view) {
  char line[40];
  ProgressRing_Draw(CX, CY, 237, 229, view.moment.progress, TRACK, FIRE);
  UI_DrawStatusLine(LY_STATUS);
  drawHeader(view);

  const uint16_t color = view.stale ? SECONDARY : C_WHITE;
  formatAltitude(view.telemetry, line, sizeof(line));
  drawBigNumber(line, "km", 188, color);
  formatSpeed(view.telemetry, line, sizeof(line));
  const int width = Layout_TextW(line, 4), unitWidth = Layout_TextW("km/h", 2);
  const int left = CX - (width + 8 + unitWidth) / 2;
  drawLeft(line, left, 208, color, 4);
  drawLeft("km/h", left + width + 8, 222, SECONDARY, 2);

  Smooth_Card(90, 266, 300, 114, 22, CARD, 0.75f);
  const auto& moment = view.moment;
  if (!moment.next && !moment.offPlan) {
    drawFitted(moment.phase, 270, 312, C_WHITE, 3);
    return;
  }
  drawFitted(moment.phase, 270, 280, C_WHITE, 3);
  if (moment.offPlan) {
    UI_TextCentered("Off the planned timeline", 324, FIRE, 2);
    return;
  }
  drawFitted(moment.next->label, 270, 315, SECONDARY, 2);
  formatCount(moment.next->t - view.met, line, sizeof(line));
  UI_TextCentered(line, 341, FIRE, 3);
}

// Engine positions in units of the vehicle layout, y down.
constexpr float BOOSTER_ENGINES[STARSHIP_BOOSTER_ENGINES][2] = {
  {.939f, -.3046f}, {0, .991f}, {-.939f, -.3046f},
  {.7872f, -2.4101f}, {2.0534f, -1.4871f}, {2.5354f, .0039f}, {2.0489f, 1.4934f}, {.7798f, 2.4125f},
  {-.7872f, 2.4101f}, {-2.0534f, 1.4871f}, {-2.5354f, -.0039f}, {-2.0489f, -1.4934f}, {-.7798f, -2.4125f},
  {.6741f, -4.2563f}, {1.9564f, -3.8397f}, {3.0472f, -3.0472f}, {3.8397f, -1.9565f}, {4.2563f, -.6742f},
  {4.2563f, .6741f}, {3.8397f, 1.9564f}, {3.0472f, 3.0472f}, {1.9565f, 3.8397f}, {.6742f, 4.2563f},
  {-.6741f, 4.2563f}, {-1.9564f, 3.8397f}, {-3.0472f, 3.0472f}, {-3.8397f, 1.9565f}, {-4.2563f, .6742f},
  {-4.2563f, -.6741f}, {-3.8397f, -1.9564f}, {-3.0472f, -3.0472f}, {-1.9565f, -3.8397f}, {-.6742f, -4.2563f}
};
constexpr float BOOSTER_BELL = .6498f;
struct ShipEngine { float x, y, bell; };   // three sea-level engines, then three vacuum ones
constexpr ShipEngine SHIP_ENGINES[STARSHIP_SHIP_ENGINES] = {
  {0, -.9406f, .6498f}, {.8146f, .4703f, .6498f}, {-.8146f, .4703f, .6498f},
  {2.7716f, -1.6002f, 1.1372f}, {0, 3.2004f, 1.1372f}, {-2.7716f, -1.6002f, 1.1372f}
};

void drawBell(float x, float y, float radius, bool running, bool known) {
  if (!known) {
    Smooth_Ring(x, y, radius - 1, 1.5f, FAINT);
  } else if (running) {
    Smooth_Disc(x, y, radius * 1.28f, FIRE, 0.28f);
    Smooth_Disc(x, y, radius, FIRE);
    Smooth_Disc(x, y, radius * 0.62f, FLAME);
  } else {
    Smooth_Disc(x, y, radius, BELL);
    Smooth_Disc(x, y, radius * 0.55f, C_BLACK, 0.6f);
  }
}

// Round-ended gauge around an engine cluster, open at the bottom.
void drawFuelGauge(float cx, float cy, float radius, float width, float fraction) {
  constexpr float SPAN = 1.5f * PI;                 // clockwise from the lower left
  const float half = width / 2, reach = radius + half + 1;
  const float filled = fminf(fmaxf(fraction, 0), 1) * SPAN;
  auto coverage = [&](float along, float across, float end) {
    const float beyond = along < 0 ? -along : fmaxf(along - end * radius, 0);
    return half + 0.5f - hypotf(beyond, across);
  };
  for (int y = floorf(cy - reach); y <= ceilf(cy + reach); ++y) {
    for (int x = floorf(cx - reach); x <= ceilf(cx + reach); ++x) {
      const float dx = x - cx, dy = y - cy, squared = dx * dx + dy * dy;
      if (squared > reach * reach || squared < (radius - half - 1) * (radius - half - 1)) continue;
      // Angle from the start of the gauge; the gap is split between the two ends.
      float angle = atan2f(dy, dx) - 0.75f * PI;
      while (angle < -0.25f * PI) angle += 2 * PI;
      const float across = sqrtf(squared) - radius, along = angle * radius;
      Smooth_Pixel(x, y, TRACK, coverage(along, across, SPAN));
      if (filled > 0.01f) Smooth_Pixel(x, y, ICE, coverage(along, across, filled));
    }
  }
}

void drawCluster(float cx, float cy, float scale, bool ship, const StarshipTelemetry& t, float gauge) {
  Smooth_Disc(cx, cy, gauge - 10, HULL);
  drawFuelGauge(cx, cy, gauge, 8, ship ? t.shipFuel : t.boosterFuel);
  if (ship) {
    for (int i = STARSHIP_SHIP_ENGINES - 1; i >= 0; --i) {
      const auto& engine = SHIP_ENGINES[i];
      drawBell(cx + engine.x * scale, cy + engine.y * scale, engine.bell * scale - 1,
               t.shipEngines >> i & 1, t.hasShip);
    }
  } else {
    for (int i = 0; i < STARSHIP_BOOSTER_ENGINES; ++i)
      drawBell(cx + BOOSTER_ENGINES[i][0] * scale, cy + BOOSTER_ENGINES[i][1] * scale,
               BOOSTER_BELL * scale - 1, t.boosterEngines >> i & 1, t.hasBooster);
  }
}

void drawEngineText(int cx, const char* name, int running, int total, bool known, float fuel, bool estimated) {
  char line[24];
  constexpr int width = 180;
  const int left = cx - width / 2;
  UI_TextCenteredIn(name, left, width, 334, SECONDARY, 2);
  if (known) snprintf(line, sizeof(line), "%d/%d", running, total);
  else snprintf(line, sizeof(line), "--");
  UI_TextCenteredIn(line, left, width, 355, C_WHITE, 3);
  if (fuel < 0) return;
  snprintf(line, sizeof(line), "Fuel %s%ld%%", estimated ? "~" : "", lroundf(fuel * 100));
  UI_TextCenteredIn(line, left, width, 383, ICE, 2);
}

void drawEnginesPage(const FlightView& view) {
  const auto& t = view.telemetry;
  UI_DrawStatusLine(LY_STATUS);
  drawHeader(view);
  const int booster = __builtin_popcountll(t.boosterEngines), ship = __builtin_popcount(t.shipEngines);
  if (view.met < view.moment.boosterEnd) {
    drawCluster(150, 230, 16.6f, false, t, 94);
    drawCluster(350, 230, 13.4f, true, t, 73);
    drawEngineText(150, "Booster", booster, STARSHIP_BOOSTER_ENGINES, t.hasBooster, t.boosterFuel, t.fuelEstimated);
    drawEngineText(350, "Ship", ship, STARSHIP_SHIP_ENGINES, t.hasShip, t.shipFuel, t.fuelEstimated);
  } else {
    drawCluster(CX, 230, 18.8f, true, t, 97);
    drawEngineText(CX, "Ship engines", ship, STARSHIP_SHIP_ENGINES, t.hasShip, t.shipFuel, t.fuelEstimated);
  }
}

void drawGlobePage(const FlightView& view) {
  constexpr float RADIUS = 212, TRACK_HEIGHT = 1.02f;
  constexpr float ORBIT = 5300;            // seconds of track behind the ship
  constexpr int TRACK_STEPS = 120, AHEAD_MINUTES = 26;
  const auto& t = view.telemetry;
  const float lat = t.hasPosition ? t.lat : PAD_LAT, lon = t.hasPosition ? t.lon : PAD_LON;
  const float cameraLat = lat * 0.75f;
  StarshipGlobe_Draw(CX, CY, RADIUS, cameraLat, lon, Starship_Sun(view.liftoff + view.met));
  const StarshipCamera camera(CX, CY, RADIUS, cameraLat, lon);
  float x, y;
  StarshipVector p;

  if (view.met > 0) {
    const float end = view.live ? INFINITY : Starship_RecordingEnd(s_recording);
    for (int i = 1; i <= AHEAD_MINUTES; ++i) {
      const float at = view.met + i * 60;
      if (at < end && positionAt(view, at, p) && camera.project(p, TRACK_HEIGHT, x, y))
        Smooth_Disc(x, y, 1.8f, C_WHITE, 0.6f);
    }
    const float from = fmaxf(view.met - ORBIT, 0);
    float lastX = 0, lastY = 0;
    bool connected = false;
    for (int i = 0; i <= TRACK_STEPS; ++i) {
      const bool visible = positionAt(view, from + (view.met - from) * i / TRACK_STEPS, p) &&
                           camera.project(p, TRACK_HEIGHT, x, y);
      if (visible && connected)
        Smooth_Line(lastX, lastY, x, y, 3.2f, FIRE, 0.35f + 0.65f * i / TRACK_STEPS);
      connected = visible;
      lastX = x;
      lastY = y;
    }
  }
  if (camera.project(Starship_Unit(PAD_LAT, PAD_LON), 1, x, y)) Smooth_Ring(x, y, 6, 2, ICE);
  if (t.hasPosition && camera.project(Starship_Unit(t.lat, t.lon), TRACK_HEIGHT, x, y)) {
    Smooth_Disc(x, y, 15, C_WHITE, 0.2f);
    Smooth_Disc(x, y, 7, FIRE);
    Smooth_Disc(x, y, 3.2f, C_WHITE);
  }

  StarshipGlobe_Shade(0, 124, true);
  StarshipGlobe_Shade(330, LCD_HEIGHT, false);
  UI_DrawStatusLine(LY_STATUS);
  drawHeader(view);
  if (!t.hasPosition) {
    UI_TextCentered("Position unavailable", 378, SECONDARY, 2);
    return;
  }
  char line[48], altitude[12], speed[12];
  if (t.hasAltitude && t.hasSpeed) {
    formatAltitude(t, altitude, sizeof(altitude));
    formatSpeed(t, speed, sizeof(speed));
    snprintf(line, sizeof(line), "%s km   %s km/h", altitude, speed);
    UI_TextCentered(line, 370, C_WHITE, 2);
  }
  snprintf(line, sizeof(line), "%s%ld\xF8%c  %ld\xF8%c", t.positionEstimated ? "est. " : "",
           lroundf(fabsf(t.lat)), t.lat < 0 ? 'S' : 'N', lroundf(fabsf(t.lon)), t.lon < 0 ? 'W' : 'E');
  UI_TextCentered(line, 394, t.positionEstimated ? ICE : SECONDARY, 2);
}

// --- Next launch and the list of recordings -----------------------------------------
void formatLaunchDate(const StarshipLaunches& launches, char* out, size_t cap) {
  const time_t when = launches.nextTime;
  struct tm date;
  // Only an exact time belongs in the local time zone; the rest are calendar dates.
  if (launches.precision <= StarshipPrecision::Hour) localtime_r(&when, &date);
  else gmtime_r(&when, &date);
  const char* format = launches.precision == StarshipPrecision::Exact ? "%d %b %Y, %H:%M"
                     : launches.precision == StarshipPrecision::Hour ? "%d %b %Y, about %H:%M"
                     : launches.precision == StarshipPrecision::Day ? "%d %B %Y"
                     : launches.precision == StarshipPrecision::Month ? "%B %Y" : "%Y";
  if (!strftime(out, cap, format, &date)) *out = 0;
}

void drawNext() {
  StarshipGlobe_Draw(CX, 650, 330, -36, -92, Starship_Sun(StarshipData_Now()));
  UI_DrawStatusLine(LY_STATUS);
  UI_TextCentered("Next Starship flight", 72, SECONDARY, 2);
  drawButton(LIST_BUTTON, "Past flights");

  char line[48];
  const auto& launches = StarshipData_Launches();
  if (!launches.hasNext) {
    const auto& health = StarshipData_Health();
    if (WiFi.status() != WL_CONNECTED) {
      UI_TextCentered("Waiting for WiFi", 170, C_YELLOW, 3);
    } else if (!Outside_TimeValid()) {
      UI_TextCentered("Waiting for clock", 170, C_YELLOW, 3);
    } else if (health.down()) {
      UI_TextCentered("Source unavailable", 160, C_YELLOW, 3);
      UI_RetryText(health, line, sizeof(line));
      UI_TextCentered(line, 196, SECONDARY, 2);
    } else {
      UI_TextCentered(health.everOk ? "No launch scheduled" : "Loading...", 170, C_WHITE, 3);
    }
    return;
  }

  if (launches.nextFlight) {
    snprintf(line, sizeof(line), "%d", launches.nextFlight);
    drawBigNumber(line, nullptr, 160, C_WHITE);
    drawFitted(launches.mission, 380, 182, SECONDARY, 2);
  } else {
    drawFitted(launches.mission, 400, 130, C_WHITE, 3);
  }

  const double left = launches.nextTime - StarshipData_Now();
  char date[40];
  formatLaunchDate(launches, date, sizeof(date));
  if (launches.precision <= StarshipPrecision::Hour && left > 0) {
    const long s = left;
    if (s >= 86400)
      snprintf(line, sizeof(line), "%ldd %02ld:%02ld:%02ld", s / 86400, s / 3600 % 24, s / 60 % 60, s % 60);
    else
      snprintf(line, sizeof(line), "T-%02ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
    UI_TextCentered(line, 220, FIRE, 4);
    UI_TextCentered(date, 262, SECONDARY, 2);
  } else {
    UI_TextCentered(date, 220, FIRE, 4);
    UI_TextCentered(launches.precision <= StarshipPrecision::Hour ? "Launch time has passed"
                    : launches.precision == StarshipPrecision::Day ? "Time to be confirmed"
                                                                    : "Date to be confirmed",
                    262, SECONDARY, 2);
  }
}

void drawList() {
  UI_DrawStatusLine(LY_STATUS);
  UI_TextCentered("Replay a flight", 78, SECONDARY, 2);
  char line[24];
  for (int i = 0; i < Starship_RecordingCount(); ++i) {
    const int y = ROW_Y + i * ROW_STEP;
    Smooth_Card(ROW_X, y, ROW_W, ROW_H, 20, CARD, 0.75f);
    snprintf(line, sizeof(line), "Flight %d", Starship_RecordingFlight(i));
    UI_TextCentered(line, y + 15, C_WHITE, 3);
    drawFitted(Starship_RecordingNote(i), ROW_W - 24, y + 49, SECONDARY, 2);
  }
  drawButton(BACK_BUTTON, "Back");
}

}  // namespace

void ScreenStarship_Enter() {
  s_mode = Mode::Next;
  s_page = PAGE_FLIGHT;
  s_advancedAt = 0;
}

bool ScreenStarship_Tick() {
  StarshipData_Tick();
  // A fast replay turns the globe on every frame, which is slow to draw.
  const unsigned long interval = !ScreenStarship_Replaying() ? 1000 : s_page == PAGE_GLOBE ? 400 : 200;
  return millis() - s_lastDraw >= interval;
}

void ScreenStarship_Draw() {
  updateMode();
  Layout_Begin();
  gfx->fillScreen(C_BLACK);
  if (s_mode == Mode::Next) {
    drawNext();
  } else if (s_mode == Mode::List) {
    drawList();
  } else {
    const FlightView view = currentView();
    if (s_page == PAGE_FLIGHT) drawFlightPage(view);
    else if (s_page == PAGE_ENGINES) drawEnginesPage(view);
    else drawGlobePage(view);
    drawFooter();
  }
  s_lastDraw = millis();
}

bool ScreenStarship_HandleTap(int x, int y) {
  updateMode();
  switch (s_mode) {
    case Mode::Next:
      if (!LIST_BUTTON.hit(x, y)) return false;
      s_mode = Mode::List;
      return true;
    case Mode::Live:
      return false;
    case Mode::List:
      if (BACK_BUTTON.hit(x, y)) {
        s_mode = Mode::Next;
        return true;
      }
      if (x < ROW_X || x >= ROW_X + ROW_W || y < ROW_Y) return false;
      {
        const int row = (y - ROW_Y) / ROW_STEP;
        if (row >= Starship_RecordingCount() || (y - ROW_Y) % ROW_STEP >= ROW_H) return false;
        startReplay(row);
      }
      return true;
    case Mode::Replay:
      if (exitShown() && EXIT_BUTTON.hit(x, y)) s_mode = Mode::List;
      else if (replayOver()) s_met = -REPLAY_LEAD, s_paused = false;
      else s_paused = !s_paused;
      return true;
  }
  return false;
}

void ScreenStarship_ChangePage(int dir) {
  if (s_mode == Mode::Replay || s_mode == Mode::Live)
    s_page = (s_page + PAGE_COUNT + (dir > 0 ? 1 : -1)) % PAGE_COUNT;
}

void ScreenStarship_PageText(char* out, size_t cap) {
  const bool flight = s_mode == Mode::Replay || s_mode == Mode::Live;
  snprintf(out, cap, "%s", flight ? PAGE_NAMES[s_page] : "");
}

bool ScreenStarship_ChangeSpeed(int dir) {
  if (s_mode != Mode::Replay) return false;
  updateMode();
  s_speed = constrain(s_speed + (dir > 0 ? 1 : -1), 0, SPEED_COUNT - 1);
  return true;
}

bool ScreenStarship_Replaying() { return s_mode == Mode::Replay && !s_paused && !replayOver(); }
