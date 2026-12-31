#include "BambuReport.h"
#include <cassert>
#include <cstring>
#include <string>

static bool merge(PrinterReport& report, const std::string& json) {
  return BambuReport_Merge(report, json.data(), json.size());
}

static void singleNozzle() {
  PrinterReport r;
  assert(merge(r, R"({"print":{"command":"push_status","msg":0,"gcode_state":"RUNNING","stg_cur":0,
    "mc_percent":42,"mc_remaining_time":83,"layer_num":45,"total_layer_num":210,"nozzle_temper":219.8,
    "nozzle_target_temper":220,"bed_temper":64.9,"bed_target_temper":65,"chamber_temper":5,
    "cooling_fan_speed":"15","spd_lvl":2,"print_error":0,"subtask_name":"Benchy","gcode_file":"/data/x.gcode",
    "ams":{"ams":[{"id":"0","humidity":"4","tray":[
      {"id":"0","tray_type":"PLA","tray_sub_brands":"PLA Basic","tray_color":"FF6A13FF","remain":82},
      {"id":"1","tray_type":"PETG","tray_sub_brands":"","tray_color":"000000FF","remain":-1},
      {"id":"2"},{"id":"3","tray_type":""}]}],"tray_exist_bits":"3","tray_now":"0"},
    "vt_tray":{"id":"254","tray_type":"","tray_color":"00000000"}}})"));
  assert(r.phase == PrinterPhase::Printing && r.percent == 42 && r.remainingMin == 83);
  assert(r.layer == 45 && r.layers == 210 && r.fanPercent == 100 && r.speedLevel == 2);
  assert(r.nozzle > 219 && r.nozzleTarget == 220 && r.bedTarget == 65 && r.chamber < 0);
  assert(!strcmp(r.job, "Benchy"));
  const PrinterTray* tray = BambuReport_ActiveTray(r);
  assert(tray && !strcmp(tray->name, "PLA Basic") && tray->remain == 82 && tray->color == 0xFB42);
  const PrinterUnit* unit = BambuReport_ActiveUnit(r);
  assert(unit && unit->trays[1].hasColor && unit->trays[1].remain == -1);
  assert(!unit->trays[2].loaded && !unit->trays[3].loaded);

  // A partial report leaves everything else alone.
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"mc_percent":43,"nozzle_temper":221}})"));
  assert(r.percent == 43 && r.nozzle == 221 && r.nozzleTarget == 220 && r.layer == 45);
  assert(BambuReport_ActiveTray(r) == tray);
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"ams":{"tray_now":"1"}}})"));
  assert(!strcmp(BambuReport_ActiveTray(r)->type, "PETG"));
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"ams":{"tray_now":"255"}}})"));
  assert(!BambuReport_ActiveTray(r) && BambuReport_ActiveUnit(r) == unit);
  // A spool taken out only shows in the presence bits.
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"ams":{"tray_exist_bits":"1"}}})"));
  assert(unit->trays[0].loaded && !unit->trays[1].loaded);
}

static void externalSpool() {
  PrinterReport r;
  assert(merge(r, R"({"print":{"command":"push_status","msg":0,"gcode_state":"IDLE","subtask_name":"",
    "gcode_file":"","ams":{"ams":[],"tray_now":"255"},
    "vt_tray":{"id":"254","tray_type":"TPU","tray_color":"FFFFFFFF","remain":0}}})"));
  assert(r.phase == PrinterPhase::Idle && !r.job[0] && !BambuReport_ActiveUnit(r));
  assert(!strcmp(BambuReport_ActiveTray(r)->type, "TPU"));
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"gcode_file":"/cache/part.gcode"}})"));
  assert(!strcmp(r.job, "part.gcode"));
}

static void dualNozzle() {
  PrinterReport r;
  // Left nozzle (1) active, AMS 1 slot 3; temperatures packed as target << 16 | current.
  assert(merge(r, R"({"print":{"command":"push_status","msg":0,"gcode_state":"PAUSE","nozzle_temper":30,
    "device":{"bed":{"info":{"temp":6553700}},"ctc":{"info":{"temp":43}},
      "extruder":{"state":18,"info":[{"id":0,"temp":38,"snow":65535},{"id":1,"temp":14418140,"snow":259}]}},
    "ams":{"ams":[{"id":"1","tray":[{"id":"3","tray_type":"ABS","tray_color":"FF0000FF"}]}],"tray_now":"0"}}})"));
  assert(r.phase == PrinterPhase::Paused && r.nozzle == 220 && r.nozzleTarget == 220);
  assert(r.bed == 100 && r.bedTarget == 100 && r.chamber == 43);
  assert(!strcmp(BambuReport_ActiveTray(r)->type, "ABS"));
}

static void activity() {
  PrinterReport r;
  assert(!BambuReport_HasActivity(r));   // Unknown
  assert(merge(r, R"({"print":{"command":"push_status","msg":0,"gcode_state":"PREPARE"}})"));
  assert(BambuReport_HasActivity(r));
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"gcode_state":"RUNNING"}})"));
  assert(BambuReport_HasActivity(r));
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"gcode_state":"PAUSE"}})"));
  assert(BambuReport_HasActivity(r));
  for (const char* state : {"FINISH", "FAILED", "IDLE"}) {
    std::string json = std::string(R"({"print":{"command":"push_status","msg":1,"gcode_state":")") +
                       state + R"("}})";
    assert(merge(r, json));
    assert(!BambuReport_HasActivity(r));
  }
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"gcode_state":"RUNNING"}})"));
  assert(BambuReport_HasActivity(r));
  assert(merge(r, R"({"print":{"command":"push_status","msg":1,"gcode_state":"UNKNOWN"}})"));
  assert(!BambuReport_HasActivity(r));
}

int main() {
  singleNozzle();
  externalSpool();
  dualNozzle();
  activity();
  PrinterReport r;
  assert(!merge(r, "") && !merge(r, "{") && !merge(r, "[]") && !merge(r, R"({"info":{}})"));
  assert(!merge(r, R"({"print":{"command":"project_file","gcode_state":"RUNNING"}})"));
  assert(r.phase == PrinterPhase::Unknown);
  // Wrong types and out-of-range values are ignored, long names cut between characters.
  assert(merge(r, std::string(R"({"print":{"command":"push_status","mc_percent":"x","cooling_fan_speed":99,
    "ams":{"ams":[{"id":-4},{"id":"0","tray":[{"id":9,"tray_type":"PLA"}]}],"tray_now":"zz"},"subtask_name":")") +
    std::string(62, 'a') + "\xC3\xA8\"}}"));
  assert(r.percent == -1 && r.fanPercent == -1 && strlen(r.job) == 62);
}
