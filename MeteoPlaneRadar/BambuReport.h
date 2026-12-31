#pragma once
// Printer state merged from Bambu Lab "push_status" reports. No networking or
// drawing here, so the host tests can feed it recorded messages.
#include <stddef.h>
#include <stdint.h>

enum class PrinterPhase : uint8_t { Unknown, Idle, Preparing, Printing, Paused, Finished, Failed };

struct PrinterTray {
  bool loaded = false;
  bool hasColor = false;
  uint16_t color = 0;      // RGB565
  int8_t remain = -1;      // percent, -1 when the spool does not report it
  char type[16] = "";      // "PLA"
  char name[24] = "";      // "PLA Basic", empty for third-party spools
};

struct PrinterUnit {
  static constexpr int Slots = 4;
  int16_t id = -1;         // 0-3 AMS / AMS lite, 128+ AMS HT, -1 unused
  PrinterTray trays[Slots];
};

struct PrinterReport {
  static constexpr int Units = 8;
  static constexpr int16_t NoUnit = -1;
  static constexpr int16_t ExternalUnit = 255;

  PrinterPhase phase = PrinterPhase::Unknown;
  int stage = -1;
  int percent = -1;
  int remainingMin = -1;
  int layer = -1, layers = -1;
  float nozzle = -1, nozzleTarget = 0;
  float bed = -1, bedTarget = 0;
  float chamber = -1;      // only on printers with a real sensor
  int fanPercent = -1;
  int speedLevel = 0;      // 1 silent, 2 standard, 3 sport, 4 ludicrous
  uint32_t error = 0;
  char job[64] = "";
  PrinterUnit units[Units];
  PrinterTray external;
  int16_t activeUnit = NoUnit;
  uint8_t activeSlot = 0;
  bool dualNozzle = false;
  uint8_t activeNozzle = 0;
};

// Merge one MQTT payload. A1 and P1 printers only send what changed, so
// absent fields keep their value. False if the payload is not a status report.
bool BambuReport_Merge(PrinterReport& report, const char* json, size_t length);

// A job is under way: preparing, printing or paused. Idle, finished, failed
// and unknown states do not count.
inline bool BambuReport_HasActivity(const PrinterReport& report) {
  return report.phase == PrinterPhase::Preparing || report.phase == PrinterPhase::Printing ||
         report.phase == PrinterPhase::Paused;
}

const PrinterUnit* BambuReport_ActiveUnit(const PrinterReport& report);
const PrinterTray* BambuReport_ActiveTray(const PrinterReport& report);

// What a running job is doing besides extruding, or nullptr.
const char* BambuReport_StageText(int stage);
