#include "ISSDiagram.h"
#include "ISSData.h"
#include "Layout.h"
#include "UI.h"
#include <algorithm>

struct Point { int x, y; };
struct Port {
  const char* name;
  Point dock, direction, badge;
};

// A side view, with the Russian aft segment at left and Harmony at right.
static constexpr Port PORTS[ISS_PORT_COUNT] = {
  {"Harmony forward", {352, 130}, { 1, 0}, {389, 130}},
  {"Harmony zenith",  {325, 117}, { 0,-1}, {344, 94}},
  {"Harmony nadir",   {335, 144}, { 0, 1}, {361, 167}},
  {"Unity nadir",     {241, 144}, { 0, 1}, {268, 168}},
  {"Zvezda aft",      {128, 130}, {-1, 0}, {91, 130}},
  {"Poisk zenith",    {149, 105}, { 0,-1}, {174, 83}},
  {"Rassvet nadir",   {207, 153}, { 0, 1}, {231, 183}},
  {"Prichal nadir",   {166, 160}, { 0, 1}, {146, 177}},
};
// Palette mirrors the airplane radar screen: gray station structure, white
// docked vehicle, cyan open port on a dark card.
static constexpr uint16_t STATION = C_GRAY;
static constexpr uint16_t CARD = C_DKGRAY, EMPTY_CARD = C_BLACK;
static constexpr uint16_t VEHICLE = C_WHITE, OPEN_PORT = C_CYAN;
static constexpr int SCHEMATIC_UP = 7;
static constexpr int CARD_W = 172, CARD_TEXT_W = CARD_W - 25;

static void module(int x, int y, int w, int h) {
  gfx->drawRoundRect(x, y - SCHEMATIC_UP, w, h, 4, STATION);
}

static void drawStation() {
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

static void drawVehicle(const Port& port, ISSVehicle vehicle) {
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

static void portLetter(int i, int x, int y, uint16_t color) {
  // Fixed 5x7 glyphs keep the visible ink centered for every UI typeface.
  static constexpr uint8_t GLYPHS[][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,14}, {17,17,17,31,17,17,17},
  };
  gfx->drawCircle(x, y, 7, color);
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
  UI_TextCenteredIn(fitted, x, CARD_TEXT_W, y, color, size);
}

void ISSDiagram_Draw() {
  drawStation();
  const ISSDock* docks = ISSData_Docks();
  for (int i = 0; i < ISS_PORT_COUNT; ++i) {
    Port port = PORTS[i];
    port.dock.y -= SCHEMATIC_UP;
    port.badge.y -= SCHEMATIC_UP;
    const bool occupied = docks && docks[i].vehicle != ISS_EMPTY;
    const uint16_t color = occupied ? VEHICLE : docks ? OPEN_PORT : C_GRAY;
    if (occupied) {
      drawVehicle(port, docks[i].vehicle);
    } else {
      const auto socket = oriented(port, 7, 0);
      gfx->drawLine(port.dock.x, port.dock.y, socket.x, socket.y, color);
      gfx->fillCircle(socket.x, socket.y, 5, C_BLACK);
      gfx->drawCircle(socket.x, socket.y, 5, color);
    }
    portLetter(i, port.badge.x, port.badge.y, color);

    const int x = 60 + (i % 2) * 188;
    const int y = 188 + (i / 2) * 29;
    const char* name = occupied ? docks[i].name : docks ? "Open" : "Unknown";
    const int size = Layout_TextW(name, 2) <= CARD_TEXT_W ? 2 : 1;
    gfx->fillRoundRect(x, y, CARD_W, 28, 4, occupied ? CARD : EMPTY_CARD);
    portLetter(i, x + 12, y + 13, color);
    label(name, x + 22, y + (size == 2 ? 2 : 6), occupied ? C_WHITE : color, size);
    label(port.name, x + 22, y + 18, color, 1);
  }
  const char* status = ISSData_DockingStatus();
  if (*status) UI_TextCentered(status, 61, C_YELLOW, 1);
}
