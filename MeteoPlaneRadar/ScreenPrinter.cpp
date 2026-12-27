#include "ScreenPrinter.h"
#include <WiFi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "BambuPrinter.h"
#include "Layout.h"
#include "Outside.h"
#include "UI.h"

namespace {

constexpr int CX = LCD_WIDTH / 2;
constexpr int CY = 254;
constexpr int RING_OUTER = 204;
constexpr int RING_INNER = 184;
constexpr uint16_t TRACK = 0x2105;
constexpr uint16_t SECONDARY = 0xBDF7;
constexpr uint16_t BAMBU_GREEN = 0x0568;    // 00AE42
constexpr uint16_t LIGHT_GREEN = 0x4EEB;
constexpr uint16_t AMBER = 0xFE46;
constexpr uint16_t ALERT = 0xF9A7;
constexpr uint16_t SKY = 0x5D9F;
constexpr uint16_t HEAT = 0xFC66;

PrinterStatus shown;
uint32_t shownVersion = UINT32_MAX;
unsigned long lastDraw = 0;

// --- Ring --------------------------------------------------------------------
float coverage(float distance) { return distance <= 0 ? 0 : distance >= 1 ? 1 : distance; }

// Anti-aliased progress ring with round ends. fraction is clamped to 0..1.
void drawRing(float fraction, uint16_t color) {
  constexpr float middle = (RING_OUTER + RING_INNER) / 2.0f;
  constexpr float half = (RING_OUTER - RING_INNER) / 2.0f;
  fraction = fminf(fmaxf(fraction, 0), 1);
  const bool full = fraction >= 1, empty = fraction <= 0;
  const float angle = fraction * 2 * PI;
  const float endX = sinf(angle), endY = -cosf(angle);
  const float capX = endX * middle, capY = endY * middle;

  auto pixel = [&](int x, int y) {
    const float radius = sqrtf(x * x + y * y);
    const float ring = coverage(half + 0.5f - fabsf(radius - middle));
    if (ring <= 0) return;
    float filled = full ? 1 : 0;
    if (!full && !empty) {
      const bool afterStart = x >= 0;                    // clockwise from the top
      const bool beforeEnd = endX * y - endY * x <= 0;
      if (fraction <= 0.5f ? afterStart && beforeEnd : afterStart || beforeEnd) {
        filled = 1;
      } else {
        const float start = hypotf(x, y + middle), end = hypotf(x - capX, y - capY);
        filled = coverage(half + 0.5f - fminf(start, end));
      }
    }
    const uint16_t blended = UI_Blend565(TRACK, color, lroundf(filled * 15));
    gfx->drawPixel(CX + x, CY + y, UI_Blend565(C_BLACK, blended, lroundf(ring * 15)));
  };
  for (int y = -RING_OUTER; y <= RING_OUTER; ++y) {
    const int outer = lroundf(sqrtf(RING_OUTER * RING_OUTER - y * y)) + 1;
    const int hole = (RING_INNER - 1) * (RING_INNER - 1) - y * y;
    const int inner = hole > 0 ? static_cast<int>(sqrtf(hole)) : 0;
    for (int x = inner; x <= outer; ++x) {
      pixel(x, y);
      if (x) pixel(-x, y);
    }
  }
  // A dot marks the leading end.
  if (!empty && !full) gfx->fillCircle(CX + lroundf(capX), CY + lroundf(capY), 4, C_WHITE);
}

// --- Icons, about 20 x 20 px around their centre ------------------------------
void iconClock(int x, int y, uint16_t color) {
  gfx->drawCircle(x, y, 9, color);
  gfx->drawCircle(x, y, 8, color);
  gfx->fillRect(x - 1, y - 5, 2, 6, color);
  gfx->fillRect(x - 1, y - 1, 6, 2, color);
}

void iconFlag(int x, int y, uint16_t color) {
  gfx->fillRect(x - 7, y - 9, 2, 19, color);
  gfx->fillRect(x - 5, y - 9, 13, 10, color);
  for (int row = 0; row < 2; ++row)
    for (int column = 0; column < 3; ++column)
      if ((row + column) % 2) gfx->fillRect(x - 4 + column * 4, y - 8 + row * 4, 4, 4, C_BLACK);
}

void iconLayers(int x, int y, uint16_t color) {
  gfx->fillTriangle(x - 10, y - 4, x + 10, y - 4, x, y - 9, color);
  gfx->fillTriangle(x - 10, y - 4, x + 10, y - 4, x, y + 1, color);
  for (int offset : {4, 8}) {
    for (int stroke = 0; stroke < 2; ++stroke) {
      gfx->drawLine(x - 10, y - 4 + offset + stroke, x, y + 1 + offset + stroke, color);
      gfx->drawLine(x, y + 1 + offset + stroke, x + 10, y - 4 + offset + stroke, color);
    }
  }
}

void iconNozzle(int x, int y, uint16_t color) {
  gfx->fillRect(x - 4, y - 9, 9, 5, color);
  gfx->fillRect(x - 8, y - 3, 17, 5, color);
  gfx->fillTriangle(x - 7, y + 3, x + 7, y + 3, x, y + 9, color);
  gfx->fillRect(x - 1, y + 7, 3, 3, color);
}

void iconBed(int x, int y, uint16_t color) {
  gfx->fillRoundRect(x - 10, y + 5, 21, 4, 1, color);
  // Rising heat.
  for (int column : {-6, 0, 6}) {
    for (int stroke = 0; stroke < 2; ++stroke) {
      gfx->drawLine(x + column + stroke, y + 2, x + column - 2 + stroke, y - 2, color);
      gfx->drawLine(x + column - 2 + stroke, y - 2, x + column + 1 + stroke, y - 5, color);
      gfx->drawLine(x + column + 1 + stroke, y - 5, x + column - 1 + stroke, y - 9, color);
    }
  }
}

void iconChamber(int x, int y, uint16_t color) {
  gfx->drawRoundRect(x - 9, y - 9, 19, 19, 3, color);
  gfx->drawRoundRect(x - 8, y - 8, 17, 17, 2, color);
  gfx->fillRect(x - 1, y - 5, 3, 7, color);
  gfx->fillCircle(x, y + 4, 3, color);
}

void iconFan(int x, int y, uint16_t color) {
  gfx->fillCircle(x, y - 5, 3, color);
  gfx->fillCircle(x + 5, y, 3, color);
  gfx->fillCircle(x, y + 5, 3, color);
  gfx->fillCircle(x - 5, y, 3, color);
  gfx->fillCircle(x, y, 2, C_BLACK);
  gfx->fillCircle(x, y, 1, color);
}

void iconSpeed(int x, int y, uint16_t color) {
  for (int offset : {-6, 1}) {
    gfx->fillTriangle(x + offset, y - 6, x + offset, y + 6, x + offset + 6, y, color);
  }
}

// Swatch outline that stays visible with black filament.
uint16_t swatchEdge(uint16_t color) {
  const int light = (color >> 11) * 2 + ((color >> 5) & 63) * 2 + (color & 31);
  return light < 50 ? C_GRAY : color;
}

void iconSpool(int x, int y, const PrinterTray& tray) {
  const uint16_t color = tray.hasColor ? tray.color : C_GRAY;
  gfx->fillCircle(x, y, 10, color);
  gfx->drawCircle(x, y, 10, swatchEdge(color));
  gfx->fillCircle(x, y, 4, C_BLACK);
  gfx->drawCircle(x, y, 4, swatchEdge(color));
}

using Icon = void (*)(int, int, uint16_t);

// Icon and size-2 (or larger) text centred as one group on cx.
void labelled(Icon icon, const char* text, int cx, int y, uint16_t iconColor, uint16_t textColor, uint8_t size = 2) {
  constexpr int iconWidth = 21, gap = 7;
  const int width = Layout_TextW(text, size);
  const int left = cx - (iconWidth + gap + width) / 2;
  icon(left + iconWidth / 2, y + 4 * size, iconColor);
  UI_TextCenteredIn(text, left + iconWidth + gap, width, y, textColor, size);
}

// --- Text ---------------------------------------------------------------------
void formatRemaining(int minutes, char* out, size_t cap) {
  if (minutes >= 24 * 60) snprintf(out, cap, "%dd %dh", minutes / 1440, minutes / 60 % 24);
  else if (minutes >= 60) snprintf(out, cap, "%dh %02dm", minutes / 60, minutes % 60);
  else snprintf(out, cap, "%dm", minutes);
}

// Local time of day, with the weekday when the print ends on another date.
bool formatEnd(int minutes, char* out, size_t cap) {
  if (!Outside_TimeValid()) return false;
  const time_t now = time(nullptr);
  // The printer counts in whole minutes; keep the estimate still in between.
  time_t end = now + minutes * 60 - static_cast<time_t>((millis() - shown.remainingAt) / 1000);
  if (end < now) end = now;
  struct tm today, then;
  if (!localtime_r(&now, &today) || !localtime_r(&end, &then)) return false;
  const bool sameDay = today.tm_yday == then.tm_yday && today.tm_year == then.tm_year;
  strftime(out, cap, sameDay ? "%H:%M" : "%a %H:%M", &then);
  return true;
}

void formatTemperature(float current, float target, char* out, size_t cap) {
  if (current < 0) strlcpy(out, "--", cap);
  else if (target > 0) snprintf(out, cap, "%ld/%ld\xF8", lroundf(current), lroundf(target));
  else snprintf(out, cap, "%ld\xF8", lroundf(current));
}

// Shorten to fit, on a UTF-8 boundary.
void fitText(const char* text, int width, uint8_t size, char* out, size_t cap) {
  strlcpy(out, text, cap - 3);
  if (Layout_TextW(out, size) <= width && strlen(text) < cap - 3) return;
  size_t n = strlen(out);
  while (n) {
    do --n; while (n && (static_cast<unsigned char>(out[n]) & 0xC0) == 0x80);
    strcpy(out + n, "...");
    if (Layout_TextW(out, size) <= width) return;
  }
}

struct Look {
  const char* title;
  uint16_t color;
};

Look lookOf(PrinterPhase phase) {
  switch (phase) {
    case PrinterPhase::Idle: return {"Ready", SECONDARY};
    case PrinterPhase::Preparing: return {"Preparing", SKY};
    case PrinterPhase::Printing: return {"Printing", LIGHT_GREEN};
    case PrinterPhase::Paused: return {"Paused", AMBER};
    case PrinterPhase::Finished: return {"Finished", LIGHT_GREEN};
    case PrinterPhase::Failed: return {"Stopped", ALERT};
    default: return {"Printer", SECONDARY};
  }
}

// --- Sections -------------------------------------------------------------------
void drawTrays(const PrinterReport& report, int y) {
  const PrinterUnit* unit = BambuReport_ActiveUnit(report);
  if (!unit) return;
  const int count = unit->id >= 128 ? 1 : PrinterUnit::Slots;
  constexpr int width = 34, height = 16, gap = 10;
  int x = CX - (count * width + (count - 1) * gap) / 2;
  for (int slot = 0; slot < count; ++slot, x += width + gap) {
    const PrinterTray& tray = unit->trays[slot];
    if (unit->id == report.activeUnit && slot == report.activeSlot)
      gfx->drawRoundRect(x - 3, y - 3, width + 6, height + 6, 6, C_WHITE);
    if (!tray.loaded) {
      // Dashed through, so it does not pass for black filament.
      gfx->drawRoundRect(x, y, width, height, 4, C_DKGRAY);
      gfx->fillRect(x + width / 2 - 5, y + height / 2 - 1, 10, 2, C_GRAY);
      continue;
    }
    const uint16_t color = tray.hasColor ? tray.color : C_GRAY;
    gfx->fillRoundRect(x, y, width, height, 4, color);
    gfx->drawRoundRect(x, y, width, height, 4, swatchEdge(color));
  }
}

void drawFilament(const PrinterReport& report, int y) {
  const PrinterTray* tray = BambuReport_ActiveTray(report);
  char text[48];
  if (!tray) {
    UI_TextCentered("No filament loaded", y, SECONDARY, 2);
    return;
  }
  const char* name = tray->name[0] ? tray->name : tray->type;
  if (tray->remain > 0) snprintf(text, sizeof(text), "%s  %d%%", name, tray->remain);
  else strlcpy(text, name, sizeof(text));
  const int width = Layout_TextW(text, 2);
  const int left = CX - (21 + 7 + width) / 2;
  iconSpool(left + 10, y + 8, *tray);
  UI_TextCenteredIn(text, left + 28, width, y, C_WHITE, 2);
}

void drawFooter(const PrinterReport& report, int y) {
  static constexpr const char* speeds[] = {nullptr, "Silent", "Standard", "Sport", "Ludicrous"};
  char fan[8] = "--";
  if (report.fanPercent >= 0) snprintf(fan, sizeof(fan), "%d%%", report.fanPercent);
  const bool haveSpeed = report.speedLevel >= 1 && report.speedLevel <= 4;
  labelled(iconFan, fan, haveSpeed ? CX - 66 : CX, y, SKY, SECONDARY);
  if (haveSpeed) labelled(iconSpeed, speeds[report.speedLevel], CX + 46, y, SECONDARY, SECONDARY);
}

void drawReport(const PrinterReport& report) {
  const bool active = report.phase == PrinterPhase::Printing || report.phase == PrinterPhase::Preparing ||
                      report.phase == PrinterPhase::Paused;
  const bool finished = report.phase == PrinterPhase::Finished;
  const bool job = active || finished || report.phase == PrinterPhase::Failed;
  const Look look = lookOf(report.phase);
  const int percent = finished ? 100 : report.percent < 0 ? 0 : report.percent;
  drawRing(job ? percent / 100.0f : 0,
           report.phase == PrinterPhase::Printing || finished ? BAMBU_GREEN : look.color);

  const char* stage = report.phase == PrinterPhase::Printing || report.phase == PrinterPhase::Preparing
      ? BambuReport_StageText(report.stage) : nullptr;
  char line[72];
  // Row positions above the fixed footer. Without a tray row there is more
  // room to spread them out.
  const bool trays = BambuReport_ActiveUnit(report) != nullptr;
  const int top = trays ? 96 : 104;
  const int jobY = top + (trays ? 24 : 25);
  const int percentY = top + (trays ? 49 : 52);
  const int timeY = top + (trays ? 101 : 106);
  const int detailsY = top + (trays ? 151 : 158);
  const int rowStep = trays ? 28 : 34;
  if (job) {
    UI_TextCentered(stage ? stage : look.title, top, stage ? SKY : look.color, 2);
    if (report.job[0]) {
      fitText(report.job, 220, 2, line, sizeof(line));
      UI_TextCentered(line, jobY, SECONDARY, 2);
    }
    snprintf(line, sizeof(line), "%d%%", percent);
    UI_TextCentered(line, percentY, C_WHITE, 5);
  } else {
    UI_TextCentered(look.title, percentY + 16, C_WHITE, 5);
  }

  if (active && report.remainingMin >= 0 &&
      (report.remainingMin > 0 || report.phase == PrinterPhase::Printing)) {
    char end[16];
    formatRemaining(report.remainingMin, line, sizeof(line));
    // A paused print has no meaningful end time.
    const bool haveEnd = report.phase != PrinterPhase::Paused && formatEnd(report.remainingMin, end, sizeof(end));
    labelled(iconClock, line, haveEnd ? CX - 78 : CX, timeY, SKY, C_WHITE, 3);
    UI_TextCenteredIn("left", haveEnd ? CX - 158 : CX - 80, 160, timeY + 26, SECONDARY, 1);
    if (haveEnd) {
      labelled(iconFlag, end, CX + 78, timeY, LIGHT_GREEN, C_WHITE, Layout_TextW(end, 3) <= 118 ? 3 : 2);
      UI_TextCenteredIn("ends at", CX - 2, 160, timeY + 26, SECONDARY, 1);
    }
  }

  int y = detailsY;
  if (job && report.layers > 0) {
    snprintf(line, sizeof(line), "Layer %d / %d", report.layer < 0 ? 0 : report.layer, report.layers);
    labelled(iconLayers, line, CX, y, SKY, C_WHITE);
  }
  y += rowStep;
  const bool chamber = report.chamber > 0;
  const int spread = chamber ? 112 : 74;
  formatTemperature(report.nozzle, report.nozzleTarget, line, sizeof(line));
  labelled(iconNozzle, line, CX - spread, y, report.nozzleTarget > 0 ? HEAT : C_GRAY, C_WHITE);
  formatTemperature(report.bed, report.bedTarget, line, sizeof(line));
  labelled(iconBed, line, chamber ? CX + 6 : CX + spread, y, report.bedTarget > 0 ? HEAT : C_GRAY, C_WHITE);
  if (chamber) {
    formatTemperature(report.chamber, 0, line, sizeof(line));
    labelled(iconChamber, line, CX + spread, y, SKY, C_WHITE);
  }
  drawFilament(report, detailsY + 2 * rowStep);
  drawTrays(report, detailsY + 3 * rowStep + 2);
  drawFooter(report, 376);
}

}  // namespace

bool ScreenPrinter_Tick() {
  const unsigned long now = millis();
  const uint32_t version = BambuPrinter_Version();
  // Reports arrive about once a second; the slow redraw keeps the clock right.
  if (version == shownVersion ? now - lastDraw < 5000 : now - lastDraw < 500) return false;
  return true;
}

void ScreenPrinter_Draw() {
  lastDraw = millis();
  shownVersion = BambuPrinter_Version();
  BambuPrinter_Get(shown);
  Layout_Begin();
  gfx->fillScreen(C_BLACK);
  UI_DrawStatusLine(LY_STATUS);

  const char* problem = nullptr;
  if (shown.link == PrinterLink::Rejected) problem = "Access code rejected";
  else if (shown.link != PrinterLink::NotConfigured && WiFi.status() != WL_CONNECTED) problem = "Waiting for WiFi";
  else if (shown.link == PrinterLink::Unreachable) problem = "Printer unreachable";

  if (!shown.haveReport) {
    drawRing(0, TRACK);
    UI_TextCentered("Bambu Lab printer", CY - 40, C_WHITE, 3);
    if (shown.link == PrinterLink::NotConfigured) {
      UI_TextCentered("Set its address and access code", CY + 4, C_YELLOW, 2);
      UI_TextCentered("in the web settings", CY + 26, C_YELLOW, 2);
    } else {
      UI_TextCentered(problem ? problem : "Connecting...", CY + 10, C_YELLOW, 2);
    }
    return;
  }

  drawReport(shown.report);
  char line[40];
  if (problem) {
    UI_TextCentered(problem, 402, C_YELLOW, 2);
  } else if (shown.report.error) {
    snprintf(line, sizeof(line), "Error %04lX-%04lX", static_cast<unsigned long>(shown.report.error >> 16),
             static_cast<unsigned long>(shown.report.error & 0xFFFF));
    UI_TextCentered(line, 402, ALERT, 2);
  }
}
