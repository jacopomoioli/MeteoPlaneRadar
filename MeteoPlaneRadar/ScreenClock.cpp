// =============================================================================
//  MeteoPlaneRadar
//  Screen: clock, date, current weather and a seconds ring.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Board:   Waveshare ESP32-S3-Touch-LCD-2.1 (round 480x480 display, ST7701)
// =============================================================================
#include "ScreenClock.h"
#include "Settings.h"
#include "Outside.h"
#include "Forecast.h"
#include "WxIcon.h"
#include "NightMode.h"
#include "Layout.h"
#include "Lang.h"
#include "SmoothDraw.h"
#include "UI.h"
#include "Display_ST7701.h"
#include "Config.h"
#include "AAFont.h"
#include "Moon.h"
#include "WorldClock.h"

#include <time.h>
#include <math.h>
#include <stdio.h>

#define CX (LCD_WIDTH / 2)
#define CY (LCD_HEIGHT / 2)

// Vertical stack, read top to bottom: date, time, conditions, then
// wind (layout A) or the bottom rows of layouts C and D. The positions live in
// ClockLay below (0.9.3).
#define WX_ICON_R   26
// Pixel font: the time at text size 10 (0.9.3, was 8) - 60 x 80 px a character,
// "16:59" 300 px wide, digits 70 px tall.
#define PX_CLK_SIZE 10

static int s_lastMin = -1;
static int s_lastSec = -1;
static const WorldClockZone* s_lastZones[CLOCK_ZONE_SLOTS] = {};

void ScreenClock_Enter() { s_lastMin = -1; s_lastSec = -1; }

bool ScreenClock_Tick() {
  if (!Outside_TimeValid()) return false;
  time_t now = time(nullptr);
  struct tm lt; localtime_r(&now, &lt);
  bool zonesChanged = false;
  for (uint8_t i = 0; i < CLOCK_ZONE_SLOTS; ++i) {
    const auto* zone = Settings_ClockZone(i);
    zonesChanged |= zone != s_lastZones[i];
    s_lastZones[i] = zone;
  }
  // With the ring off there is nothing on this screen that changes faster than
  // once a minute, apart from settings changes.
  if (Settings_SecondsStyle() == SEC_STYLE_OFF) {
    const bool changed = zonesChanged || lt.tm_min != s_lastMin;
    s_lastMin = lt.tm_min;
    return changed;
  }
  const bool changed = zonesChanged || lt.tm_sec != s_lastSec;
  s_lastSec = lt.tm_sec;
  s_lastMin = lt.tm_min;
  return changed;
}

bool ScreenClock_HandleTap(int x, int y) {
  (void)x; (void)y;
  if (Settings_NightAuto()) return false;    // automatic mode owns the decision
  NightMode_Toggle();
  return true;
}

// Scale an RGB565 colour towards black. Used for the comet tail, where a fixed
// second colour would just be a bright block rather than a fading trail.
static uint16_t dim(uint16_t c, uint8_t num, uint8_t den) {
  if (den == 0) return 0;
  uint16_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
  r = (uint16_t)((uint32_t)r * num / den);
  g = (uint16_t)((uint32_t)g * num / den);
  b = (uint16_t)((uint32_t)b * num / den);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// Position of second `s` on the ring. 0 at the top, clockwise.
static void secPos(int s, float r, float* x, float* y) {
  const float a = (s * 6.0f - 90.0f) * 0.0174532925f;
  *x = CX + r * cosf(a);
  *y = CY + r * sinf(a);
}

static void drawSecondsRing(int sec) {
  const uint8_t style = Settings_SecondsStyle();
  if (style == SEC_STYLE_OFF) return;
  const int R = LY_SEC_RING_R;
  const uint16_t on  = Settings_SecondsColor();
  const uint16_t off = C_DKGRAY;
  // 0.9.2: every fifth second (5, 10 ... 60) is a slightly bigger dot in the
  // same colour, like the five-minute marks on a dial, so the ring reads at a
  // glance. FIVE() is the extra radius.
#define FIVE(i) (((i) % 5 == 0) ? 1 : 0)

  switch (style) {
    case SEC_STYLE_DOTS:
      for (int i = 0; i < 60; i++) {
        float x, y; secPos(i, R, &x, &y);
        if (i <= sec) Smooth_Disc(x, y, 3 + FIVE(i), on);
        else          Smooth_Disc(x, y, 2 + FIVE(i), off);
      }
      break;

    case SEC_STYLE_LINE: {
      // A continuous arc. Drawn as 60 short chords rather than with drawArc,
      // which the GFX build here does not have.
      float px = 0, py = 0;
      for (int i = 0; i <= 60; i++) {
        float x, y; secPos(i, R, &x, &y);
        if (i > 0) Smooth_Line(px, py, x, y, 1, (i <= sec) ? on : off);
        px = x; py = y;
      }
      // Five-second marks on the arc (0.9.2).
      for (int i = 0; i < 60; i += 5) {
        float x, y; secPos(i, R, &x, &y);
        Smooth_Disc(x, y, 3, (i <= sec) ? on : off);
      }
      // A little weight on the leading end so the arc has a visible head.
      float hx, hy; secPos(sec, R, &hx, &hy);
      Smooth_Disc(hx, hy, 4, on);
      break;
    }

    case SEC_STYLE_COMET: {
      const int TAIL = 12;
      for (int i = 0; i < 60; i++) {          // faint track underneath
        float x, y; secPos(i, R, &x, &y);
        if (FIVE(i)) Smooth_Disc(x, y, 2, off);   // five-second marks (0.9.2)
        else         gfx->drawPixel((int)lroundf(x), (int)lroundf(y), off);
      }
      for (int k = TAIL; k >= 0; k--) {
        int i = sec - k;
        if (i < 0) i += 60;
        float x, y; secPos(i, R, &x, &y);
        uint16_t c = dim(on, (uint8_t)(TAIL + 1 - k), (uint8_t)(TAIL + 1));
        Smooth_Disc(x, y, ((k == 0) ? 4 : (k < 4 ? 3 : 2)) + FIVE(i), c);
      }
      break;
    }
  }
#undef FIVE
}

// -----------------------------------------------------------------------------
//  The smooth typefaces (0.8.0)
//
//  Same stack as the pixel version below - date, time, conditions, wind - but
//  positioned by BASELINE, because that is how outline fonts are measured. The
//  digits are tabular (every one the same width), so the time does not shuffle
//  sideways as the minutes tick over.
// -----------------------------------------------------------------------------

// --- 0.9.3: three layouts, chosen on the web (Settings_ClockLayout) -------------
//   A (CLOCK_LAYOUT_BASIC)  date, time, weather and wind spread over the face
//   C (CLOCK_LAYOUT_SUN)    + today's max / min and sunrise / sunset at the bottom
//   D (CLOCK_LAYOUT_HOURS)  + the next hours: three cells, +2 h, +4 h, +6 h
// In C and D the wind joins the weather row to make room.
struct ClockLay {
  int aaDate, aaClk, aaWx, aaWind;      // smooth fonts: baselines, row centre
  int pxDate, pxClk, pxWx, pxWind;      // pixel font: tops, row centre
  bool windInRow;                       // wind on the weather row (no own line)
  int iconRadius = WX_ICON_R;
};
static const ClockLay LAY_A = { 158, 290, 338, 398,   126, 168, 304, 362,  false };
static const ClockLay LAY_X = { 146, 272, 316,   0,   106, 148, 278,   0,  true  };
static const ClockLay LAY_D = { 132, 252, 296,   0,   116, 156, 278,   0,  true  };
// With city clocks, keep conditions together below the time. The detail
// layouts move the whole stack up to leave room for their last two rows.
static const ClockLay LAY_ALT_BASIC  = {119, 226, 354, 0,   98, 156, 340, 0, true, 20};
static const ClockLay LAY_ALT_DETAIL = { 96, 194, 303, 0,   73, 115, 290, 0, true, 19};
static constexpr uint8_t ALT_CLOCK_SCALE = 84;

static ClockLay clockLay(bool worldClocks) {
  const uint8_t l = Settings_ClockLayout();
  if (worldClocks) return l == CLOCK_LAYOUT_BASIC ? LAY_ALT_BASIC : LAY_ALT_DETAIL;
  return l == CLOCK_LAYOUT_BASIC ? LAY_A : (l == CLOCK_LAYOUT_HOURS ? LAY_D : LAY_X);
}

static void drawWorldClocks(const AAFontSet* fs, const ClockLay& L, time_t utc,
                            const WorldClockZone* const* zones, int count) {
  if (!count) return;
  const int column = fs && count == 3 ? 136 : 150;
  int labelScale = 90;
  if (fs && count > 1) {
    // Keep every label the same size, even if one of the cities is long.
    for (int i = 0; i < count; ++i) {
      const int width = AAFont_TextW(fs->small, zones[i]->city);
      if (width > 0) labelScale = min(labelScale, (column - 10) * 100 / width);
    }
  }
  const int labelY = fs ? L.aaClk + 38 : L.pxClk + 87;
  const int timeY = labelY + (fs ? 9 : 22);
  const int top = labelY - (fs ? 24 : 2);
  Layout_ReserveBand(top, timeY + (fs ? 32 : 24) - top);
  for (int i = 0; i < count; ++i) {
    const auto& zone = *zones[i];
    const int cx = CX + column * (2 * i + 1 - count) / 2;
    const int x = cx - column / 2;
    time_t shifted = utc + WorldClock_OffsetMinutes(zone, utc) * 60;
    struct tm city;
    if (!gmtime_r(&shifted, &city)) continue;
    char hhmm[8];
    snprintf(hhmm, sizeof(hhmm), "%02d:%02d", city.tm_hour, city.tm_min);
    if (fs)
      AAFont_DrawCentered(fs->small, zone.city, cx, labelY, C_GRAY, labelScale);
    else
      UI_TextCenteredIn(zone.city, x, column, labelY, C_GRAY, 2);
    UI_TextCenteredIn(hhmm, x, column, timeY, Settings_ClockColor(), fs ? 4 : 3);
  }
}

// Bottom rows of C and D. Kept above the day/night hint (LY_FOOTER).
#define BOT1_AA   344     // D: icon row centre
#define BOT2_AA   377     // D: hour labels baseline
#define BOT3_AA   405     // D: rain baseline
// 0.9.7: C is the Sun and the Moon - the Moon's icon shows its phase; today's
// max / min moved into the weather row.
#define SUNR_AA   372     // C: sunrise / sunset baseline
#define MOONR_AA  400     // C: moonrise / moonset baseline
#define SUNR_PX   328     // pixel: C sun row top
#define MOONR_PX  360     // pixel: C moon row top
#define RS_ARROW  10      // width of the rise / set triangle
#define HR1_PX    332     // pixel D: icon row centre
#define HR2_PX    356     // pixel D: hour labels top
#define HR3_PX    380     // pixel D: rain top
#define HOUR_STEP 114     // D: distance between the cells
#define HOUR_R    13      // D: icon radius

// Is it night at t? From the sunrise / sunset of today and tomorrow; without
// them, the current day/night state.
static bool nightAt(time_t t) {
  const int n = Forecast_DayCount();
  const FcDay* d = Forecast_Days();
  for (int i = 0; i < n && i < 2; i++) {
    if (!d[i].sunrise || !d[i].sunset) continue;
    if (t >= d[i].sunrise && t < d[i].sunset) return false;
  }
  if (n > 0 && d[0].sunrise) return true;
  return Settings_IsNight();
}

static void hhmmOf(char* b, size_t n, time_t t) {
  struct tm x; localtime_r(&t, &x);
  snprintf(b, n, "%d:%02d", x.tm_hour, x.tm_min);
}

// --- The Moon (0.9.7) --------------------------------------------------------
// tools/textcheck walks a whole lunation through this; 0 = now.
static time_t s_moonTest = 0;
void ScreenClock_TestMoonTime(time_t t) { s_moonTest = t; }
static time_t moonNow() { return s_moonTest ? s_moonTest : time(nullptr); }

// Rise and set for the local day of lt at the place the forecast is for,
// worked out on the device (Moon.cpp) - once a day, or after the place changes.
// A missing event can fall on the following local day.
static bool moonToday(const struct tm& lt, char* rs, char* ss, size_t n, double* phase) {
  if (!Settings_HasLocation()) return false;
  static int    s_ymd = 0;
  static double s_lat = 0, s_lon = 0;
  static time_t s_rise = 0, s_set = 0;
  const int ymd = (lt.tm_year + 1900) * 10000 + (lt.tm_mon + 1) * 100 + lt.tm_mday;
  const double la = Settings_Lat(), lo = Settings_Lon();
  if (ymd != s_ymd || la != s_lat || lo != s_lon) {
    struct tm m = lt;
    m.tm_hour = m.tm_min = m.tm_sec = 0;
    m.tm_isdst = -1;
    const time_t midnight = mktime(&m);
    Moon_Times(midnight, la, lo, &s_rise, &s_set);
    if (!s_rise || !s_set) {
      m.tm_mday++;
      m.tm_isdst = -1;
      time_t nextRise, nextSet;
      Moon_Times(mktime(&m), la, lo, &nextRise, &nextSet);
      if (!s_rise) s_rise = nextRise;
      if (!s_set) s_set = nextSet;
    }
    s_ymd = ymd; s_lat = la; s_lon = lo;
  }
  auto formatMoonTime = [&](char* out, time_t event) {
    if (!event) { snprintf(out, n, "--"); return; }
    struct tm eventDate;
    localtime_r(&event, &eventDate);
    snprintf(out, n, "%d:%02d%s", eventDate.tm_hour, eventDate.tm_min,
             eventDate.tm_yday == lt.tm_yday ? "" : "+1");
  };
  formatMoonTime(rs, s_rise);
  formatMoonTime(ss, s_set);
  *phase = Moon_Phase(moonNow());
  return true;
}

// The room a row of height h has at y: the chord at its narrower edge.
static int rowRoom(int top, int h) {
  const int a = Layout_ChordHalf(top), b = Layout_ChordHalf(top + h);
  return 2 * (a < b ? a : b) - 24;
}

static void clockWind(char* out, size_t cap, int direction) {
  char unit[9];
  Forecast_FormatWindUnit(unit, sizeof(unit), direction);
  snprintf(out, cap, "%d %s", (int)lroundf(Forecast_CurrentWind()), unit);
}

static void drawSmooth(const AAFontSet* fs, const struct tm& lt, const ClockLay& L, uint8_t scale) {
  const uint8_t lay = Settings_ClockLayout();
  const int sa = fs->small->ascent;

  // --- Date ---
  char date[48];
  snprintf(date, sizeof(date), "%s %d %s",
           Lang_WeekdayShort(lt.tm_wday), lt.tm_mday, Lang_MonthName(lt.tm_mon));
  {
    char weekDate[48];
    snprintf(weekDate, sizeof(weekDate), "%s", date);
    const size_t len = strlen(weekDate);
    if (strftime(weekDate + len, sizeof(weekDate) - len, "  W%V", &lt) &&
        AAFont_TextW(fs->small, weekDate) <= rowRoom(L.aaDate - sa, sa + 4))
      snprintf(date, sizeof(date), "%s", weekDate);
    const int w = AAFont_TextW(fs->small, date);
    Layout_Reserve(CX - w / 2 - 4, L.aaDate - sa - 4, w + 8, sa + 12);
    AAFont_DrawCentered(fs->small, date, CX, L.aaDate, C_GRAY);
  }

  // --- HH:MM ---
  char hhmm[8];
  snprintf(hhmm, sizeof(hhmm), "%02d:%02d", lt.tm_hour, lt.tm_min);
  {
    const int w = AAFont_TextW(fs->big, hhmm) * scale / 100;
    const int a = fs->big->ascent * scale / 100;
    Layout_Reserve(CX - w / 2 - 4, L.aaClk - a - 4, w + 8, a + 8);
    AAFont_DrawCentered(fs->big, hhmm, CX, L.aaClk, Settings_ClockColor(), scale);
  }

  if (!Forecast_CurrentValid()) return;

  // --- Icon, temperature, rain (and in C/D the wind) on one row ---
  char tbuf[16], pbuf[16], wbuf[16];
  snprintf(tbuf, sizeof(tbuf), "%d °C", (int)lroundf(Forecast_CurrentTemp()));
  const float p = Forecast_CurrentPrecip();
  const bool hasRain = (p >= 0.05f);
  if (hasRain) snprintf(pbuf, sizeof(pbuf), "%.1f mm", p);
  clockWind(wbuf, sizeof(wbuf), Forecast_CurrentWindDir());

  // 0.9.7: in C today's max / min joins this row (its line went to the Moon).
  char mmx[24] = "";
  if (lay == CLOCK_LAYOUT_SUN && Forecast_DayCount() > 0) {
    const FcDay& d0 = Forecast_Days()[0];
    snprintf(mmx, sizeof(mmx), "%d°/%d°", (int)lroundf(d0.tmax), (int)lroundf(d0.tmin));
  }
  const int r = L.iconRadius;
  const int iconW = 2 * r;
  const int tw    = AAFont_TextW(fs->mid, tbuf);
  const int mw    = mmx[0] ? AAFont_TextW(fs->small, mmx) : 0;
  const int pw    = hasRain ? AAFont_TextW(fs->small, pbuf) : 0;
  int ww          = L.windInRow ? AAFont_TextW(fs->small, wbuf) : 0;
  const int gap   = 16;
  auto rowW = [&](bool w) {
    return iconW + gap + tw + (mw ? 16 + mw : 0) + (hasRain ? 18 + pw : 0) + (w ? 18 + ww : 0);
  };
  // Rain goes before wind: a row too wide for the disc loses the wind, not
  // the whole row (which is what a failed claim used to do).
  bool wind = L.windInRow;
  const int weatherRoom = rowRoom(L.aaWx - r - 3, 2 * r + 6);
  if (wind && rowW(true) > weatherRoom) {
    clockWind(wbuf, sizeof(wbuf), -1);
    ww = AAFont_TextW(fs->small, wbuf);
    wind = rowW(true) <= weatherRoom;
  }
  const int totalW = rowW(wind);
  const int x0 = CX - totalW / 2;
  if (Layout_Claim(x0 - 6, L.aaWx - r - 3, totalW + 12, 2 * r + 6)) {
    WxIcon_Draw(x0 + r, L.aaWx, r, Forecast_CurrentCode(), Settings_IsNight());
    int x = AAFont_Draw(fs->mid, tbuf, x0 + iconW + gap, L.aaWx + fs->mid->ascent / 2, C_WHITE);
    if (mw) x = AAFont_Draw(fs->small, mmx, x + 16, L.aaWx + sa / 2, C_YELLOW);
    if (hasRain) x = AAFont_Draw(fs->small, pbuf, x + 18, L.aaWx + sa / 2, C_CYAN);
    if (wind) AAFont_Draw(fs->small, wbuf, x + 18, L.aaWx + sa / 2, C_GRAY);
  }

  // --- Wind on its own line (A) ---
  if (!L.windInRow) {
    const int w = AAFont_TextW(fs->small, wbuf);
    if (Layout_Claim(CX - w / 2 - 6, L.aaWind - sa - 4, w + 12, sa + 12))
      AAFont_DrawCentered(fs->small, wbuf, CX, L.aaWind, C_GRAY);
  }

  // --- C: Sun, Moon, the Moon's phase (0.9.7) ---
  // Two rows with the same columns - icon, rise, set - so the times line up.
  if (lay == CLOCK_LAYOUT_SUN) {
    char sr[8] = "", st[8] = "", mr[8] = "", ms[8] = "";
    time_t rise = 0, set = 0;
    const bool sun = Forecast_SunTimes(&rise, &set);
    if (sun) { hhmmOf(sr, sizeof(sr), rise); hhmmOf(st, sizeof(st), set); }
    double ph = 0;
    const bool moon = moonToday(lt, mr, ms, sizeof(mr), &ph);
    const int ir = 9, AG = 5, CG = 22;
    int wR = 0, wS = 0;
    if (sun)  { wR = AAFont_TextW(fs->small, sr); wS = AAFont_TextW(fs->small, st); }
    if (moon) { { const int a = AAFont_TextW(fs->small, mr), b = AAFont_TextW(fs->small, ms); if (a > wR) wR = a; if (b > wS) wS = b; } }
    const int tot = 2 * ir + 14 + RS_ARROW + AG + wR + CG + RS_ARROW + AG + wS;
    auto row = [&](int y, bool isMoon, const char* r, const char* t) {
      int x = CX - tot / 2;
      const int cy = y - sa / 2;
      if (!Layout_Claim(x - 4, y - sa - 2, tot + 8, sa + 7)) return;   // 28 px a row
      if (isMoon) WxIcon_Moon(x + ir, cy, ir, ph, Settings_Lat() < 0);
      else        WxIcon_Draw(x + ir, cy, ir, 0, false);
      x += 2 * ir + 14;
      WxIcon_RiseSet(x, cy, RS_ARROW, true);
      AAFont_Draw(fs->small, r, x + RS_ARROW + AG, y, C_GRAY);
      x += RS_ARROW + AG + wR + CG;
      WxIcon_RiseSet(x, cy, RS_ARROW, false);
      AAFont_Draw(fs->small, t, x + RS_ARROW + AG, y, C_GRAY);
    };
    if (sun)  row(SUNR_AA, false, sr, st);
    if (moon) {
      row(MOONR_AA, true, mr, ms);       // its icon is the phase
    }
  }

  // --- D: the next hours ---
  if (lay == CLOCK_LAYOUT_HOURS && Forecast_Valid()) {
    const FcHour* h = Forecast_Hours();
    const int n = Forecast_HourCount();
    for (int i = 0; i < 3; i++) {
      const int idx = (i + 1) * 2;                        // +2 h, +4 h, +6 h
      if (idx >= n) break;
      const FcHour& e = h[idx];
      const int cx = CX + (i - 1) * HOUR_STEP;
      struct tm x; localtime_r(&e.t, &x);
      char lab[8], tb[8];
      snprintf(lab, sizeof(lab), "%d h", x.tm_hour);
      snprintf(tb, sizeof(tb), "%d°", (int)lroundf(e.temp));
      const bool rain = e.precip >= 0.05f;
      const int bottom = rain ? BOT3_AA : BOT2_AA;
      if (!Layout_Claim(cx - 46, BOT1_AA - HOUR_R - 2, 92, bottom - (BOT1_AA - HOUR_R) + 8)) continue;
      WxIcon_Draw(cx - 16, BOT1_AA, HOUR_R, e.code, nightAt(e.t));
      AAFont_Draw(fs->small, tb, cx + 2, BOT1_AA + sa / 2, C_WHITE);
      AAFont_DrawCentered(fs->small, lab, cx, BOT2_AA, C_GRAY);
      if (rain) {
        // The number in the row's font, "mm" a size smaller (the text face of
        // the same family through print()), so two neighbouring cells do not
        // run into each other.
        char rb[12]; snprintf(rb, sizeof(rb), "%.1f", e.precip);
        const int nw = AAFont_TextW(fs->small, rb);
        const int uw = Layout_TextW("mm", 2);
        const int x = cx - (nw + 3 + uw) / 2;
        AAFont_Draw(fs->small, rb, x, BOT3_AA, C_CYAN);
        gfx->setTextSize(2); gfx->setTextColor(C_CYAN);
        gfx->setCursor(x + nw + 3, BOT3_AA - 14);   // 6x8 cell: baseline at +7 * size
        gfx->print("mm");
      }
    }
  }
}

void ScreenClock_Draw() {
  gfx->fillScreen(C_BLACK);
  Layout_Begin();

  // The screen dots at the top belong to the screen manager - reserve their
  // band so nothing here can land on them.
  Layout_ReserveBand(LY_DOTS - 6, 12);

  if (!Outside_TimeValid()) {
    UI_TextCentered(T(S_WIFI_WAIT), CY - 8, C_YELLOW, 2);
    return;
  }

  time_t now = time(nullptr);
  struct tm lt; localtime_r(&now, &lt);

  // --- Seconds ring (outermost, drawn first) ---
  drawSecondsRing(lt.tm_sec);

  const AAFontSet* fs = AAFont_ClockSet(Settings_ClockFont());
  const WorldClockZone* zones[CLOCK_ZONE_SLOTS];
  int zoneCount = 0;
  for (uint8_t i = 0; i < CLOCK_ZONE_SLOTS; ++i) {
    if (const auto* zone = Settings_ClockZone(i)) zones[zoneCount++] = zone;
  }
  const ClockLay L = clockLay(zoneCount != 0);
  drawWorldClocks(fs, L, now, zones, zoneCount);
  if (fs) {
    drawSmooth(fs, lt, L, zoneCount ? ALT_CLOCK_SCALE : 100);
  } else {
    // --- Weekday and date (above the clock) ---
    char date[48];
    snprintf(date, sizeof(date), "%s %d %s",
             Lang_WeekdayShort(lt.tm_wday), lt.tm_mday, Lang_MonthName(lt.tm_mon));
    // Long dates can outgrow the chord at size 2 - drop
    // to size 1 rather than letting it run off the rim.
    uint8_t dsize = 2;
    const uint8_t lay = Settings_ClockLayout();
    if (Layout_TextW(date, 2) > 2 * Layout_ChordHalf(L.pxDate + 16) - 16) dsize = 1;
    char weekDate[48];
    snprintf(weekDate, sizeof(weekDate), "%s", date);
    const size_t len = strlen(weekDate);
    if (strftime(weekDate + len, sizeof(weekDate) - len, "  W%V", &lt) &&
        Layout_TextW(weekDate, dsize) <= rowRoom(L.pxDate, LY_CHAR_H(dsize)))
      snprintf(date, sizeof(date), "%s", weekDate);
    Layout_ReserveTextCentered(date, dsize, CX, L.pxDate);
    UI_TextCentered(date, L.pxDate, C_GRAY, dsize);

    // --- HH:MM ---
    // Reduce the main digits slightly when there are clocks below them.
    const uint8_t clockSize = zoneCount ? 9 : PX_CLK_SIZE;
    char hhmm[8];
    snprintf(hhmm, sizeof(hhmm), "%02d:%02d", lt.tm_hour, lt.tm_min);
    Layout_ReserveTextCentered(hhmm, clockSize, CX, L.pxClk);
    UI_TextCentered(hhmm, L.pxClk, Settings_ClockColor(), clockSize);

    // --- Current conditions: icon, temperature and rain on one row ---
    // All of it comes from the forecast request, so the row simply stays empty
    // until the first one lands.
    if (Forecast_CurrentValid()) {
      char tbuf[16], pbuf[16];
      // Space before the unit, as everywhere else in the project and as SI asks
      // for: "18 degC" and "18 °C" both want the gap, and "18°C" would be the
      // one spelling that is wrong either way.
      snprintf(tbuf, sizeof(tbuf), "%d %s", (int)lroundf(Forecast_CurrentTemp()),
               OUTSIDE_DEG_TEXT);

      // Precipitation shares the temperature's row: most of the time there is
      // none, and an empty row would pull the stack off centre.
      const float p = Forecast_CurrentPrecip();
      const bool hasRain = (p >= 0.05f);
      if (hasRain) snprintf(pbuf, sizeof(pbuf), "%.1f mm", p);

      char wbuf[16];
      clockWind(wbuf, sizeof(wbuf), Forecast_CurrentWindDir());
      // 0.9.7: in C today's max / min joins this row.
      char mmx[24] = "";
      if (lay == CLOCK_LAYOUT_SUN && Forecast_DayCount() > 0) {
        const FcDay& d0 = Forecast_Days()[0];
        snprintf(mmx, sizeof(mmx), "%d\xF8/%d\xF8", (int)lroundf(d0.tmax), (int)lroundf(d0.tmin));
      }
      const int r = L.iconRadius;
      const int iconW = 2 * r;
      const int tw    = Layout_TextW(tbuf, 3);
      const int mw    = mmx[0] ? Layout_TextW(mmx, 2) : 0;
      const int pw    = hasRain ? Layout_TextW(pbuf, 2) : 0;
      int ww          = L.windInRow ? Layout_TextW(wbuf, 2) : 0;
      const int gap   = 14;
      const int WY = L.pxWx;
      auto rowW = [&](bool w) {
        return iconW + gap + tw + (mw ? 14 + mw : 0) + (hasRain ? 18 + pw : 0) + (w ? 18 + ww : 0);
      };
      // Rain goes before wind (see the smooth version).
      bool wind = L.windInRow;
      const int weatherRoom = rowRoom(WY - r - 3, 2 * r + 6);
      if (wind && rowW(true) > weatherRoom) {
        clockWind(wbuf, sizeof(wbuf), -1);
        ww = Layout_TextW(wbuf, 2);
        wind = rowW(true) <= weatherRoom;
      }
      const int totalW = rowW(wind);
      const int x0 = CX - totalW / 2;

      if (Layout_Claim(x0 - 6, WY - r - 3, totalW + 12, 2 * r + 6)) {
        WxIcon_Draw(x0 + r, WY, r,
                    Forecast_CurrentCode(), Settings_IsNight());
        int x = x0 + iconW + gap;
        gfx->setTextSize(3);
        gfx->setTextColor(C_WHITE);
        gfx->setCursor(x, WY - 12);
        gfx->print(tbuf);
        x += tw;
        gfx->setTextSize(2);
        if (mw) {
          gfx->setTextColor(C_YELLOW);
          gfx->setCursor(x + 14, WY - 8);
          gfx->print(mmx);
          x += 14 + mw;
        }
        if (hasRain) {
          gfx->setTextColor(C_CYAN);
          gfx->setCursor(x + 18, WY - 8);
          gfx->print(pbuf);
          x += 18 + pw;
        }
        if (wind) {
          gfx->setTextColor(C_GRAY);
          gfx->setCursor(x + 18, WY - 8);
          gfx->print(wbuf);
        }
      }

      // --- Wind, on its own line (A) ---
      if (!L.windInRow) {
        const int w = Layout_TextW(wbuf, 2);
        if (Layout_Claim(CX - w / 2 - 6, L.pxWind - 3, w + 12, LY_CHAR_H(2) + 6)) {
          UI_TextCentered(wbuf, L.pxWind, C_GRAY, 2);
        }
      }

      // --- C: Sun, Moon, the Moon's phase (0.9.7) ---
      if (lay == CLOCK_LAYOUT_SUN) {
        char sr[8] = "", st[8] = "", mr[8] = "", ms[8] = "";
        time_t rise = 0, set = 0;
        const bool sun = Forecast_SunTimes(&rise, &set);
        if (sun) { hhmmOf(sr, sizeof(sr), rise); hhmmOf(st, sizeof(st), set); }
        double ph = 0;
        const bool moon = moonToday(lt, mr, ms, sizeof(mr), &ph);
        const int ir = 8, AG = 5, CG = 20, H = LY_CHAR_H(2);
        int wR = 0, wS = 0;
        if (sun)  { wR = Layout_TextW(sr, 2); wS = Layout_TextW(st, 2); }
        if (moon) { { const int a = Layout_TextW(mr, 2), b = Layout_TextW(ms, 2); if (a > wR) wR = a; if (b > wS) wS = b; } }
        const int tot = 2 * ir + 12 + RS_ARROW + AG + wR + CG + RS_ARROW + AG + wS;
        auto row = [&](int y, bool isMoon, const char* r, const char* t) {
          int x = CX - tot / 2;
          const int cy = y + H / 2;
          if (!Layout_Claim(x - 4, y - 4, tot + 8, H + 8)) return;
          if (isMoon) WxIcon_Moon(x + ir, cy, ir, ph, Settings_Lat() < 0);
          else        WxIcon_Draw(x + ir, cy, ir, 0, false);
          x += 2 * ir + 12;
          gfx->setTextSize(2);
          gfx->setTextColor(C_GRAY);
          WxIcon_RiseSet(x, cy, RS_ARROW, true);
          gfx->setCursor(x + RS_ARROW + AG, y); gfx->print(r);
          x += RS_ARROW + AG + wR + CG;
          WxIcon_RiseSet(x, cy, RS_ARROW, false);
          gfx->setCursor(x + RS_ARROW + AG, y); gfx->print(t);
        };
        if (sun)  row(SUNR_PX, false, sr, st);
        if (moon) {
          row(MOONR_PX, true, mr, ms);   // its icon is the phase
        }
      }

      // --- D: the next hours ---
      if (lay == CLOCK_LAYOUT_HOURS && Forecast_Valid()) {
        const FcHour* h = Forecast_Hours();
        const int n = Forecast_HourCount();
        for (int i = 0; i < 3; i++) {
          const int idx = (i + 1) * 2;
          if (idx >= n) break;
          const FcHour& e = h[idx];
          const int cx = CX + (i - 1) * HOUR_STEP;
          struct tm x; localtime_r(&e.t, &x);
          char lab[8], tb[8];
          snprintf(lab, sizeof(lab), "%dh", x.tm_hour);
          snprintf(tb, sizeof(tb), "%d\xF8", (int)lroundf(e.temp));
          const bool rain = e.precip >= 0.05f;
          const int bottom = (rain ? HR3_PX : HR2_PX) + 16;
          if (!Layout_Claim(cx - 46, HR1_PX - HOUR_R - 2, 92, bottom - (HR1_PX - HOUR_R) + 4)) continue;
          WxIcon_Draw(cx - 18, HR1_PX, HOUR_R, e.code, nightAt(e.t));
          gfx->setTextSize(2); gfx->setTextColor(C_WHITE);
          gfx->setCursor(cx + 2, HR1_PX - 8); gfx->print(tb);
          gfx->setTextColor(C_GRAY);              // centred on the cell, not the screen
          gfx->setCursor(cx - Layout_TextW(lab, 2) / 2, HR2_PX); gfx->print(lab);
          if (rain) {
            // Number at size 2, "mm" at size 1 on the same baseline.
            char rb[12]; snprintf(rb, sizeof(rb), "%.1f", e.precip);
            const int nw = Layout_TextW(rb, 2), uw = Layout_TextW("mm", 1);
            const int x = cx - (nw + 2 + uw) / 2;
            gfx->setTextColor(C_CYAN);
            gfx->setTextSize(2); gfx->setCursor(x, HR3_PX); gfx->print(rb);
            gfx->setTextSize(1); gfx->setCursor(x + nw + 2, HR3_PX + 7); gfx->print("mm");
          }
        }
      }
    }
  }   // pixel font

  // A quiet hint that a tap switches the look, but only when a tap actually
  // does something - with the automatic mode on it would be a lie.
  if (!Settings_NightAuto()) {
    const char* m = Settings_IsNight() ? "night" : "day";
    UI_TextCentered(m, LY_FOOTER, C_DKGRAY, 1);
  }
}
