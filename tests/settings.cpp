#include "Settings.h"
#include "SettingsSchema.h"
#include "ScreenRegistry.h"
#include "ScreenSchedule.h"
#include "TimeUtil.h"
#include "WorldClock.h"
#include <Preferences.h>
#include <cassert>
#include <fstream>
#include <iostream>

// Host tests use the firmware's IDs, including the non-numeric display order.
const ScreenDescriptor& ScreenDefaultAt(uint8_t order) {
  static const auto screens = [] {
    std::array<ScreenDescriptor, SCREEN_N> result{};
    const uint8_t ids[] = {SCREEN_CLOCK_I, SCREEN_PLANES_I, SCREEN_ISS_I, SCREEN_STARSHIP_I,
      SCREEN_METEO_I, SCREEN_FORECAST_I, SCREEN_CHATGPT_I, SCREEN_PRINTER_I, SCREEN_SETTINGS_I};
    const char* keys[] = {"clock", "planes", "iss", "starship", "meteo", "forecast", "chatgpt", "printer", "settings"};
    for (size_t i = 0; i < result.size(); ++i) {
      result[i].id = ids[i];
      result[i].key = keys[i];
      result[i].name = keys[i];
    }
    return result;
  }();
  return screens.at(order);
}
const ScreenDescriptor& ScreenAt(uint8_t order) {
  return ScreenDefaultAt(ScreenSchedule_Index(order));
}

static void check(const char* body, bool valid, bool apply = false) {
  JsonDocument doc;
  assert(!deserializeJson(doc, body));
  String error;
  auto cfg = doc.as<JsonObjectConst>();
  const bool accepted = Settings_Validate(cfg, error);
  if (accepted != valid) std::cerr << body << ": " << error << '\n';
  assert(accepted == valid);
  if (!accepted) assert(error.length());
  if (apply && accepted) Settings_FromJson(cfg);
}

static void checkWorldClocks() {
  const auto* london = WorldClock_Find("Europe/London");
  const auto* newYork = WorldClock_Find("America/New_York");
  const auto* adelaide = WorldClock_Find("Australia/Adelaide");
  const auto* kathmandu = WorldClock_Find("Asia/Kathmandu");
  assert(london && newYork && adelaide && kathmandu);
  const time_t ukStart = TimeUtil_UtcToEpoch(2027, 3, 28, 1, 0, 0);
  assert(WorldClock_OffsetMinutes(*london, ukStart - 1) == 0);
  assert(WorldClock_OffsetMinutes(*london, ukStart) == 60);
  const time_t usEnd = TimeUtil_UtcToEpoch(2027, 11, 7, 6, 0, 0);
  assert(WorldClock_OffsetMinutes(*newYork, usEnd - 1) == -240);
  assert(WorldClock_OffsetMinutes(*newYork, usEnd) == -300);
  const time_t newYear = TimeUtil_UtcToEpoch(2027, 1, 1, 0, 0, 0);
  assert(WorldClock_OffsetMinutes(*adelaide, newYear) == 630);
  assert(WorldClock_OffsetMinutes(*kathmandu, newYear) == 345);
  const time_t auEnd = TimeUtil_UtcToEpoch(2027, 4, 3, 16, 30, 0);
  assert(WorldClock_OffsetMinutes(*adelaide, auEnd - 1) == 630);
  assert(WorldClock_OffsetMinutes(*adelaide, auEnd) == 570);

  assert(!Settings_ClockZone(0) && !Settings_ClockZone(1) && !Settings_ClockZone(2));
  check(R"({"clockZone1":"London"})", false);
  check(R"({"clockZone1":null})", false);
  check(R"({"clockZone1":"Europe/London\u0000extra"})", false);
  check(R"({"clockZone1":"Europe/London","clockZone3":"Asia/Kathmandu"})", true, true);
  Settings_Begin();
  assert(Settings_ClockZone(0) == london && !Settings_ClockZone(1));
  assert(Settings_ClockZone(2) == kathmandu);
  JsonDocument backup;
  Settings_Export(backup.to<JsonObject>());
  assert(backup["clockZone1"] == london->id && backup["clockZone2"] == "");
  assert(backup["clockZone3"] == kathmandu->id);
  check(R"({"clockZone1":"","clockZone3":""})", true, true);
  Settings_Begin();
  assert(!Settings_ClockZone(0) && !Settings_ClockZone(2));
  String error;
  assert(Settings_Validate(backup.as<JsonObjectConst>(), error));
  assert(Settings_FromJson(backup.as<JsonObjectConst>()));
  assert(Settings_ClockZone(0) == london && Settings_ClockZone(2) == kathmandu);
}

static void checkCartoKey() {
  const char* replacement = "carto_Test-9.a~z";
  assert(!Settings_HasCartoApiKey() && !*Settings_CartoApiKey());
  assert(Settings_ClearCartoApiKey());
  assert(!Settings_SetCartoApiKey(nullptr));
  assert(!Settings_SetCartoApiKey(""));
  const String longest(CARTO_API_KEY_MAX, 'x');
  assert(Settings_SetCartoApiKey(longest.c_str()));
  Settings_Begin();
  assert(strcmp(Settings_CartoApiKey(), longest.c_str()) == 0);
  assert(!Settings_SetCartoApiKey((longest + "x").c_str()));
  for (const char* invalid : {"two words", "line\nbreak", "key&other=1", "key%20", "caf\xc3\xa9"})
    assert(!Settings_SetCartoApiKey(invalid));
  assert(strcmp(Settings_CartoApiKey(), longest.c_str()) == 0);
  assert(Settings_SetCartoApiKey(replacement));
  Settings_Begin();
  assert(Settings_HasCartoApiKey());
  assert(strcmp(Settings_CartoApiKey(), replacement) == 0);

  JsonDocument config, backup;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Export(backup.to<JsonObject>());
  assert(config["hasCartoApiKey"] == true);
  assert(!config.containsKey("cartoApiKey"));
  assert(!backup.containsKey("cartoApiKey") && !backup.containsKey("hasCartoApiKey"));
  String configJson, backupJson;
  serializeJson(config, configJson);
  serializeJson(backup, backupJson);
  assert(configJson.find(replacement) == String::npos);
  assert(backupJson.find(replacement) == String::npos);
  check(R"({"cartoApiKey":"cannot_set_with_config"})", false);
  check(R"({"hasCartoApiKey":false})", true, true);
  check(backupJson.c_str(), true, true);
  assert(strcmp(Settings_CartoApiKey(), replacement) == 0);

  assert(Settings_ClearCartoApiKey());
  Settings_Begin();
  assert(!Settings_HasCartoApiKey() && !*Settings_CartoApiKey());
}

static void checkMapStyle() {
  assert(Settings_MapStyle() == MAP_STYLE_DARK_MATTER);  // Existing NVS without the setting.
  check(R"({"mapStyle":-1})", false);
  check(R"({"mapStyle":4})", false);
  check(R"({"mapStyle":"1"})", false);
  check(R"({"mapStyle":1.5})", false);
  check(R"({"mapStyle":true})", false);
  check(R"({"mapStyle":null})", false);

  check(R"({"onlineMap":false,"mapStyle":1})", true, true);
  Settings_Begin();
  assert(Settings_MapStyle() == MAP_STYLE_POSITRON && !Settings_OnlineMap());
  check(R"({"mapStyle":2})", true, true);
  Settings_Begin();
  assert(Settings_MapStyle() == MAP_STYLE_VOYAGER);
  check(R"({"mapStyle":3})", true, true);
  Settings_Begin();
  assert(Settings_MapStyle() == MAP_STYLE_AUTOMATIC);

  JsonDocument config, backup;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Export(backup.to<JsonObject>());
  assert(config["mapStyle"] == 3 && backup["mapStyle"] == 3);
  check(R"({"mapStyle":0})", true, true);
  assert(Settings_MapStyle() == MAP_STYLE_DARK_MATTER);
  String error;
  assert(Settings_Validate(backup.as<JsonObjectConst>(), error));
  assert(Settings_FromJson(backup.as<JsonObjectConst>()));
  Settings_Begin();
  assert(Settings_MapStyle() == MAP_STYLE_AUTOMATIC);

  backup.remove("mapStyle");
  assert(Settings_Validate(backup.as<JsonObjectConst>(), error));
  Settings_FromJson(backup.as<JsonObjectConst>());
  assert(Settings_MapStyle() == MAP_STYLE_AUTOMATIC);

  Preferences db;
  db.begin("planeradar");
  db.putUChar("mapStyle", 255);
  db.end();
  Settings_Begin();
  assert(Settings_MapStyle() == MAP_STYLE_DARK_MATTER);
}

static void checkRangeOutline() {
  assert(!Settings_PlaneRangeOutline());
  JsonDocument config, schema;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Describe(schema.to<JsonObject>());
  assert(config["planeRangeOutline"] == false);
  assert(schema["planeRangeOutline"]["default"] == false);
  assert(schema["planeRangeOutline"]["restart"] == false);
  check(R"({"planeRangeOutline":1})", false);
  check(R"({"planeRangeOutline":true})", true, true);
  Settings_Begin();
  assert(Settings_PlaneRangeOutline());
  JsonDocument backup;
  Settings_Export(backup.to<JsonObject>());
  assert(backup["planeRangeOutline"] == true);
  check(R"({"planeRangeOutline":false})", true, true);
  Settings_Begin();
  assert(!Settings_PlaneRangeOutline());
}

static void checkIss3D() {
  assert(Settings_Iss3D());
  JsonDocument config, schema;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Describe(schema.to<JsonObject>());
  assert(config["iss3d"] == true);
  assert(schema["iss3d"]["default"] == true);
  assert(schema["iss3d"]["restart"] == false);
  check(R"({"iss3d":1})", false);
  check(R"({"iss3d":"true"})", false);
  check(R"({"iss3d":false})", true, true);
  Settings_Begin();
  assert(!Settings_Iss3D());
  JsonDocument backup;
  Settings_Export(backup.to<JsonObject>());
  assert(backup["iss3d"] == false);
  check(R"({"iss3d":true})", true, true);
  Settings_Begin();
  assert(Settings_Iss3D());
  String error;
  assert(Settings_Validate(backup.as<JsonObjectConst>(), error));
  assert(Settings_FromJson(backup.as<JsonObjectConst>()));
  Settings_Begin();
  assert(!Settings_Iss3D());
  check(R"({"iss3d":true})", true, true);
}

static void checkStarshipShow() {
  assert(Settings_StarshipShow() == STARSHIP_SHOW_ALWAYS);
  JsonDocument config, schema;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Describe(schema.to<JsonObject>());
  assert(config["starshipShow"] == STARSHIP_SHOW_ALWAYS);
  assert(schema["starshipShow"]["default"] == STARSHIP_SHOW_ALWAYS);
  assert(schema["starshipShow"]["min"] == STARSHIP_SHOW_ALWAYS);
  assert(schema["starshipShow"]["max"] == STARSHIP_SHOW_LIVE);
  assert(schema["starshipShow"]["restart"] == false);
  check(R"({"starshipShow":-1})", false);
  check(R"({"starshipShow":3})", false);
  check(R"({"starshipShow":true})", false);
  check(R"({"starshipShow":"1"})", false);
  check(R"({"starshipShow":1})", true, true);
  Settings_Begin();
  assert(Settings_StarshipShow() == STARSHIP_SHOW_DATE);
  JsonDocument backup;
  Settings_Export(backup.to<JsonObject>());
  assert(backup["starshipShow"] == STARSHIP_SHOW_DATE);
  check(R"({"starshipShow":2})", true, true);
  Settings_Begin();
  assert(Settings_StarshipShow() == STARSHIP_SHOW_LIVE);
  String error;
  assert(Settings_Validate(backup.as<JsonObjectConst>(), error));
  assert(Settings_FromJson(backup.as<JsonObjectConst>()));
  Settings_Begin();
  assert(Settings_StarshipShow() == STARSHIP_SHOW_DATE);
  Settings_SetStarshipShow(STARSHIP_SHOW_ALWAYS);
}

static void checkPrinterActiveOnly() {
  assert(!Settings_PrinterActiveOnly());
  JsonDocument config, schema;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Describe(schema.to<JsonObject>());
  assert(config["printerActiveOnly"] == false);
  assert(schema["printerActiveOnly"]["default"] == false);
  assert(schema["printerActiveOnly"]["restart"] == false);
  check(R"({"printerActiveOnly":1})", false);
  check(R"({"printerActiveOnly":"true"})", false);
  check(R"({"printerActiveOnly":true})", true, true);
  Settings_Begin();
  assert(Settings_PrinterActiveOnly());
  JsonDocument backup;
  Settings_Export(backup.to<JsonObject>());
  assert(backup["printerActiveOnly"] == true);
  check(R"({"printerActiveOnly":false})", true, true);
  Settings_Begin();
  assert(!Settings_PrinterActiveOnly());
  String error;
  assert(Settings_Validate(backup.as<JsonObjectConst>(), error));
  assert(Settings_FromJson(backup.as<JsonObjectConst>()));
  Settings_Begin();
  assert(Settings_PrinterActiveOnly());
  Settings_SetPrinterActiveOnly(false);
}

static void checkPlaneLabels() {
  const struct {
    const char* key;
    PlaneLabelFlag flag;
  } labels[] = {
    {"planeLabelCallsign", PLANE_LABEL_CALLSIGN},
    {"planeLabelFlight", PLANE_LABEL_FLIGHT},
    {"planeLabelRoute", PLANE_LABEL_ROUTE},
    {"planeLabelRegistration", PLANE_LABEL_REGISTRATION},
    {"planeLabelType", PLANE_LABEL_TYPE},
    {"planeLabelAltitude", PLANE_LABEL_ALTITUDE},
    {"planeLabelSpeed", PLANE_LABEL_SPEED},
  };
  JsonDocument config, schema;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Describe(schema.to<JsonObject>());
  uint8_t expected = PLANE_LABEL_CALLSIGN;
  assert(Settings_GetPlaneLabels() == expected);
  assert(config["planeAirlineLogos"] == true);

  String error;
  for (const auto& label : labels) {
    const bool enabledByDefault = label.flag == PLANE_LABEL_CALLSIGN;
    assert(config[label.key].is<bool>() && config[label.key] == enabledByDefault);
    assert(schema[label.key]["default"].is<bool>() && schema[label.key]["default"] == enabledByDefault);
    assert(schema[label.key]["restart"] == false && !Settings_RequiresRestart(label.key));

    JsonDocument patch;
    patch[label.key] = 1;
    assert(!Settings_Validate(patch.as<JsonObjectConst>(), error));
    patch[label.key] = !enabledByDefault;
    assert(Settings_Validate(patch.as<JsonObjectConst>(), error));
    assert(Settings_FromJson(patch.as<JsonObjectConst>()));
    assert(!Settings_FromJson(patch.as<JsonObjectConst>()));
    expected ^= label.flag;
    Settings_Begin();
    assert(Settings_GetPlaneLabels() == expected);
    assert(Settings_PlaneMapFlags() & PLANE_MAP_AIRLINE_LOGOS);
  }
  check(R"({"planeAirlineLogos":false})", true, true);
  Settings_Begin();
  assert(Settings_GetPlaneLabels() == expected);
  assert(!(Settings_PlaneMapFlags() & PLANE_MAP_AIRLINE_LOGOS));

  JsonDocument backup, clear;
  Settings_Export(backup.to<JsonObject>());
  for (const auto& label : labels) {
    assert(backup[label.key].is<bool>() && backup[label.key] == ((expected & label.flag) != 0));
    clear[label.key] = false;
  }
  assert(Settings_Validate(clear.as<JsonObjectConst>(), error));
  assert(Settings_FromJson(clear.as<JsonObjectConst>()));
  Settings_Begin();
  assert(Settings_GetPlaneLabels() == 0);
  assert(Settings_Validate(backup.as<JsonObjectConst>(), error));
  assert(Settings_FromJson(backup.as<JsonObjectConst>()));
  Settings_Begin();
  assert(Settings_GetPlaneLabels() == expected);
}

int main(int argc, char** argv) {
  Settings_Begin();
  JsonDocument config, schema;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Describe(schema.to<JsonObject>());
  assert(Settings_RadarDensity() == 0);
  assert(schema["radarDensity"]["min"].as<int>() == 0);
  assert(schema["radarDensity"]["max"].as<int>() == 4);
  assert(schema["clockZone1"]["cities"]["Asia/Singapore"] == "Singapore");
  assert(!Settings_OnlineMap());
  assert(config["onlineMap"] == false);
  assert(config["hasCartoApiKey"] == false);
  assert(!schema.containsKey("cartoApiKey"));
  assert(schema["onlineMap"]["default"] == false);
  assert(schema["onlineMap"]["restart"] == false);
  assert(config["mapStyle"] == 0);
  assert(schema["mapStyle"]["default"] == 0);
  assert(schema["mapStyle"]["min"] == 0 && schema["mapStyle"]["max"] == 3);
  assert(schema["mapStyle"]["restart"] == false);
  String snapshot;
  serializeJson(config, snapshot);
  check(snapshot.c_str(), true);
  JsonDocument backup;
  Settings_Export(backup.to<JsonObject>());
  assert(backup["schemaVersion"] == SETTINGS_SCHEMA_VERSION);
  assert(!backup.containsKey("password") && !backup.containsKey("wifi"));
  String exported;
  serializeJson(backup, exported);
  check(exported.c_str(), true);
  check(R"({"schemaVersion":999})", false);
  assert(Settings_RequiresRestart("screens") && Settings_RequiresRestart("lat"));
  assert(!Settings_RequiresRestart("radarDensity"));
  assert(!Settings_RequiresRestart("clockZone1"));
  assert(!Settings_RequiresRestart("onlineMap"));
  assert(!Settings_RequiresRestart("mapStyle"));
  JsonDocument pending;
  {
    JsonDocument patch;
    assert(!deserializeJson(patch, R"({"lat":41,"lon":12,"metric":true,"screens":{"clock":false}})"));
    assert(Settings_StageRestart(patch.as<JsonObject>(), pending));
    assert(patch.size() == 1 && patch["metric"] == true);
  }
  assert(pending.size() == 3 && pending["lat"] == 41 && pending["lon"] == 12);
  assert(pending["screens"]["clock"] == false);
  if (argc == 2) {
    std::ofstream cfg(String(argv[1]) + "/config.json"), meta(String(argv[1]) + "/schema.json");
    cfg << snapshot;
    serializeJson(schema, meta);
    assert(cfg && meta);
  }
  Preferences db;
  db.begin("test");
  db.clear();
  db.putUChar("scrM2", (1u << SCREEN_ISS_I) | (1u << SCREEN_CHATGPT_I));
  db.putUChar("scr", 7);
  db.end();
  Settings_Begin();
  assert(Settings_Screen() == SCREEN_ISS_I);
  assert(Settings_ScreenEnabled(SCREEN_ISS_I));
  assert(Settings_ScreenEnabled(SCREEN_CHATGPT_I));
  assert(Settings_ScreenEnabled(SCREEN_SETTINGS_I));
  assert(!Settings_ScreenEnabled(SCREEN_PLANES_I));
  check(R"({"screens":{"iss":false,"chatgpt":false,"planes":true},"radarDensity":4})", true, true);
  Settings_Begin();
  assert(Settings_RadarDensity() == 4);
  assert(Settings_ScreenEnabled(SCREEN_PLANES_I));
  assert(!Settings_ScreenEnabled(SCREEN_ISS_I));
  assert(!Settings_ScreenEnabled(SCREEN_CHATGPT_I));
  assert(!Settings_OnlineMap());  // Existing NVS without the setting.
  check(R"({"onlineMap":1})", false);
  check(R"({"onlineMap":"true"})", false);
  check(R"({"onlineMap":true})", true, true);
  Settings_Begin();
  assert(Settings_OnlineMap());
  {
    JsonDocument onlineBackup;
    Settings_Export(onlineBackup.to<JsonObject>());
    assert(onlineBackup["onlineMap"] == true);
    check(R"({"onlineMap":false})", true, true);
    Settings_Begin();
    assert(!Settings_OnlineMap());
    String error;
    assert(Settings_Validate(onlineBackup.as<JsonObjectConst>(), error));
    assert(Settings_FromJson(onlineBackup.as<JsonObjectConst>()));
    assert(Settings_OnlineMap());
  }
  checkMapStyle();
  checkRangeOutline();
  checkIss3D();
  checkStarshipShow();
  checkPrinterActiveOnly();
  checkPlaneLabels();
  check(R"({"radarDensity":5})", false);
  check(R"({"radarDensity":"3"})", false);
  check(R"({"notASetting":1})", false);
  check(R"({"planePollSec":31})", false);
  check(R"({"lat":91,"lon":12})", false);
  check(R"({"tar1090Url":"invalid"})", false);
  check(R"({"altBands":[2000,1000,3000]})", false);
  check(R"({"screens":{"unknown":true}})", false);
  check(R"({"screens":{"clock":false,"planes":false,"iss":false,"forecast":false,"meteo":false,"chatgpt":false,"printer":false,"starship":false}})", false);
  Settings_SetScreenEnabled(SCREEN_PLANES_I, false);
  assert(Settings_ScreenEnabled(SCREEN_PLANES_I));
  check(R"({"screenOrder":["iss","planes","clock","meteo","forecast","chatgpt"],"screenSeconds":{"iss":45}})", true, true);
  Settings_Begin();
  assert(ScreenAt(0).id == SCREEN_ISS_I && ScreenAt(SCREEN_N - 1).id == SCREEN_SETTINGS_I);
  assert(ScreenSchedule_Seconds(SCREEN_ISS_I, 10) == 45);
  assert(ScreenSchedule_Seconds(SCREEN_ISS_I, 0) == 0);
  assert(ScreenSchedule_Seconds(SCREEN_PLANES_I, 10) == 10);
  // An order from older firmware keeps its places; newer screens follow it.
  assert(ScreenAt(SCREEN_N - 3).id == SCREEN_STARSHIP_I);
  assert(ScreenAt(SCREEN_N - 2).id == SCREEN_PRINTER_I);
  check(R"({"screenOrder":[]})", false);
  check(R"({"screenOrder":["iss","planes","iss","meteo","forecast","chatgpt"]})", false);
  check(R"({"screenSeconds":{"iss":3601}})", false);
  check(R"({"screenSeconds":{"settings":10}})", false);

  checkWorldClocks();
  checkCartoKey();

  // AI Usage providers and write-only OpenCode Go key.
  assert(Settings_UsageChatGPT());
  assert(!Settings_UsageOpenCode());
  assert(!Settings_HasOpenCodeUsageKey());
  assert(!Settings_ValidOpenCodeUsageKey(""));
  assert(!Settings_ValidOpenCodeUsageKey("has space"));
  assert(!Settings_ValidOpenCodeUsageKey("line\nbreak"));
  assert(!Settings_SetOpenCodeUsageKey("has space"));
  assert(Settings_ValidOpenCodeUsageKey("oc_sk_test-123"));
  assert(Settings_SetOpenCodeUsageKey("oc_sk_test-123"));
  assert(Settings_HasOpenCodeUsageKey());
  {
    JsonDocument exposed, backupDoc;
    Settings_ToJson(exposed.to<JsonObject>());
    Settings_Export(backupDoc.to<JsonObject>());
    assert(exposed["hasOpenCodeUsageKey"] == true);
    String exposedJson, backupJson;
    serializeJson(exposed, exposedJson);
    serializeJson(backupDoc, backupJson);
    assert(exposedJson.find("oc_sk_test-123") == String::npos);
    assert(backupJson.find("oc_sk_test-123") == String::npos);
    assert(!exposed.containsKey("openCodeUsageKey"));
  }
  check(R"({"openCodeUsageKey":"oc_sk_test-123"})", false);
  check(R"({"hasOpenCodeUsageKey":true})", true);
  check(R"({"usageOpenCode":true})", true, true);
  assert(Settings_UsageChatGPT() && Settings_UsageOpenCode());
  check(R"({"usageChatGPT":false})", true, true);
  assert(!Settings_UsageChatGPT() && Settings_UsageOpenCode());
  check(R"({"usageOpenCode":false})", false);
  assert(!Settings_UsageClaude());
  check(R"({"usageClaude":true,"usageOpenCode":false})", true, true);
  assert(Settings_UsageClaude() && !Settings_UsageOpenCode());
  check(R"({"usageClaude":false})", false);
  check(R"({"usageClaude":false,"usageOpenCode":true})", true, true);
  check(R"({"claudeQuotaUrl":"not a url"})", false);
  check(R"({"claudeQuotaUrl":"http://192.168.1.20:8765/claude"})", true, true);
  assert(strcmp(Settings_ClaudeQuotaUrl(), "http://192.168.1.20:8765/claude") == 0);
  assert(!*Settings_ChatGPTQuotaUrl());
  check(R"({"usageChatGPT":false,"usageOpenCode":false})", false);
  check(R"({"usageChatGPT":true})", true, true);
  assert(Settings_UsageChatGPT() && Settings_UsageOpenCode());
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_CHATGPT);
  assert(Settings_UsageOrder(1) == USAGE_PROVIDER_OPENCODE_GO);
  assert(Settings_UsageOrder(2) == USAGE_PROVIDER_CLAUDE);
  check(R"({"usageOrder":["claude","opencode","chatgpt"]})", true, true);
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_CLAUDE);
  check(R"({"usageOrder":["claude","chatgpt"]})", false);
  check(R"({"usageOrder":["claude","opencode","chatgpt","claude"]})", false);
  // Backups from before Claude list two providers.
  check(R"({"usageOrder":["opencode","chatgpt"]})", true, true);
  assert(Settings_UsageOrder(2) == USAGE_PROVIDER_CLAUDE);
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_OPENCODE_GO);
  assert(Settings_UsageOrder(1) == USAGE_PROVIDER_CHATGPT);
  check(R"({"usageOrder":["chatgpt"]})", false);
  check(R"({"usageOrder":["chatgpt","chatgpt"]})", false);
  check(R"({"usageOrder":["chatgpt","unknown"]})", false);
  Settings_Begin();
  assert(Settings_UsageChatGPT());
  assert(Settings_UsageOpenCode());
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_OPENCODE_GO);
  assert(Settings_UsageOrder(1) == USAGE_PROVIDER_CHATGPT);
  assert(Settings_HasOpenCodeUsageKey());
  assert(strcmp(Settings_OpenCodeUsageKey(), "oc_sk_test-123") == 0);
  Settings_ClearOpenCodeUsageKey();
  Settings_Begin();
  assert(!Settings_HasOpenCodeUsageKey());
  assert(Settings_SetCartoApiKey("carto_ResetTest"));
  check(R"({"mapStyle":2})", true, true);
  Settings_ClearAll();
  assert(!Settings_ClockZone(0) && !Settings_ClockZone(2));
  assert(!Settings_OnlineMap());
  assert(Settings_MapStyle() == MAP_STYLE_DARK_MATTER);
  assert(Settings_GetPlaneLabels() == PLANE_LABEL_CALLSIGN);
  assert(Settings_UsageChatGPT());
  assert(!Settings_UsageOpenCode());
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_CHATGPT);
  assert(Settings_UsageOrder(1) == USAGE_PROVIDER_OPENCODE_GO);
  assert(!Settings_HasOpenCodeUsageKey());
  assert(!Settings_HasCartoApiKey());
  Settings_Begin();
  assert(!Settings_HasCartoApiKey());
  assert(Settings_MapStyle() == MAP_STYLE_DARK_MATTER);
  assert(Settings_GetPlaneLabels() == PLANE_LABEL_CALLSIGN);

  // Weather map layers are on by default and independent of the aircraft map.
  assert(Settings_MeteoLakes() && Settings_MeteoAirports() && Settings_MeteoCityNames());
  check(R"({"meteoLakes":1})", false);
  check(R"({"meteoLakes":false,"meteoAirports":false})", true, true);
  assert(!Settings_MeteoLakes() && !Settings_MeteoAirports() && Settings_MeteoCityNames());
  assert(Settings_PlaneMapFlags() & PLANE_MAP_LAKES);
  Settings_Flush();
  Settings_Begin();
  assert(!Settings_MeteoLakes() && !Settings_MeteoAirports());
  Settings_ClearAll();
  assert(Settings_MeteoLakes() && Settings_MeteoAirports());

  // Printer address and write-only access code.
  check(R"({"printerHost":"http://192.168.1.30"})", false);
  check(R"({"printerHost":"192.168.1.30:8883"})", false);
  check(R"({"printerHost":"Printer-1.local"})", true, true);
  assert(strcmp(Settings_PrinterHost(), "Printer-1.local") == 0);
  assert(!Settings_HasPrinterCode() && !Settings_SetPrinterCode("") && !Settings_SetPrinterCode(nullptr));
  assert(!Settings_SetPrinterCode("12 45678") && Settings_SetPrinterCode("testcode"));
  Settings_SetScreenEnabled(SCREEN_PRINTER_I, true);
  Settings_SetScreen(SCREEN_PRINTER_I);
  Settings_Flush();
  Settings_Begin();
  assert(Settings_Screen() == SCREEN_PRINTER_I);
  assert(strcmp(Settings_PrinterCode(), "testcode") == 0);
  {
    JsonDocument exposed;
    Settings_Export(exposed.to<JsonObject>());
    String json;
    serializeJson(exposed, json);
    assert(exposed["hasPrinterCode"] == true && json.find("testcode") == String::npos);
  }
  check(R"({"printerCode":"testcode"})", false);
  Settings_ClearPrinterCode();
  Settings_Begin();
  assert(!Settings_HasPrinterCode());
  assert(Settings_SetPrinterCode("testcode"));
  Settings_ClearAll();
  assert(!Settings_HasPrinterCode() && !*Settings_PrinterHost());

  // An order stored by firmware without Claude keeps its two positions.
  {
    Preferences store;
    const uint8_t legacy[] = {USAGE_PROVIDER_OPENCODE_GO, USAGE_PROVIDER_CHATGPT};
    store.begin("", false);
    store.putBytes("usageOrder", legacy, sizeof(legacy));
    store.end();
  }
  Settings_Begin();
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_OPENCODE_GO);
  assert(Settings_UsageOrder(1) == USAGE_PROVIDER_CHATGPT);
  assert(Settings_UsageOrder(2) == USAGE_PROVIDER_CLAUDE);
  Settings_ClearAll();
}
