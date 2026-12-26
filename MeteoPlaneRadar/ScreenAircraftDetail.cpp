#include "ScreenAircraftDetail.h"
#include "ADSB.h"
#include "AircraftTypes.h"
#include "Airline.h"
#include "Geo.h"
#include "Lang.h"
#include "Layout.h"
#include "PlaneIcon.h"
#include "PlanePhoto.h"
#include "Route.h"
#include "Settings.h"
#include "UI.h"

#include <math.h>
#include <string.h>

namespace {

struct Rect {
  int x, y, w, h;

  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

constexpr int CX = LCD_WIDTH / 2;
constexpr int CY = LCD_HEIGHT / 2;
constexpr Rect PANEL{CX - DETAIL_PW / 2, CY - DETAIL_PH / 2, DETAIL_PW, DETAIL_PH};
constexpr int LEFT = PANEL.x + 12;
constexpr int INNER_W = PANEL.w - 24;
constexpr Rect CLOSE{PANEL.x + PANEL.w - 58, PANEL.y + 2, 54, 54};
constexpr Rect PHOTO{LEFT + 204, PANEL.y + 154, 104, 96};
constexpr Rect FOLLOW{LEFT, PANEL.y + 254, 148, 34};
constexpr Rect WATCH{LEFT + 160, FOLLOW.y, 148, FOLLOW.h};
constexpr unsigned long PHOTO_WAIT_MS = 10000UL;
constexpr uint16_t CARD = 0x10A3;
constexpr uint16_t CHIP = 0x21A7;
constexpr uint16_t SECONDARY = 0xBE18;

static_assert(LY_LEGEND + 10 + LY_CHAR_H(1) <= PANEL.y, "Detail covers legend");
static_assert(PANEL.y + PANEL.h <= LY_RANGE, "Detail covers range");
static_assert((DETAIL_PW * DETAIL_PW + DETAIL_PH * DETAIL_PH) <=
              (LCD_WIDTH - 8) * (LCD_WIDTH - 8), "Detail corners must fit the round panel");
static_assert(LY_CHAR_W(2) * 8 <= 98, "Eight-character value must fit one column");

char s_hex[sizeof(Aircraft::hex)] = "";
Aircraft s_aircraft;
bool s_haveAircraft = false;
bool s_follow = false;
bool s_expanded = false;
int s_misses = 0;
unsigned long s_selectedAt = 0;
unsigned long s_receivedAt = 0;
unsigned long s_ageDrawn = 0;
const PlanePhoto* s_photoDrawn = nullptr;

unsigned long ageMs() { return millis() - s_receivedAt; }

bool refreshAircraft() {
  const int index = ADSB_DataHidden() ? -1 : ADSB_FindByHex(s_hex);
  if (index < 0) return false;
  s_aircraft = ADSB_List()[index];
  s_haveAircraft = true;
  s_receivedAt = millis() - ADSB_DataAgeMs();
  s_misses = 0;
  return true;
}

void selectMedia() {
  PlanePhoto_Select(s_haveAircraft ? &s_aircraft : nullptr);
  if (s_haveAircraft && Settings_ShowRoute()) {
    Route_Select(s_aircraft.callsign, s_aircraft.lat, s_aircraft.lon);
  } else {
    Route_Clear();
  }
}

// Canvas16 uses the selected typeface. Measure that typeface before falling
// back to the smaller size or clipping; never split a UTF-8 sequence.
void textFit(const char* text, int x, int y, int width, uint8_t size,
             uint8_t minSize, uint16_t color, bool centered = false) {
  int length = strlen(text);
  char clipped[96];
  if (length >= (int)sizeof(clipped)) return;
  int textWidth = Layout_TextW(text, size);
  while (textWidth > width && size > minSize) textWidth = Layout_TextW(text, --size);
  if (textWidth > width) {
    memcpy(clipped, text, length + 1);
    do {
      do { --length; } while (length > 0 && (clipped[length] & 0xC0) == 0x80);
      clipped[length] = '.';
      clipped[length + 1] = '\0';
      textWidth = Layout_TextW(clipped, size);
    } while (textWidth > width && length > 0);
    text = clipped;
  }
  if (textWidth > width) return;
  gfx->setTextSize(size);
  gfx->setTextColor(color);
  gfx->setCursor(centered ? x + (width - textWidth) / 2 : x, y);
  gfx->print(text);
}

void button(const Rect& rect, const char* text, bool active) {
  gfx->fillRoundRect(rect.x, rect.y, rect.w, rect.h, 8, CHIP);
  gfx->drawRoundRect(rect.x, rect.y, rect.w, rect.h, 8, active ? C_GREEN : SECONDARY);
  textFit(text, rect.x + 4, rect.y + (rect.h - LY_CHAR_H(2)) / 2,
          rect.w - 8, 2, 2, active ? C_GREEN : C_WHITE, true);
}

uint16_t interpolate565(uint16_t a, uint16_t b, unsigned weight) {
  const unsigned back = 256 - weight;
  const unsigned red = ((a >> 11) * back + (b >> 11) * weight) >> 8;
  const unsigned green = (((a >> 5) & 63) * back + ((b >> 5) & 63) * weight) >> 8;
  const unsigned blue = ((a & 31) * back + (b & 31) * weight) >> 8;
  return (red << 11) | (green << 5) | blue;
}

void drawPhoto(const PlanePhoto& photo, const Rect& rect) {
  const int w = rect.w, h = rect.h;
  if (w == photo.width && h == photo.height) {
    gfx->draw16bitRGBBitmap(rect.x, rect.y, photo.pixels, w, h);
    return;
  }
  const uint32_t stepX = ((uint32_t)(photo.width - 1) << 16) / max(1, w - 1);
  const uint32_t stepY = ((uint32_t)(photo.height - 1) << 16) / max(1, h - 1);

  // Smooth the cached thumbnail one row at a time.
  uint16_t row[LCD_WIDTH];
  for (int dy = 0; dy < h; ++dy) {
    const uint32_t fy = dy * stepY;
    const int sy = fy >> 16;
    const uint16_t* top = photo.pixels + sy * photo.width;
    const uint16_t* bottom = top + (sy + 1 < photo.height ? photo.width : 0);
    for (int dx = 0; dx < w; ++dx) {
      const uint32_t fx = dx * stepX;
      const int sx = fx >> 16;
      const int nextX = min(sx + 1, (int)photo.width - 1);
      const unsigned horizontal = (fx >> 8) & 255;
      const uint16_t upper = interpolate565(top[sx], top[nextX], horizontal);
      const uint16_t lower = interpolate565(bottom[sx], bottom[nextX], horizontal);
      row[dx] = interpolate565(upper, lower, (fy >> 8) & 255);
    }
    gfx->draw16bitRGBBitmap(rect.x, rect.y + dy, row, w, 1);
  }
}

void drawMedia(uint16_t iconColor, uint16_t topBearing, bool lost) {
  s_photoDrawn = PlanePhoto_Get();
  const int mediaHeight = PHOTO.h - 14;
  const char* caption;
  if (s_photoDrawn) {
    const PlanePhoto& photo = *s_photoDrawn;
    const float scale = min((float)PHOTO.w / photo.width, (float)mediaHeight / photo.height);
    const int w = max(1, (int)(photo.width * scale));
    const int h = max(1, (int)(photo.height * scale));
    drawPhoto(photo, {PHOTO.x + (PHOTO.w - w) / 2, PHOTO.y + (mediaHeight - h) / 2, w, h});
    caption = "Tap to expand";
  } else {
    const float radius = PlaneIcon_Radius(s_aircraft.icon, s_aircraft.hasTrack);
    if (radius > 0) {
      const float scale = min((mediaHeight - 8) / (2.0f * radius),
                              3.0f * Settings_PlaneIconScalePct() / 100.0f);
      float track = s_aircraft.track - topBearing;
      if (track < 0) track += 360;
      PlaneIcon_Draw(PHOTO.x + PHOTO.w / 2, PHOTO.y + mediaHeight / 2,
                     track, s_aircraft.hasTrack, s_aircraft.icon, lost ? C_GRAY : iconColor, scale);
    }
    const char* hex = s_aircraft.hex;
    const bool photoSupported = strlen(hex) == 6 && strspn(hex, "0123456789abcdefABCDEF") == 6;
    caption = !photoSupported ? "No photo" : millis() - s_selectedAt < PHOTO_WAIT_MS ?
              "Waiting for photo" : "No photo yet";
  }
  textFit(caption, PHOTO.x, PHOTO.y + PHOTO.h - LY_CHAR_H(1),
          PHOTO.w, 1, 1, s_photoDrawn ? C_CYAN : SECONDARY, true);
}

void drawEndpoint(const char* name, int x, int y, int width) {
  if (Layout_TextW(name, 2) > width) {
    char first[sizeof(RouteInfo::from)];
    for (const char* space = strchr(name, ' '); space; space = strchr(space + 1, ' ')) {
      const size_t count = space - name;
      if (count >= sizeof(first)) break;
      memcpy(first, name, count);
      first[count] = '\0';
      if (Layout_TextW(first, 2) <= width && Layout_TextW(space + 1, 2) <= width) {
        textFit(first, x, y + 3, width, 2, 2, C_CYAN, true);
        textFit(space + 1, x, y + 20, width, 2, 2, C_CYAN, true);
        return;
      }
    }
  }
  textFit(name, x, y + 12, width, 2, 1, C_CYAN, true);
}

void drawRoute() {
  const int y = PANEL.y + 57;
  gfx->fillRoundRect(LEFT, y, INNER_W, 39, 8, CHIP);
  const bool enabled = Settings_ShowRoute();
  const RouteInfo* route = enabled ? Route_Get() : nullptr;
  if (route && (route->from[0] || route->to[0])) {
    const char* from = route->from[0] ? route->from : "?";
    const char* to = route->to[0] ? route->to : "?";
    char line[2 * sizeof(RouteInfo::from) + 4];
    snprintf(line, sizeof(line), "%s > %s", from, to);
    if (Layout_TextW(line, 3) <= INNER_W - 12) {
      textFit(line, LEFT + 6, y + 8, INNER_W - 12, 3, 3, C_CYAN, true);
    } else {
      // Give both ends of a long route their own space so neither disappears.
      constexpr int endpointW = (INNER_W - 36) / 2;
      drawEndpoint(from, LEFT + 6, y, endpointW);
      textFit(">", CX - 6, y + 12, 12, 2, 2, C_CYAN, true);
      drawEndpoint(to, LEFT + INNER_W - 6 - endpointW, y, endpointW);
    }
  } else {
    const char* state = !enabled ? "Route disabled" : Route_GetState() == ROUTE_WAIT ?
                        T(S_ROUTE_WAIT) : "Route unavailable";
    textFit(state, LEFT + 6, y + 12, INNER_W - 12, 2, 2, SECONDARY, true);
  }
}

void value(const char* label, const char* number, const char* unit, int col, int row) {
  constexpr int columnW = 98;
  const int x = LEFT + 102 * col;
  const int y = PANEL.y + 154 + 24 * row;
  textFit(label, x, y, columnW, 1, 1, SECONDARY);
  int numberSize = 2;
  const int unitW = *unit ? Layout_TextW(unit, 1) + 4 : 0;
  if (Layout_TextW(number, numberSize) > columnW - unitW) numberSize = 1;
  const int numberY = y + LY_CHAR_H(1);
  textFit(number, x, numberY, columnW - unitW, numberSize, numberSize, C_WHITE);
  if (*unit) {
    const int unitX = x + min(Layout_TextW(number, numberSize), columnW - unitW) + 4;
    textFit(unit, unitX, numberY + 6, x + columnW - unitX, 1, 1, SECONDARY);
  }
}

float closestApproach(float distance, float bearing, unsigned long age, float* minutes) {
  if (!s_aircraft.hasGroundTrack || !s_aircraft.hasSpeed ||
      !isfinite(s_aircraft.track) || !isfinite(s_aircraft.gsKt) ||
      s_aircraft.onGround || s_aircraft.gsKt <= 1.0f || distance <= 0.001f) return -1;
  const float angle = (s_aircraft.track - bearing) * 0.0174532925f;
  const float kmPerMinute = s_aircraft.gsKt * 1.852f / 60.0f;
  *minutes = -distance * cosf(angle) / kmPerMinute - age / 60000.0f;
  // Only a near-term forecast of an approaching target is useful. Treat
  // reported speed and track as constant; this is horizontal distance only.
  return *minutes > 0 && *minutes <= 15 ? distance * fabsf(sinf(angle)) : -1;
}

void drawValues(float distance, float bearing, unsigned long age, bool lost) {
  const bool metric = Settings_MetricUnits();
  constexpr const char* degrees = OUTSIDE_DEG_SYMBOL ? "\xF8" : "deg";
  char number[22];
  if (s_aircraft.onGround) {
    value(T(S_ALTITUDE), "Ground", "", 0, 0);
  } else if (s_aircraft.hasAltitude && isfinite(s_aircraft.altFt)) {
    const float altitude = s_aircraft.altFt * (metric ? 0.3048f : 1.0f);
    if (altitude >= 999.5f && altitude < 99999.5f) {
      const long rounded = lroundf(altitude);
      snprintf(number, sizeof(number), "%ld,%03ld", rounded / 1000, rounded % 1000);
    } else {
      snprintf(number, sizeof(number), "%.0f", altitude);
    }
    value(T(S_ALTITUDE), number, metric ? "m" : "ft", 0, 0);
  } else {
    value(T(S_ALTITUDE), "-", "", 0, 0);
  }
  if (s_aircraft.hasSpeed && isfinite(s_aircraft.gsKt)) {
    snprintf(number, sizeof(number), "%.0f", s_aircraft.gsKt * (metric ? 1.852f : 1.0f));
    value(T(S_SPEED), number, metric ? "km/h" : "kt", 1, 0);
  } else {
    value(T(S_SPEED), "-", "", 1, 0);
  }
  if (s_aircraft.hasBaroRate && isfinite(s_aircraft.baroRate)) {
    snprintf(number, sizeof(number), metric ? "%.1f" : "%.0f",
             s_aircraft.baroRate * (metric ? 0.00508f : 1.0f));
    value(T(S_CLIMB), number, metric ? "m/s" : "ft/min", 0, 1);
  } else {
    value(T(S_CLIMB), "-", "", 0, 1);
  }
  if (s_aircraft.hasGroundTrack && isfinite(s_aircraft.track)) {
    snprintf(number, sizeof(number), "%03ld", (lroundf(s_aircraft.track) % 360 + 360) % 360);
    value(T(S_TRACK), number, degrees, 1, 1);
  } else {
    value(T(S_TRACK), "-", "", 1, 1);
  }
  snprintf(number, sizeof(number), "%.1f", distance);
  value("Horizontal dist.", distance >= 0 ? number : "-", distance >= 0 ? "km" : "", 0, 2);
  if (distance > 0.001f) {
    snprintf(number, sizeof(number), "%03ld", lroundf(bearing) % 360);
    value("Bearing", number, degrees, 1, 2);
  } else {
    value("Bearing", "-", "", 1, 2);
  }

  snprintf(number, sizeof(number), "%lu", age / (age < 60000UL ? 1000UL : 60000UL));
  value("Position age", number, age < 60000UL ? "s" : "min", 0, 3);
  float minutes;
  const float cpa = lost ? -1 : closestApproach(distance, bearing, age, &minutes);
  if (cpa >= 0) {
    char label[22];
    if (minutes < 1) snprintf(label, sizeof(label), "Closest <1 min");
    else snprintf(label, sizeof(label), "Closest ~%.0f min", minutes);
    snprintf(number, sizeof(number), "%.1f", cpa);
    value(label, number, "km", 1, 3);
  } else {
    value("Est. closest", "-", "", 1, 3);
  }
}

}  // namespace

const char* ScreenAircraftDetail_SelectedHex() { return s_hex; }
const Aircraft* ScreenAircraftDetail_Selected() { return s_haveAircraft ? &s_aircraft : nullptr; }
bool ScreenAircraftDetail_Open() { return s_hex[0] != '\0'; }
bool ScreenAircraftDetail_PhotoExpanded() { return s_expanded; }
bool ScreenAircraftDetail_Following() { return s_follow; }
bool ScreenAircraftDetail_Missing() { return s_misses > 0; }

bool ScreenAircraftDetail_IsWatched(const Aircraft& aircraft) {
  const char* watch = Settings_WatchCallsign();
  return watch && *watch && ((aircraft.callsign[0] && strcasecmp(aircraft.callsign, watch) == 0) ||
                             (aircraft.hex[0] && strcasecmp(aircraft.hex, watch) == 0));
}

void ScreenAircraftDetail_Select(const char* hex, bool follow) {
  snprintf(s_hex, sizeof(s_hex), "%s", hex);
  s_follow = follow;
  s_expanded = false;
  s_misses = 0;
  s_haveAircraft = false;
  s_photoDrawn = nullptr;
  s_selectedAt = millis();
  refreshAircraft();
  selectMedia();
#if TOUCH_DEBUG
  Serial.printf("SEL: selected hex=%s%s\n", s_hex, follow ? " (follow)" : "");
#endif
}

void ScreenAircraftDetail_Close(const char* reason) {
#if TOUCH_DEBUG
  if (s_hex[0]) Serial.printf("SEL: closed (%s) hex=%s\n", reason, s_hex);
#else
  (void)reason;
#endif
  s_hex[0] = '\0';
  s_follow = false;
  s_haveAircraft = false;
  s_expanded = false;
  s_misses = 0;
  s_photoDrawn = nullptr;
  selectMedia();
}

void ScreenAircraftDetail_PollSucceeded() {
  if (!ScreenAircraftDetail_Open()) return;
  if (refreshAircraft()) {
    selectMedia();
    return;
  }
  if (s_misses <= DETAIL_GRACE_POLLS) ++s_misses;
  if (!s_expanded && !s_follow && s_misses > DETAIL_GRACE_POLLS) {
    ScreenAircraftDetail_Close("aircraft left the feed");
  }
}

bool ScreenAircraftDetail_Tick() {
  PlanePhoto_Tick();
  const bool routeChanged = Route_TakeChanged();
  if (!ScreenAircraftDetail_Open()) return false;
  if (s_expanded) {
    const PlanePhoto* photo = PlanePhoto_GetExpanded();
    if (!photo) photo = PlanePhoto_Get();
    return s_photoDrawn != photo;
  }
  if (s_follow && (s_haveAircraft ? ageMs() : millis() - s_selectedAt) >= ADSB_STALE_MS) {
    ScreenAircraftDetail_Close("follow signal timed out");
    return true;
  }
  return routeChanged || (s_haveAircraft && ageMs() / 1000UL != s_ageDrawn) ||
         s_photoDrawn != PlanePhoto_Get();
}

static bool handlePhotoTap(int x, int y) {
  if (s_expanded) {
    s_expanded = false;
    s_misses = 0;  // Give an aircraft that left during the photo a normal grace period.
    return true;
  }
  if (!s_haveAircraft || !PlanePhoto_Get() || !PHOTO.contains(x, y)) return false;
  s_expanded = true;
  return true;
}

bool ScreenAircraftDetail_HandleTap(int x, int y) {
  if (!ScreenAircraftDetail_Open()) return false;
  if (handlePhotoTap(x, y)) return true;
  if (CLOSE.contains(x, y) || !PANEL.contains(x, y)) {
    ScreenAircraftDetail_Close("detail dismissed");
  } else if (s_haveAircraft && FOLLOW.contains(x, y)) {
    s_follow = !s_follow;
  } else if (s_haveAircraft && WATCH.contains(x, y)) {
    Settings_SetWatchCallsign(ScreenAircraftDetail_IsWatched(s_aircraft) ? "" :
                              s_aircraft.callsign[0] ? s_aircraft.callsign : s_aircraft.hex);
  }
  return true;
}

bool ScreenAircraftDetail_DrawExpanded() {
  if (!s_expanded) return false;
  const PlanePhoto* photo = PlanePhoto_GetExpanded();
  if (!photo) photo = PlanePhoto_Get();
  if (!photo) {
    s_expanded = false;
    return false;
  }
  s_photoDrawn = photo;
  // Inscribe the photo in the display circle, with room for a dismiss hint.
  const float scale = (LCD_WIDTH - 34) / hypotf(photo->width, photo->height);
  const int w = max(1, (int)(photo->width * scale));
  const int h = max(1, (int)(photo->height * scale));
  const int y = CY - h / 2;
  drawPhoto(*photo, {CX - w / 2, y, w, h});
  gfx->fillRect(CX - 55, 18, 110, 12, C_BLACK);
  textFit("Tap to close", CX - 55, 20, 110, 1, 1, C_WHITE, true);

  char credit[48];
  snprintf(credit, sizeof(credit), "Photo: %s", photo->photographer);
  const int creditY = min(y + h + 8, LCD_HEIGHT - 54);
  const int creditHalfWidth = min(142, Layout_ChordHalf(creditY + LY_CHAR_H(1) + 2) - 6);
  gfx->fillRect(CX - creditHalfWidth, creditY - 2, 2 * creditHalfWidth, 12, C_BLACK);
  textFit(credit, CX - creditHalfWidth + 3, creditY, 2 * creditHalfWidth - 6, 1, 1, C_WHITE, true);
  return true;
}

void ScreenAircraftDetail_Draw(uint16_t iconColor, uint16_t topBearing,
                               bool alert, bool alertWindow) {
  if (!ScreenAircraftDetail_Open()) return;
  gfx->fillRoundRect(PANEL.x, PANEL.y, PANEL.w, PANEL.h, 14, CARD);
  gfx->drawRoundRect(PANEL.x, PANEL.y, PANEL.w, PANEL.h, 14, C_CYAN);
  const int closeX = CLOSE.x + CLOSE.w / 2;
  const int closeY = CLOSE.y + CLOSE.h / 2;
  gfx->fillCircle(closeX, closeY, 22, C_RED);
  for (int offset = -1; offset <= 1; ++offset) {
    gfx->drawLine(closeX - 8, closeY - 8 + offset, closeX + 8, closeY + 8 + offset, C_WHITE);
    gfx->drawLine(closeX - 8, closeY + 8 + offset, closeX + 8, closeY - 8 + offset, C_WHITE);
  }

  const char* heading = s_haveAircraft && s_aircraft.callsign[0] ? s_aircraft.callsign : s_hex;
  textFit(heading, LEFT, PANEL.y + 10, CLOSE.x - LEFT - 6, 3, 3, C_YELLOW);
  if (!s_haveAircraft) {
    textFit("Awaiting aircraft data", LEFT, PANEL.y + 125, INNER_W, 2, 2, SECONDARY, true);
    return;
  }
  if (Settings_PlaneMapFlags() & PLANE_DETAIL_AIRLINE_NAME) {
    const AirlineOperator* airline = Airline_Find(s_aircraft.callsign, s_aircraft.reg);
    if (airline && airline->name)
      textFit(airline->name, LEFT, PANEL.y + 37, CLOSE.x - LEFT - 6, 2, 1, C_WHITE);
  }
  drawRoute();
  const char* model = s_aircraft.type[0] ? AircraftType_Name(s_aircraft.type) : nullptr;
  if (!model) model = s_aircraft.type[0] ? s_aircraft.type : "Unknown model";
  textFit(model, LEFT, PANEL.y + 102, INNER_W, 2, 1, C_WHITE);
  char reg[20], icao[16];
  snprintf(reg, sizeof(reg), "Reg: %s", s_aircraft.reg[0] ? s_aircraft.reg : "-");
  snprintf(icao, sizeof(icao), "ICAO: %s", s_aircraft.hex);
  textFit(reg, LEFT, PANEL.y + 122, 192, 2, 2, SECONDARY);
  textFit(icao, LEFT + 198, PANEL.y + 126, INNER_W - 198, 1, 1, SECONDARY);

  const unsigned long feedAge = ageMs();
  s_ageDrawn = feedAge / 1000UL;
  const float positionAge = s_aircraft.seenPosSec;
  const unsigned long age = feedAge + (isfinite(positionAge) && positionAge > 0 ?
                                       (unsigned long)(min(positionAge, 86400.0f) * 1000) : 0);
  const bool lost = s_misses > 0 || age > ADSB_STALE_MS;
  // Match the radar projection at the international date line.
  const double lon = Settings_Lon();
  const double planeLon = lon + remainder(s_aircraft.lon - lon, 360.0);
  float distance = -1, bearing = 0;
  if (isfinite(s_aircraft.lat) && isfinite(planeLon))
    Geo_DistBearing(Settings_Lat(), lon, s_aircraft.lat, planeLon, &distance, &bearing);

  char status[48];
  const char* category = Settings_PlaneMilitary() && s_aircraft.military ? "Military" : "";
  const char* signal = lost ? T(S_SIGNAL_LOST) : "";
  const char* reason = alert ? (alertWindow ? "In the window" : "Nearby alert") : "";
  snprintf(status, sizeof(status), "%s%s%s%s%s",
           reason, *reason && (*signal || *category) ? "  |  " : "",
           signal, *signal && *category ? "  |  " : "", category);
  textFit(status, LEFT, PANEL.y + 142, INNER_W, 1, 1, lost ? C_YELLOW : alert ? C_CYAN : C_ORANGE);

  drawValues(distance, bearing, age, lost);
  drawMedia(iconColor, topBearing, lost);
  button(FOLLOW, s_follow ? "Following" : "Follow", s_follow);
  const bool watching = ScreenAircraftDetail_IsWatched(s_aircraft);
  button(WATCH, watching ? "Unwatch" : "Watch", watching);
}
