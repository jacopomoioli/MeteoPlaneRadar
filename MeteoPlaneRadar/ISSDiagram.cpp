#include "ISSDiagram.h"
#include "AAFont.h"
#include "ISSData.h"
#include "Layout.h"
#include "Settings.h"
#include "SmoothDraw.h"
#include "UI.h"
#include <algorithm>
#include <initializer_list>
#include <math.h>
#include <string.h>

struct Point { int x, y; };
struct Port {
  const char* name;
  Point dock, direction, badge;
};

// A side view, with the Russian aft segment at left and Harmony at right.
static constexpr Port PORTS[ISS_PORT_COUNT] = {
  {"Harmony forward", {352, 123}, { 1, 0}, {392, 123}},
  {"Harmony zenith",  {327, 109}, { 0,-1}, {349, 87}},
  {"Harmony nadir",   {335, 137}, { 0, 1}, {365, 158}},
  {"Unity nadir",     {241, 137}, { 0, 1}, {270, 160}},
  {"Zvezda aft",      {128, 123}, {-1, 0}, {87, 123}},
  {"Poisk zenith",    {150, 98},  { 0,-1}, {176, 76}},
  {"Rassvet nadir",   {207, 146}, { 0, 1}, {234, 176}},
  {"Prichal nadir",   {166, 154}, { 0, 1}, {140, 162}},
};
static constexpr uint16_t SECONDARY = 0x9D15;
static constexpr uint16_t BADGE = 0x4A8C;
static constexpr uint16_t CARD = 0x4AAD;
static constexpr int AXIS_Y = 123;
static constexpr int CARD_TEXT_W = 146;
static constexpr int CARD_TITLE_H = 11;   // height of the capitals

// --- Shaded shapes -------------------------------------------------------------
struct Rgb { uint8_t r, g, b; };
static constexpr Rgb PALE_HULL{226, 232, 240};    // US and commercial modules
static constexpr Rgb WARM_HULL{206, 198, 178};     // Russian segment insulation
static constexpr Rgb METAL{122, 130, 142};         // docking collars, connectors
static constexpr Rgb SHADE{70, 78, 92};
static constexpr Rgb BLANKET{150, 152, 132};         // Soyuz and Progress blankets
static constexpr Rgb FOIL{204, 158, 84};
static constexpr Rgb CELLS{44, 84, 172};           // solar arrays

static uint16_t lit(const Rgb& color, float light) {
  auto channel = [light](int value) {
    // Past full light the colour moves to white: a soft highlight.
    const float v = light <= 1 ? value * light : value + (255 - value) * (light - 1);
    return static_cast<int>(fminf(fmaxf(v, 0), 255));
  };
  return ((channel(color.r) >> 3) << 11) | ((channel(color.g) >> 2) << 5) | (channel(color.b) >> 3);
}

static float unit(float value) { return value <= 0 ? 0 : value >= 1 ? 1 : value; }

// A place and direction to build from; along and across are in pixels.
struct Frame {
  float x, y;
  int dx, dy;
};
struct Section { float along, half; };

// A body of revolution lit from the upper left, like a real pressurised hull.
// Its outline is given as half-widths along the axis.
static void hull(const Frame& f, const Section* sections, int count, const Rgb& color) {
  float widest = 0;
  for (int i = 0; i < count; ++i) widest = fmaxf(widest, sections[i].half);
  const float first = sections[0].along, last = sections[count - 1].along;
  const int reach = ceilf(widest) + 1;
  for (int step = floorf(first); step <= ceilf(last); ++step) {
    const float along = fminf(fmaxf(step, first), last);
    int i = 1;
    while (i < count - 1 && along > sections[i].along) ++i;
    const Section& a = sections[i - 1];
    const Section& b = sections[i];
    const float half = b.along > a.along
        ? a.half + (b.half - a.half) * (along - a.along) / (b.along - a.along) : b.half;
    const float ends = unit(step - first + 0.5f) * unit(last - step + 0.5f);
    for (int across = -reach; across <= reach; ++across) {
      const float edge = unit(half + 0.5f - abs(across)) * ends;
      if (edge <= 0) continue;
      const float side = fminf(fmaxf(across / (half + 0.5f), -1), 1);
      // Up on a horizontal body and left on a vertical one face the sun.
      const float toSun = f.dx ? -side * f.dx : side * f.dy;
      const float facing = sqrtf(1 - side * side);
      const float diffuse = fmaxf(0.62f * toSun + 0.74f * facing, 0);
      const float shine = diffuse > 0.9f ? (diffuse - 0.9f) * 4 : 0;
      const uint16_t shade = lit(color, 0.10f + 0.90f * diffuse + shine);
      Smooth_Pixel(lroundf(f.x) + f.dx * step - f.dy * across,
                   lroundf(f.y) + f.dy * step + f.dx * across, shade, edge);
    }
  }
}

template <int N>
static void hull(const Frame& f, const Section (&sections)[N], const Rgb& color) {
  hull(f, sections, N, color);
}

// A solar wing in screen coordinates: cells, a bright rim and a slow sheen.
static void solarPanel(float x0, float y0, float x1, float y1, int cell) {
  const int left = lroundf(fminf(x0, x1)), right = lroundf(fmaxf(x0, x1));
  const int top = lroundf(fminf(y0, y1)), bottom = lroundf(fmaxf(y0, y1));
  for (int y = top; y <= bottom; ++y) {
    for (int x = left; x <= right; ++x) {
      const bool rim = x == left || x == right || y == top || y == bottom;
      const float sheen = 1.15f - 0.65f * ((x - left) + 2.0f * (y - top)) /
                          fmaxf((right - left) + 2.0f * (bottom - top), 1);
      if (rim) { Smooth_Pixel(x, y, lit(FOIL, 0.55f + 0.25f * sheen), 1); continue; }
      const bool line = (x - left) % cell == 0 || (bottom - top > 8 && (y - top) * 2 / (bottom - top) !=
                                                  (y - 1 - top) * 2 / (bottom - top));
      Smooth_Pixel(x, y, lit(CELLS, line ? sheen * 0.5f : sheen), 1);
    }
  }
}

// --- Station -------------------------------------------------------------------
static void ring(int x, int half, const Rgb& color) {
  const Section band[] = {{0, static_cast<float>(half)}, {1, static_cast<float>(half)}};
  hull({static_cast<float>(x), AXIS_Y, 1, 0}, band, color);
}

static void drawStation() {
  // Main solar wings on the truss, behind the modules.
  static constexpr Section MAST[] = {{0, 2}, {48, 2}};
  static constexpr Section TRUSS[] = {{0, 5}, {10, 5}};
  hull({254, 62, 0, 1}, MAST, METAL);
  for (int y : {62, 80}) {
    static constexpr Section BOOM[] = {{0, 1}, {10, 1}};
    hull({249, y + 7.0f, 1, 0}, BOOM, METAL);
    solarPanel(196, y, 249, y + 14, 6);
    solarPanel(259, y, 312, y + 14, 6);
  }
  hull({254, 99, 0, 1}, TRUSS, METAL);

  // Vertical modules, then the main axis over their roots.
  static constexpr Section POISK[] = {{0, 4}, {2, 7}, {10, 7}, {16, 5}};
  static constexpr Section RASSVET[] = {{-4, 5}, {2, 7}, {12, 7}, {14, 4}};
  static constexpr Section NAUKA[] = {{-4, 7}, {1, 10}, {12, 10}, {14, 6}};
  static constexpr Section PRICHAL[] = {{0, 3}, {1.5f, 4.8f}, {4, 5.6f}, {6.5f, 4.8f}, {8, 3}};
  hull({150, 98, 0, 1}, POISK, WARM_HULL);
  hull({207, 132, 0, 1}, RASSVET, WARM_HULL);
  hull({166, 134, 0, 1}, NAUKA, WARM_HULL);
  hull({166, 147, 0, 1}, PRICHAL, WARM_HULL);

  static constexpr Section SPINE[] = {{0, 5}, {224, 5}};
  static constexpr Section ZVEZDA[] = {{0, 8}, {2, 12}, {27, 12}, {32, 9}, {45, 9}, {48, 6}};
  static constexpr Section ZARYA[] = {{0, 6}, {3, 10}, {36, 10}, {41, 6}};
  static constexpr Section ADAPTER[] = {{0, 5}, {7, 9}};
  static constexpr Section UNITY[] = {{0, 9}, {3, 14}, {20, 14}, {23, 9}};
  static constexpr Section DESTINY[] = {{0, 8}, {4, 13}, {40, 13}, {44, 8}};
  static constexpr Section HARMONY[] = {{0, 8}, {4, 14}, {41, 14}, {45, 8}};
  hull({128, AXIS_Y, 1, 0}, SPINE, METAL);
  hull({128, AXIS_Y, 1, 0}, ZVEZDA, WARM_HULL);
  hull({180, AXIS_Y, 1, 0}, ZARYA, WARM_HULL);
  hull({222, AXIS_Y, 1, 0}, ADAPTER, SHADE);
  hull({229, AXIS_Y, 1, 0}, UNITY, PALE_HULL);
  hull({257, AXIS_Y, 1, 0}, DESTINY, PALE_HULL);
  hull({306, AXIS_Y, 1, 0}, HARMONY, PALE_HULL);

  // Seams between hull sections.
  for (int x : {137, 154}) ring(x, 12, SHADE);
  for (int x : {190, 210}) ring(x, 10, SHADE);
  for (int x : {268, 279, 290}) ring(x, 13, METAL);
  for (int x : {317, 341}) ring(x, 14, METAL);
}

// --- Docked vehicles -----------------------------------------------------------
static void wings(const Frame& f, float a0, float a1, float inner, float outer) {
  for (int side : {-1, 1}) {
    const float b0 = side * inner, b1 = side * outer;
    solarPanel(f.x + f.dx * a0 - f.dy * b0, f.y + f.dy * a0 + f.dx * b0,
               f.x + f.dx * a1 - f.dy * b1, f.y + f.dy * a1 + f.dx * b1, 4);
  }
}

static void drawVehicle(const Port& port, ISSVehicle vehicle) {
  const Frame f{static_cast<float>(port.dock.x), static_cast<float>(port.dock.y),
                port.direction.x, port.direction.y};
  static constexpr Section COLLAR[] = {{0, 3}, {4, 3}};
  hull(f, COLLAR, METAL);
  switch (vehicle) {
    case ISS_DRAGON: {
      static constexpr Section CAPSULE[] = {{3, 3}, {6, 5}, {16, 8}, {17, 8}};
      static constexpr Section TRUNK[] = {{17, 7.5f}, {28, 7.5f}};
      hull(f, TRUNK, SHADE);
      hull(f, CAPSULE, PALE_HULL);
      break;
    }
    case ISS_STARLINER: {
      static constexpr Section CAPSULE[] = {{3, 4}, {13, 8.5f}, {15, 8.5f}};
      static constexpr Section SERVICE[] = {{15, 8}, {23, 8}, {25, 6}};
      hull(f, SERVICE, METAL);
      hull(f, CAPSULE, PALE_HULL);
      break;
    }
    case ISS_SOYUZ:
    case ISS_PROGRESS: {
      static constexpr Section SERVICE[] = {{16, 4}, {18, 5.5f}, {26, 5.5f}, {28, 4}};
      static constexpr Section ORBITAL[] = {{3, 3}, {5, 4.8f}, {8, 5.6f}, {11, 4.6f}, {12, 3.5f}};
      static constexpr Section DESCENT[] = {{12, 3.5f}, {17, 5.5f}};
      static constexpr Section CARGO[] = {{3, 3.5f}, {5, 5.5f}, {11, 5.5f}, {12, 4.5f}};
      static constexpr Section TANKS[] = {{12, 4.5f}, {17, 4.5f}};
      wings(f, 20, 25, 6, 16);
      hull(f, SERVICE, BLANKET);
      if (vehicle == ISS_SOYUZ) {
        hull(f, DESCENT, SHADE);
        hull(f, ORBITAL, BLANKET);
      } else {
        hull(f, TANKS, SHADE);
        hull(f, CARGO, BLANKET);
      }
      break;
    }
    case ISS_CYGNUS: {
      static constexpr Section CARGO[] = {{3, 4}, {5, 6.5f}, {17, 6.5f}, {19, 5}};
      static constexpr Section SERVICE[] = {{19, 5}, {26, 5}};
      for (int side : {-1, 1}) {
        // Round fan-shaped arrays.
        const float across = side * 11.0f, along = 22;
        const float x = f.x + f.dx * along - f.dy * across, y = f.y + f.dy * along + f.dx * across;
        Smooth_Disc(x, y, 6.3f, lit(FOIL, 0.75f));
        Smooth_Disc(x, y, 5.2f, lit(CELLS, 0.8f));
        Smooth_Disc(x - 1.2f, y - 1.2f, 2.8f, lit(CELLS, 1.15f));
      }
      hull(f, SERVICE, FOIL);
      hull(f, CARGO, PALE_HULL);
      break;
    }
    case ISS_HTV: {
      static constexpr Section BODY[] = {{3, 4}, {5, 7}, {19, 7}};
      static constexpr Section SERVICE[] = {{19, 7}, {26, 7}};
      wings(f, 17, 21, 8, 16);
      hull(f, SERVICE, FOIL);
      hull(f, BODY, PALE_HULL);
      break;
    }
    case ISS_DREAM_CHASER: {
      static constexpr Section FINS[] = {{17, 7}, {24, 12}, {27, 12}};
      static constexpr Section BODY[] = {{3, 2.5f}, {8, 5}, {20, 7}, {27, 7}};
      hull(f, FINS, SHADE);
      hull(f, BODY, PALE_HULL);
      break;
    }
    case ISS_OTHER: {
      static constexpr Section BODY[] = {{3, 4}, {5, 6}, {19, 6}, {21, 4}};
      hull(f, BODY, METAL);
      break;
    }
    case ISS_EMPTY:
      break;
  }
}

static void portLetter(int i, int x, int y, uint16_t disc, uint16_t color) {
  // Fixed 5x7 glyphs keep the visible ink centered for every UI typeface.
  static constexpr uint8_t GLYPHS[][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,14}, {17,17,17,31,17,17,17},
  };
  Smooth_Disc(x, y, 8, disc);
  for (int row = 0; row < 7; ++row) {
    for (int col = 0; col < 5; ++col) {
      if (GLYPHS[i][row] & (16 >> col)) gfx->drawPixel(x + col - 2, y + row - 3, color);
    }
  }
}

static void label(const char* text, int x, int y, uint16_t color, int size) {
  char fitted[44];
  strlcpy(fitted, text, sizeof(fitted));
  size_t len = strlen(fitted);
  if (Layout_TextW(fitted, size) > CARD_TEXT_W) {
    do {
      while (len && (static_cast<uint8_t>(fitted[--len]) & 0xC0) == 0x80) {}
      strcpy(fitted + len, "...");
    } while (len && Layout_TextW(fitted, size) > CARD_TEXT_W);
  }
  UI_TextCenteredIn(fitted, x, Layout_TextW(fitted, size), y, color, size);
}

static void drawPortStatus(const ISSDock* docks) {
  for (int i = 0; i < ISS_PORT_COUNT; ++i) {
    const Port& port = PORTS[i];
    const bool occupied = docks && docks[i].vehicle != ISS_EMPTY;
    const uint16_t accent = docks ? C_CYAN : C_GRAY;
    if (!occupied)
      Smooth_Ring(port.dock.x + port.direction.x * 8, port.dock.y + port.direction.y * 8, 4, 1.6f, accent);
    const uint16_t disc = occupied ? BADGE : accent, ink = occupied ? C_WHITE : C_BLACK;
    portLetter(i, port.badge.x, port.badge.y, disc, ink);

    const int x = 70 + (i % 2) * 186;
    const int y = 185 + (i / 2) * 31;
    // Translucent, so a vehicle reaching down to the first row shows through.
    Smooth_Card(x - 14, y - 1, 182, 29, 9, occupied ? CARD : accent, occupied ? 0.5f : 0.2f);
    const char* name = occupied ? docks[i].name : docks ? "Open" : "Unknown";
    const uint16_t titleColor = occupied ? C_WHITE : accent;
    portLetter(i, x, y + 13, disc, ink);
    if (AAText_Enabled() && AAText_ScaledWidth(name, CARD_TITLE_H) <= CARD_TEXT_W) {
      AAText_DrawScaled(name, x + 17, y + 13, CARD_TITLE_H, titleColor);
    } else {
      const int size = !AAText_Enabled() && Layout_TextW(name, 2) <= CARD_TEXT_W ? 2 : 1;
      label(name, x + 17, y + (size == 2 ? 0 : 5), titleColor, size);
    }
    label(port.name, x + 17, y + 18, SECONDARY, 1);
  }
  const char* status = ISSData_DockingStatus();
  if (*status) UI_TextCentered(status, 49, C_YELLOW, 1);
}

static void draw3D(const ISSDock* docks) {
  // Vehicles first, so the station overlaps their docking collars.
  for (int i = 0; i < ISS_PORT_COUNT; ++i)
    if (docks && docks[i].vehicle != ISS_EMPTY) drawVehicle(PORTS[i], docks[i].vehicle);
  drawStation();
}

// The original line schematic, kept as an option for a lighter, simpler view.
namespace simple {
// Palette mirrors the airplane radar screen: gray station structure and white
// docked vehicles. Port badges and cards are shared with the 3D view.
static constexpr uint16_t STATION = C_GRAY;
static constexpr uint16_t VEHICLE = C_WHITE;
static constexpr int SCHEMATIC_UP = 7;

static void module(int x, int y, int w, int h) {
  gfx->drawRoundRect(x, y - SCHEMATIC_UP, w, h, 4, STATION);
}

static void drawStationSimple() {
  gfx->drawFastHLine(175, 130 - SCHEMATIC_UP, 9, STATION);
  gfx->drawFastHLine(221, 130 - SCHEMATIC_UP, 9, STATION);
  gfx->drawFastHLine(252, 130 - SCHEMATIC_UP, 8, STATION);
  gfx->drawFastHLine(300, 130 - SCHEMATIC_UP, 8, STATION);
  module(128, 117, 48, 27);  // Zvezda
  module(183, 119, 39, 23);  // Zarya
  module(229, 117, 24, 28);  // Unity
  module(259, 117, 42, 27);  // Destiny
  module(307, 117, 46, 28);  // Harmony
  module(141, 105, 17, 13);  // Poisk
  module(199, 141, 17, 13);  // Rassvet
  module(157, 143, 19, 13);  // Nauka
  gfx->drawCircle(166, 156 - SCHEMATIC_UP, 4, STATION);  // Prichal
}

static Point oriented(const Port& port, int along, int across) {
  along = along * 6 / 5;
  across = across * 6 / 5;
  const auto& d = port.direction;
  return {port.dock.x + d.x*along - d.y*across,
          port.dock.y + d.y*along + d.x*across};
}

static void rect(const Port& port, int a0, int b0, int a1, int b1) {
  const Point p = oriented(port, a0, b0), q = oriented(port, a1, b1);
  gfx->drawRect(std::min(p.x, q.x), std::min(p.y, q.y), abs(q.x - p.x) + 1,
                abs(q.y - p.y) + 1, VEHICLE);
}

static void circle(const Port& port, int along, int across, int radius) {
  const auto p = oriented(port, along, across);
  gfx->drawCircle(p.x, p.y, radius + 1, VEHICLE);
}

static void polygon(const Port& port, const Point* points, size_t count) {
  Point previous = oriented(port, points[count - 1].x, points[count - 1].y);
  for (size_t i = 0; i < count; ++i) {
    const Point p = oriented(port, points[i].x, points[i].y);
    gfx->drawLine(previous.x, previous.y, p.x, p.y, VEHICLE);
    previous = p;
  }
}

static void drawVehicleSimple(const Port& port, ISSVehicle vehicle) {
  const auto tip = oriented(port, 3, 0);
  gfx->drawLine(port.dock.x, port.dock.y, tip.x, tip.y, VEHICLE);
  switch (vehicle) {
    case ISS_DRAGON: {
      static constexpr Point HULL[] = {{3,-2}, {13,-6}, {22,-6}, {22,6}, {13,6}, {3,2}};
      polygon(port, HULL, sizeof(HULL) / sizeof(*HULL));
      const Point a = oriented(port, 13, -6), b = oriented(port, 13, 6);
      gfx->drawLine(a.x, a.y, b.x, b.y, VEHICLE);
      break;
    }
    case ISS_STARLINER: {
      static constexpr Point HULL[] = {{3,-3}, {11,-7}, {18,-7}, {20,-5},
                                       {20,5}, {18,7}, {11,7}, {3,3}};
      polygon(port, HULL, sizeof(HULL) / sizeof(*HULL));
      break;
    }
    case ISS_SOYUZ:
    case ISS_PROGRESS:
      rect(port, 14, -4, 22, 4);
      rect(port, 16, -12, 19, -4);
      rect(port, 16, 4, 19, 12);
      if (vehicle == ISS_SOYUZ) {
        circle(port, 7, 0, 4);
        rect(port, 11, -3, 14, 3);
      } else {
        rect(port, 3, -3, 9, 3);
        rect(port, 9, -5, 14, 5);
      }
      break;
    case ISS_CYGNUS:
      rect(port, 3, -5, 16, 5);
      rect(port, 16, -3, 22, 3);
      circle(port, 19, -8, 4);
      circle(port, 19, 8, 4);
      break;
    case ISS_HTV:
      rect(port, 3, -5, 21, 5);
      rect(port, 13, -12, 16, -5);
      rect(port, 13, 5, 16, 12);
      break;
    case ISS_DREAM_CHASER: {
      static constexpr Point HULL[] = {{3,0}, {15,-9}, {22,-3}, {22,3}, {15,9}};
      polygon(port, HULL, sizeof(HULL) / sizeof(*HULL));
      break;
    }
    case ISS_OTHER:
      rect(port, 3, -4, 17, 4);
      break;
    case ISS_EMPTY:
      break;
  }
}

void draw() {
  const ISSDock* docks = ISSData_Docks();
  drawStationSimple();
  for (int i = 0; i < ISS_PORT_COUNT; ++i)
    if (docks && docks[i].vehicle != ISS_EMPTY) drawVehicleSimple(PORTS[i], docks[i].vehicle);
}
}

void ISSDiagram_Draw() {
  const ISSDock* docks = ISSData_Docks();
  if (Settings_Iss3D()) draw3D(docks);
  else simple::draw();
  drawPortStatus(docks);
}
