#include "Settings.h"
#include "SettingsSchema.h"
#include "ScreenRegistry.h"
#include "ScreenSchedule.h"
#include <Preferences.h>
#include <cassert>
#include <fstream>
#include <iostream>

// Host tests use the firmware's IDs, including the non-numeric display order.
const ScreenDescriptor& ScreenDefaultAt(uint8_t order) {
  static const auto screens = [] {
    std::array<ScreenDescriptor, SCREEN_N> result{};
    const uint8_t ids[] = {SCREEN_CLOCK_I, SCREEN_PLANES_I, SCREEN_ISS_I,
      SCREEN_METEO_I, SCREEN_FORECAST_I, SCREEN_CHATGPT_I, SCREEN_PRINTER_I, SCREEN_SETTINGS_I};
    const char* keys[] = {"clock", "planes", "iss", "meteo", "forecast", "chatgpt", "printer", "settings"};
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

int main(int argc, char** argv) {
  Settings_Begin();
  JsonDocument config, schema;
  Settings_ToJson(config.to<JsonObject>());
  Settings_Describe(schema.to<JsonObject>());
  assert(Settings_RadarDensity() == 0);
  assert(schema["radarDensity"]["min"].as<int>() == 0);
  assert(schema["radarDensity"]["max"].as<int>() == 4);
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
  check(R"({"screens":{"clock":false,"planes":false,"iss":false,"forecast":false,"meteo":false,"chatgpt":false,"printer":false}})", false);
  Settings_SetScreenEnabled(SCREEN_PLANES_I, false);
  assert(Settings_ScreenEnabled(SCREEN_PLANES_I));
  check(R"({"screenOrder":["iss","planes","clock","meteo","forecast","chatgpt"],"screenSeconds":{"iss":45}})", true, true);
  Settings_Begin();
  assert(ScreenAt(0).id == SCREEN_ISS_I && ScreenAt(SCREEN_N - 1).id == SCREEN_SETTINGS_I);
  assert(ScreenSchedule_Seconds(SCREEN_ISS_I, 10) == 45);
  assert(ScreenSchedule_Seconds(SCREEN_ISS_I, 0) == 0);
  assert(ScreenSchedule_Seconds(SCREEN_PLANES_I, 10) == 10);
  // An order from firmware without the printer screen puts it last.
  assert(ScreenAt(SCREEN_N - 2).id == SCREEN_PRINTER_I);
  check(R"({"screenOrder":[]})", false);
  check(R"({"screenOrder":["iss","planes","iss","meteo","forecast","chatgpt"]})", false);
  check(R"({"screenSeconds":{"iss":3601}})", false);
  check(R"({"screenSeconds":{"settings":10}})", false);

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
  Settings_ClearAll();
  assert(Settings_UsageChatGPT());
  assert(!Settings_UsageOpenCode());
  assert(Settings_UsageOrder(0) == USAGE_PROVIDER_CHATGPT);
  assert(Settings_UsageOrder(1) == USAGE_PROVIDER_OPENCODE_GO);
  assert(!Settings_HasOpenCodeUsageKey());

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
