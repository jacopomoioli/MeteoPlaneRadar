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
    const uint8_t ids[] = {SCREEN_CLOCK_I, SCREEN_PLANES_I, SCREEN_ISS_I,
      SCREEN_METEO_I, SCREEN_FORECAST_I, SCREEN_CHATGPT_I, SCREEN_SETTINGS_I};
    const char* keys[] = {"clock", "planes", "iss", "meteo", "forecast", "chatgpt", "settings"};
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

int main(int argc, char** argv) {
  Settings_Begin();
  JsonDocument config, schema;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Describe(schema.to<JsonObject>());
  assert(Settings_RadarDensity() == 0);
  assert(schema["radarDensity"]["min"].as<int>() == 0);
  assert(schema["radarDensity"]["max"].as<int>() == 4);
  assert(schema["clockZone1"]["cities"]["Asia/Singapore"] == "Singapore");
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
  check(R"({"radarDensity":5})", false);
  check(R"({"radarDensity":"3"})", false);
  check(R"({"notASetting":1})", false);
  check(R"({"planePollSec":31})", false);
  check(R"({"lat":91,"lon":12})", false);
  check(R"({"tar1090Url":"invalid"})", false);
  check(R"({"altBands":[2000,1000,3000]})", false);
  check(R"({"screens":{"unknown":true}})", false);
  check(R"({"screens":{"clock":false,"planes":false,"iss":false,"forecast":false,"meteo":false,"chatgpt":false}})", false);
  Settings_SetScreenEnabled(SCREEN_PLANES_I, false);
  assert(Settings_ScreenEnabled(SCREEN_PLANES_I));
  check(R"({"screenOrder":["iss","planes","clock","meteo","forecast","chatgpt"],"screenSeconds":{"iss":45}})", true, true);
  Settings_Begin();
  assert(ScreenAt(0).id == SCREEN_ISS_I && ScreenAt(SCREEN_N - 1).id == SCREEN_SETTINGS_I);
  assert(ScreenSchedule_Seconds(SCREEN_ISS_I, 10) == 45);
  assert(ScreenSchedule_Seconds(SCREEN_ISS_I, 0) == 0);
  assert(ScreenSchedule_Seconds(SCREEN_PLANES_I, 10) == 10);
  check(R"({"screenOrder":["iss","planes","iss","meteo","forecast","chatgpt"]})", false);
  check(R"({"screenSeconds":{"iss":3601}})", false);
  check(R"({"screenSeconds":{"settings":10}})", false);

  checkWorldClocks();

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
  check(R"({"usageChatGPT":false,"usageOpenCode":false})", false);
  check(R"({"usageChatGPT":true})", true, true);
  assert(Settings_UsageChatGPT() && Settings_UsageOpenCode());
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_CHATGPT);
  assert(Settings_UsageOrder(1) == USAGE_PROVIDER_OPENCODE_GO);
  check(R"({"usageOrder":["opencode","chatgpt"]})", true, true);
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
  Settings_ClearAll();
  assert(!Settings_ClockZone(0) && !Settings_ClockZone(2));
  assert(Settings_UsageChatGPT());
  assert(!Settings_UsageOpenCode());
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_CHATGPT);
  assert(Settings_UsageOrder(1) == USAGE_PROVIDER_OPENCODE_GO);
  assert(!Settings_HasOpenCodeUsageKey());
}
