#include "BambuReport.h"
#include <ArduinoJson.h>
#include <stdlib.h>
#include <string.h>
#ifdef ARDUINO
#include <esp_heap_caps.h>
#endif

namespace {

#ifdef ARDUINO
// Keep reports out of the internal RAM that TLS handshakes need.
struct PsramAllocator : ArduinoJson::Allocator {
  void* allocate(size_t size) override { return heap_caps_malloc(size, MALLOC_CAP_SPIRAM); }
  void deallocate(void* p) override { heap_caps_free(p); }
  void* reallocate(void* p, size_t size) override { return heap_caps_realloc(p, size, MALLOC_CAP_SPIRAM); }
};
ArduinoJson::Allocator* allocator() {
  static PsramAllocator instance;
  return &instance;
}
#else
ArduinoJson::Allocator* allocator() { return ArduinoJson::detail::DefaultAllocator::instance(); }
#endif

const JsonDocument& reportFilter() {
  static const JsonDocument filter = [] {
    JsonDocument doc;
    JsonObject print = doc["print"].to<JsonObject>();
    for (const char* key : {"command", "msg", "gcode_state", "stg_cur", "mc_percent", "mc_remaining_time",
                            "layer_num", "total_layer_num", "nozzle_temper", "nozzle_target_temper",
                            "bed_temper", "bed_target_temper", "chamber_temper", "cooling_fan_speed",
                            "spd_lvl", "print_error", "subtask_name", "gcode_file"}) print[key] = true;
    auto trayFields = [](JsonObject tray) {
      for (const char* key : {"id", "tray_type", "tray_sub_brands", "tray_color", "remain"}) tray[key] = true;
    };
    JsonObject ams = print["ams"].to<JsonObject>();
    ams["tray_now"] = true;
    ams["tray_exist_bits"] = true;
    ams["ams"][0]["id"] = true;
    trayFields(ams["ams"][0]["tray"][0].to<JsonObject>());
    trayFields(print["vt_tray"].to<JsonObject>());
    trayFields(print["vir_slot"][0].to<JsonObject>());
    JsonObject device = print["device"].to<JsonObject>();
    device["bed"]["info"]["temp"] = true;
    device["ctc"]["info"]["temp"] = true;
    device["extruder"]["state"] = true;
    for (const char* key : {"id", "temp", "snow"}) device["extruder"]["info"][0][key] = true;
    return doc;
  }();
  return filter;
}

// Numbers arrive as JSON numbers or as strings depending on field and model.
template <class T>
bool readNumber(JsonVariantConst value, T& out) {
  if (value.is<const char*>()) {
    const char* text = value.as<const char*>();
    if (!(*text >= '0' && *text <= '9') && *text != '-') return false;
  } else if (!value.is<double>()) {
    return false;
  }
  out = value.as<T>();
  return true;
}

void copyText(char* dst, size_t cap, const char* src) {
  size_t n = 0;
  while (src[n] && n + 1 < cap) {
    dst[n] = static_cast<unsigned char>(src[n]) < 32 ? ' ' : src[n];
    ++n;
  }
  // Do not leave half of a UTF-8 character at the cut.
  if (src[n]) {
    while (n && (static_cast<unsigned char>(src[n]) & 0xC0) == 0x80) --n;
  }
  dst[n] = '\0';
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// "RRGGBBAA"; a zero alpha means that no colour is set.
void readColor(const char* text, PrinterTray& tray) {
  uint32_t value = 0;
  int digits = 0;
  for (; text[digits] && digits < 8; ++digits) {
    const int d = hexDigit(text[digits]);
    if (d < 0) return;
    value = value << 4 | d;
  }
  if (digits != 8) return;
  tray.hasColor = (value & 0xFF) != 0;
  const unsigned r = value >> 24, g = value >> 16 & 0xFF, b = value >> 8 & 0xFF;
  tray.color = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
}

void mergeTray(JsonObjectConst in, bool full, PrinterTray& tray) {
  const char* type = in["tray_type"].as<const char*>();
  // An empty slot is reported with nothing but its id, or with an empty type.
  if ((!type && full) || (type && !*type)) {
    tray = {};
    return;
  }
  if (type) {
    tray.loaded = true;
    copyText(tray.type, sizeof(tray.type), type);
  }
  if (const char* name = in["tray_sub_brands"].as<const char*>()) copyText(tray.name, sizeof(tray.name), name);
  if (const char* color = in["tray_color"].as<const char*>()) readColor(color, tray);
  int remain;
  if (readNumber(in["remain"], remain)) tray.remain = remain >= 0 && remain <= 100 ? remain : -1;
}

PrinterUnit* findUnit(PrinterReport& report, int id, bool create) {
  PrinterUnit* unused = nullptr;
  for (auto& unit : report.units) {
    if (unit.id == id) return &unit;
    if (unit.id < 0 && !unused) unused = &unit;
  }
  if (!create || !unused) return nullptr;
  *unused = {};
  unused->id = id;
  return unused;
}

void setActive(PrinterReport& report, int unit, int slot) {
  report.activeUnit = unit;
  report.activeSlot = slot >= 0 && slot < PrinterUnit::Slots ? slot : 0;
}

void mergeAms(JsonObjectConst ams, bool full, PrinterReport& report) {
  if (ams.isNull()) return;
  const JsonArrayConst units = ams["ams"].as<JsonArrayConst>();
  if (full && !units.isNull()) for (auto& unit : report.units) unit = {};
  for (JsonObjectConst in : units) {
    int id;
    if (!readNumber(in["id"], id) || id < 0 || id >= 254) continue;
    PrinterUnit* unit = findUnit(report, id, true);
    if (!unit) continue;
    for (JsonObjectConst tray : in["tray"].as<JsonArrayConst>()) {
      int slot;
      if (readNumber(tray["id"], slot) && slot >= 0 && slot < PrinterUnit::Slots)
        mergeTray(tray, full, unit->trays[slot]);
    }
  }
  if (const char* bits = ams["tray_exist_bits"].as<const char*>()) {
    const uint32_t present = strtoul(bits, nullptr, 16);
    for (auto& unit : report.units) {
      if (unit.id < 0 || unit.id > 3) continue;
      for (int slot = 0; slot < PrinterUnit::Slots; ++slot)
        if (!(present >> (unit.id * 4 + slot) & 1)) unit.trays[slot] = {};
    }
  }
  int now;
  if (!report.dualNozzle && readNumber(ams["tray_now"], now)) {
    if (now == 255) setActive(report, PrinterReport::NoUnit, 0);
    else if (now == 254) setActive(report, PrinterReport::ExternalUnit, 0);
    else if (now >= 128) setActive(report, now, 0);
    else if (now >= 0) setActive(report, now >> 2, now & 3);
  }
}

// Newer firmware packs target and current temperature into one integer.
bool readPacked(JsonVariantConst value, float& current, float& target) {
  uint32_t packed;
  if (!readNumber(value, packed)) return false;
  current = packed & 0xFFFF;
  target = packed >> 16;
  return true;
}

void mergeExtruders(JsonObjectConst extruder, PrinterReport& report) {
  const JsonArrayConst info = extruder["info"].as<JsonArrayConst>();
  if (info.size() > 1) report.dualNozzle = true;
  if (!report.dualNozzle) return;
  uint32_t state;
  if (readNumber(extruder["state"], state)) report.activeNozzle = state >> 4 & 0xF;
  for (JsonObjectConst nozzle : info) {
    int id;
    if (!readNumber(nozzle["id"], id) || id != report.activeNozzle) continue;
    readPacked(nozzle["temp"], report.nozzle, report.nozzleTarget);
    uint32_t slot;
    if (!readNumber(nozzle["snow"], slot)) continue;
    if (slot == 0xFF || slot == 0xFFFF) setActive(report, PrinterReport::NoUnit, 0);
    else if (slot >> 8 >= 254) setActive(report, PrinterReport::ExternalUnit, 0);
    else setActive(report, slot >> 8, slot & 0xFF);
  }
}

PrinterPhase parsePhase(const char* state) {
  static constexpr struct { const char* name; PrinterPhase phase; } names[] = {
    {"IDLE", PrinterPhase::Idle}, {"PREPARE", PrinterPhase::Preparing}, {"SLICING", PrinterPhase::Preparing},
    {"INIT", PrinterPhase::Preparing}, {"RUNNING", PrinterPhase::Printing}, {"PAUSE", PrinterPhase::Paused},
    {"FINISH", PrinterPhase::Finished}, {"FAILED", PrinterPhase::Failed},
  };
  for (const auto& entry : names) if (!strcmp(state, entry.name)) return entry.phase;
  return PrinterPhase::Unknown;
}

}  // namespace

bool BambuReport_Merge(PrinterReport& report, const char* json, size_t length) {
  JsonDocument doc(allocator());
  if (deserializeJson(doc, json, length, DeserializationOption::Filter(reportFilter()))) return false;
  const JsonObjectConst print = doc["print"].as<JsonObjectConst>();
  const char* command = print["command"].as<const char*>();
  if (!command || strcmp(command, "push_status") != 0) return false;
  // msg 0 is a complete report, 1 a partial one.
  const bool full = print["msg"].is<int>() && print["msg"].as<int>() == 0;

  if (const char* state = print["gcode_state"].as<const char*>()) report.phase = parsePhase(state);
  readNumber(print["stg_cur"], report.stage);
  int value;
  if (readNumber(print["mc_percent"], value)) report.percent = value < 0 ? 0 : value > 100 ? 100 : value;
  if (readNumber(print["mc_remaining_time"], value)) report.remainingMin = value < 0 ? -1 : value;
  readNumber(print["layer_num"], report.layer);
  readNumber(print["total_layer_num"], report.layers);
  readNumber(print["spd_lvl"], report.speedLevel);
  readNumber(print["print_error"], report.error);
  // Fan speed is a gear from 0 to 15.
  if (readNumber(print["cooling_fan_speed"], value) && value >= 0 && value <= 15)
    report.fanPercent = (value * 100 / 15 + 5) / 10 * 10;

  const char* job = print["subtask_name"].as<const char*>();
  if (job && *job) copyText(report.job, sizeof(report.job), job);
  else if (const char* file = print["gcode_file"].as<const char*>()) {
    if (*file && (!report.job[0] || (job && full))) {
      const char* base = strrchr(file, '/');
      copyText(report.job, sizeof(report.job), base ? base + 1 : file);
    }
  }

  const JsonObjectConst device = print["device"].as<JsonObjectConst>();
  mergeExtruders(device["extruder"].as<JsonObjectConst>(), report);
  if (!report.dualNozzle) {
    readNumber(print["nozzle_temper"], report.nozzle);
    readNumber(print["nozzle_target_temper"], report.nozzleTarget);
  }
  if (!readPacked(device["bed"]["info"]["temp"], report.bed, report.bedTarget)) {
    readNumber(print["bed_temper"], report.bed);
    readNumber(print["bed_target_temper"], report.bedTarget);
  }
  float ignored, chamber;
  if (readPacked(device["ctc"]["info"]["temp"], chamber, ignored)) report.chamber = chamber;
  // Printers without a chamber sensor report a constant 5 degrees or less.
  else if (readNumber(print["chamber_temper"], chamber)) report.chamber = chamber > 5 ? chamber : -1;

  mergeAms(print["ams"].as<JsonObjectConst>(), full, report);
  const JsonObjectConst spool = print["vt_tray"].as<JsonObjectConst>();
  const JsonObjectConst slot = print["vir_slot"][0].as<JsonObjectConst>();
  if (!spool.isNull()) mergeTray(spool, full, report.external);
  else if (!slot.isNull()) mergeTray(slot, full, report.external);
  return true;
}

const PrinterUnit* BambuReport_ActiveUnit(const PrinterReport& report) {
  if (report.activeUnit == PrinterReport::ExternalUnit) return nullptr;
  const PrinterUnit* first = nullptr;
  for (const auto& unit : report.units) {
    if (unit.id < 0) continue;
    if (unit.id == report.activeUnit) return &unit;
    if (!first) first = &unit;
  }
  return first;      // nothing loaded: still show what the first unit holds
}

const PrinterTray* BambuReport_ActiveTray(const PrinterReport& report) {
  if (report.activeUnit == PrinterReport::ExternalUnit) return report.external.loaded ? &report.external : nullptr;
  for (const auto& unit : report.units) {
    if (unit.id >= 0 && unit.id == report.activeUnit) {
      const PrinterTray& tray = unit.trays[report.activeSlot];
      return tray.loaded ? &tray : nullptr;
    }
  }
  // Without an AMS the external spool is the only possible source.
  if (report.units[0].id < 0 && report.external.loaded) return &report.external;
  return nullptr;
}

const char* BambuReport_StageText(int stage) {
  switch (stage) {
    case 1: case 40: case 47: case 48: return "Bed leveling";
    case 2: case 54: return "Heating bed";
    case 3: return "Vibration test";
    case 4: return "Filament change";
    case 7: case 64: return "Heating nozzle";
    case 8: case 19: case 51: return "Calibrating flow";
    case 9: case 57: return "Scanning bed";
    case 10: return "Checking layer";
    case 11: case 44: return "Checking plate";
    case 13: return "Homing";
    case 14: return "Cleaning nozzle";
    case 15: return "Checking nozzle";
    case 22: return "Unloading";
    case 24: return "Loading";
    case 25: return "Motor noise cal.";
    case 29: case 50: return "Cooling down";
    case 49: case 63: return "Heating chamber";
    case 12: case 18: case 37: case 39: return "Calibrating";
    default: return nullptr;
  }
}
