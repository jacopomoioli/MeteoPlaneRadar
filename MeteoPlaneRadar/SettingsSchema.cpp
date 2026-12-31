#include "SettingsSchema.h"
#include "SettingsDefinitions.h"
#include "ScreenRegistry.h"
#include "ScreenSchedule.h"
#include "WorldClock.h"
#include <initializer_list>
#include <string.h>

namespace {
using namespace SettingsData;

const NumberDef* findNumber(const char* key) {
  for (const auto& def : Numbers) {
    if (def.field.key && strcmp(key, def.field.key) == 0) return &def;
  }
  return nullptr;
}

bool validNumber(const NumberDef& def, JsonVariantConst value) {
  if (def.type == Type::Bool) return value.is<bool>();
  return value.is<int32_t>() && value.as<int32_t>() >= def.min && value.as<int32_t>() <= def.max;
}

bool validCoordinate(const CoordinateDef& def, JsonVariantConst value) {
  return value.is<double>() && value.as<double>() >= def.min && value.as<double>() <= def.max;
}

bool validString(JsonVariantConst value) {
  const JsonString text = value.as<JsonString>();
  // Embedded NULs would be silently truncated by NVS and the string APIs.
  return !text.isNull() && text.size() == strlen(text.c_str());
}

const ScreenDescriptor* findScreen(const char* key) {
  for (uint8_t order = 0; order < SCREEN_N; ++order) {
    const auto& screen = ScreenAt(order);
    if (strcmp(key, screen.key) == 0) return &screen;
  }
  return nullptr;
}

uint32_t mergedScreens(JsonObjectConst cfg) {
  uint32_t mask = EnabledScreens();
  for (uint8_t order = 0; order < SCREEN_N; ++order) {
    const auto& screen = ScreenAt(order);
    if (screen.id == SCREEN_SETTINGS_I) continue;
    const JsonVariantConst value = cfg[screen.key];
    if (!value.is<bool>()) continue;
    const uint32_t bit = ScreenBit(screen.id);
    if (value.as<bool>()) mask |= bit;
    else mask &= ~bit;
  }
  return mask;
}

bool validArray(JsonArrayConst array, const ArrayDef& def, size_t count) {
  if (array.isNull() || array.size() > count) return false;
  for (JsonVariantConst value : array) {
    if (!value.is<uint16_t>() || value.as<uint16_t>() < def.min || value.as<uint16_t>() > def.max) return false;
  }
  return true;
}

bool validConfigField(const char* key, JsonVariantConst value) {
  if (const auto* def = findNumber(key)) return validNumber(*def, value);
  if (strcmp(key, Latitude.field.key) == 0) return validCoordinate(Latitude, value);
  if (strcmp(key, Longitude.field.key) == 0) return validCoordinate(Longitude, value);
  for (uint8_t i = 0; i < TextCount; ++i) {
    if (strcmp(key, Texts[i].field.key) == 0) {
      return validString(value) && ValidText(static_cast<Text>(i), value.as<const char*>());
    }
  }
  for (const auto& def : ClockZones) {
    if (strcmp(key, def.field.key) != 0) continue;
    if (!validString(value)) return false;
    const char* id = value.as<const char*>();
    return !*id || WorldClock_Find(id);
  }
  for (const auto& option : MapOptions) {
    if (strcmp(key, option.field.key) != 0) continue;
    if (!option.on) return value.is<bool>();
    if (!validString(value)) return false;
    const char* text = value.as<const char*>();
    return strcmp(text, option.on) == 0 || strcmp(text, option.off) == 0;
  }
  for (const auto& option : PlaneLabelOptions) {
    if (strcmp(key, option.field.key) == 0) return value.is<bool>();
  }
  if (strcmp(key, AltBands.field.key) == 0) {
    const JsonArrayConst array = value.as<JsonArrayConst>();
    return array.size() == BandCount && validArray(array, AltBands, BandCount) &&
           ValidBands(array[0].as<uint16_t>(), array[1].as<uint16_t>(), array[2].as<uint16_t>());
  }
  if (strcmp(key, AltColors.field.key) == 0) return validArray(value.as<JsonArrayConst>(), AltColors, ColorCount);
  if (strcmp(key, LegacyAlertDetail) == 0) return value.is<bool>();
  if (strcmp(key, LegacyWindowAz) == 0) return value.is<uint16_t>();
  if (strcmp(key, SchemaVersion) == 0) {
    return value.is<uint8_t>() && value.as<uint8_t>() == SETTINGS_SCHEMA_VERSION;
  }
  // Read-only metadata emitted by backups/config responses.
  if (strcmp(key, HasLocation) == 0 || strcmp(key, HasPassword) == 0 ||
      strcmp(key, "hasOpenCodeUsageKey") == 0 || strcmp(key, "hasPrinterCode") == 0 ||
      strcmp(key, "hasCartoApiKey") == 0 ||
      strcmp(key, "apMode") == 0 || strcmp(key, "restartPending") == 0) return value.is<bool>();
  if (strcmp(key, FirmwareVersion) == 0 || strcmp(key, "ip") == 0) return value.is<const char*>();
  if (strcmp(key, "restartIn") == 0) return value.is<uint32_t>();
  if (strcmp(key, "wifi") == 0 || strcmp(key, "screenRegistry") == 0) return value.is<JsonArrayConst>();
  return false;
}

bool fail(String& error, const char* key) {
  error = key;
  return false;
}

JsonObject describe(JsonObject out, const Field& field) {
  JsonObject setting = out[field.key].to<JsonObject>();
  setting["label"] = field.label;
  if (field.description) setting["description"] = field.description;
  setting["restart"] = field.restart;
  return setting;
}

void describeArray(JsonObject out, const ArrayDef& def, const ArrayItem* items, size_t count) {
  JsonObject setting = describe(out, def.field);
  JsonArray defaults = setting["default"].to<JsonArray>();
  for (size_t i = 0; i < count; ++i) defaults.add(items[i].initial);
  setting["min"] = def.min;
  setting["max"] = def.max;
}

const char* numberKey(Number id) { return Definition(id).field.key; }

constexpr char UsageOrderKey[] = "usageOrder";
constexpr const char* UsageProviderKeys[USAGE_PROVIDER_COUNT] = {"chatgpt", "opencode", "claude"};

bool parseUsageOrder(JsonVariantConst value, uint8_t* out) {
  const JsonArrayConst array = value.as<JsonArrayConst>();
  if (array.isNull()) return false;
  uint8_t seen = 0;
  uint8_t index = 0;
  for (JsonVariantConst item : array) {
    const JsonString text = item.as<JsonString>();
    if (text.isNull() || text.size() != strlen(text.c_str())) return false;
    int provider = -1;
    for (uint8_t i = 0; i < USAGE_PROVIDER_COUNT; ++i) {
      if (strcmp(text.c_str(), UsageProviderKeys[i]) == 0) { provider = i; break; }
    }
    if (provider < 0 || (seen & (1u << provider))) return false;
    seen |= 1u << provider;
    if (out) out[index] = static_cast<uint8_t>(provider);
    ++index;
  }
  // Backups made before Claude was added list the first two providers only.
  constexpr uint8_t claudeBit = 1u << USAGE_PROVIDER_CLAUDE;
  if (index == USAGE_PROVIDER_CLAUDE && !(seen & claudeBit)) {
    if (out) out[index] = USAGE_PROVIDER_CLAUDE;
    ++index;
  }
  return index == USAGE_PROVIDER_COUNT;
}
}

bool Settings_Validate(JsonObjectConst cfg, String& error) {
  error = "";
  if (cfg.isNull()) return fail(error, "config");
  for (JsonPairConst entry : cfg) {
    const char* key = entry.key().c_str();
    if (entry.key().size() != strlen(key)) return fail(error, "config");
    if (strcmp(key, "screenOrder") == 0 || strcmp(key, "screenSeconds") == 0 ||
        strcmp(key, UsageOrderKey) == 0) continue;
    const JsonVariantConst value = entry.value();
    if (strcmp(key, Screens.key) != 0) {
      if (!validConfigField(key, value)) return fail(error, key);
      continue;
    }

    const JsonObjectConst screens = value.as<JsonObjectConst>();
    if (screens.isNull()) return fail(error, key);
    for (JsonPairConst option : screens) {
      const auto* screen = findScreen(option.key().c_str());
      if (option.key().size() != strlen(option.key().c_str()) || !screen ||
          !option.value().is<bool>() || (screen->id == SCREEN_SETTINGS_I && !option.value().as<bool>())) {
        error = "screens.";
        error += option.key().c_str();
        return false;
      }
    }
    if (!mergedScreens(screens)) return fail(error, Screens.key);
  }

  const JsonVariantConst usageOrderValue = cfg[UsageOrderKey];
  if (!usageOrderValue.isNull() && !parseUsageOrder(usageOrderValue, nullptr))
    return fail(error, UsageOrderKey);

  const JsonVariantConst lat = cfg[Latitude.field.key];
  const JsonVariantConst lon = cfg[Longitude.field.key];
  if ((!lat.isNull() || !lon.isNull()) &&
      (lat | Settings_Lat()) == 0 && (lon | Settings_Lon()) == 0) return fail(error, Latitude.field.key);

  const JsonVariantConst gpt = cfg[numberKey(Number::UsageChatGPT)];
  const JsonVariantConst openCode = cfg[numberKey(Number::UsageOpenCode)];
  const JsonVariantConst claude = cfg[numberKey(Number::UsageClaude)];
  if (gpt.is<bool>() || openCode.is<bool>() || claude.is<bool>()) {
    const bool gptOn = gpt.is<bool>() ? gpt.as<bool>() : Settings_UsageChatGPT();
    const bool openCodeOn = openCode.is<bool>() ? openCode.as<bool>() : Settings_UsageOpenCode();
    const bool claudeOn = claude.is<bool>() ? claude.as<bool>() : Settings_UsageClaude();
    if (!gptOn && !openCodeOn && !claudeOn) return fail(error, "usageProvider");
  }

  const JsonVariantConst lo = cfg[numberKey(Number::AltMin)];
  const JsonVariantConst hi = cfg[numberKey(Number::AltMax)];
  if ((!lo.isNull() || !hi.isNull()) &&
      (lo | Settings_AltMinFt()) >= (hi | Settings_AltMaxFt())) return fail(error, numberKey(Number::AltMax));
  return ScreenSchedule_Validate(cfg, error);
}

bool Settings_RequiresRestart(const char* key) {
  if (!key) return false;
  for (const Field* field : {&Latitude.field, &Longitude.field, &Screens}) {
    if (strcmp(key, field->key) == 0) return field->restart;
  }
  return false;
}

bool Settings_StageRestart(JsonObject patch, JsonDocument& pending) {
  bool staged = false;
  for (auto it = patch.begin(); it != patch.end();) {
    auto field = it;
    ++it;
    const auto key = (*field).key();
    if (!Settings_RequiresRestart(key.c_str())) continue;
    pending[key] = (*field).value();
    patch.remove(field);
    staged = true;
  }
  return staged;
}

void Settings_Describe(JsonObject out) {
  for (const auto& def : Numbers) {
    if (!def.field.key) continue;
    JsonObject setting = describe(out, def.field);
    if (def.type == Type::Bool) {
      setting["default"] = def.initial != 0;
    } else {
      setting["default"] = def.initial;
      setting["min"] = def.min;
      setting["max"] = def.max;
    }
  }
  out[numberKey(Number::RadarDensity)]["description"] = "0 auto, 1 minimal, 2 clean, 3 normal, 4 detailed.";
  out[numberKey(Number::MapStyle)]["description"] =
    "0 Dark Matter, 1 Positron, 2 Voyager, 3 Automatic (Positron by day, Dark Matter at night).";
  out[numberKey(Number::PlaneRangeOutline)]["description"] =
    "Show tar1090's actual range outline from data/outline.json when an Aircraft source is tar1090.";
  for (const CoordinateDef* def : {&Latitude, &Longitude}) {
    JsonObject setting = describe(out, def->field);
    setting["default"] = def->initial;
    setting["min"] = def->min;
    setting["max"] = def->max;
  }
  for (const auto& def : Texts) {
    JsonObject setting = describe(out, def.field);
    setting["default"] = "";
    setting["maxLength"] = def.max;
  }
  for (const auto& def : ClockZones) describe(out, def.field)["default"] = "";
  // All three selectors share the same catalog; send it once.
  JsonObject cities = out[ClockZones[0].field.key]["cities"].to<JsonObject>();
  for (size_t i = 0; i < WorldClock_ZoneCount; ++i) {
    const auto& zone = WorldClock_Zones[i];
    cities[zone.id] = zone.city;
  }
  for (const auto& option : MapOptions) {
    JsonObject setting = describe(out, option.field);
    const bool enabled = (MapDefault & option.flag) != 0;
    if (option.on) {
      setting["default"] = enabled ? option.on : option.off;
      JsonArray choices = setting["choices"].to<JsonArray>();
      choices.add(option.off);
      choices.add(option.on);
    } else {
      setting["default"] = enabled;
    }
  }
  for (const auto& option : PlaneLabelOptions) {
    describe(out, option.field)["default"] = (PlaneLabelsDefault & option.flag) != 0;
  }
  describeArray(out, AltBands, BandItems, BandCount);
  describeArray(out, AltColors, ColorItems, ColorCount);
  {
    JsonObject order = out[UsageOrderKey].to<JsonObject>();
    order["label"] = "AI Usage display order";
    order["description"] = "Order in which enabled AI Usage providers are shown.";
    order["restart"] = false;
    JsonArray defaults = order["default"].to<JsonArray>();
    for (uint8_t i = 0; i < USAGE_PROVIDER_COUNT; ++i) defaults.add(UsageProviderKeys[i]);
  }
  JsonObject screens = describe(out, Screens);
  JsonObject defaults = screens["default"].to<JsonObject>();
  JsonObject labels = screens["labels"].to<JsonObject>();
  for (uint8_t order = 0; order < SCREEN_N; ++order) {
    const auto& screen = ScreenAt(order);
    defaults[screen.key] = screen.id == SCREEN_SETTINGS_I || (DefaultScreens & ScreenBit(screen.id)) != 0;
    labels[screen.key] = screen.name;
  }
  ScreenSchedule_Describe(out);
}

void Settings_ToJson(JsonObject out) {
  out[Latitude.field.key] = Settings_Lat();
  out[Longitude.field.key] = Settings_Lon();
  out[HasLocation] = Settings_HasLocation();
  out[HasPassword] = Settings_HasAdminPassword();
  out["hasOpenCodeUsageKey"] = Settings_HasOpenCodeUsageKey();
  out["hasPrinterCode"] = Settings_HasPrinterCode();
  out["hasCartoApiKey"] = Settings_HasCartoApiKey();
  for (uint8_t i = 0; i < NumberCount; ++i) {
    const auto& def = Numbers[i];
    if (!def.field.key) continue;
    const int32_t value = ReadNumber(static_cast<Number>(i));
    if (def.type == Type::Bool) out[def.field.key] = value != 0;
    else out[def.field.key] = value;
  }
  for (uint8_t i = 0; i < TextCount; ++i) {
    out[Texts[i].field.key] = ReadText(static_cast<Text>(i));
  }
  for (uint8_t i = 0; i < CLOCK_ZONE_SLOTS; ++i) {
    const auto* zone = Settings_ClockZone(i);
    out[ClockZones[i].field.key] = zone ? zone->id : "";
  }
  for (const auto& option : MapOptions) {
    const bool enabled = (Settings_PlaneMapFlags() & option.flag) != 0;
    if (option.on) out[option.field.key] = enabled ? option.on : option.off;
    else out[option.field.key] = enabled;
  }
  const uint8_t labels = Settings_GetPlaneLabels();
  for (const auto& option : PlaneLabelOptions) {
    out[option.field.key] = (labels & option.flag) != 0;
  }
  JsonArray bands = out[AltBands.field.key].to<JsonArray>();
  for (size_t i = 0; i < BandCount; ++i) bands.add(Settings_AltBandM(i));
  JsonArray colors = out[AltColors.field.key].to<JsonArray>();
  for (size_t i = 0; i < ColorCount; ++i) colors.add(Settings_AltColor(i));
  JsonObject screens = out[Screens.key].to<JsonObject>();
  for (uint8_t order = 0; order < SCREEN_N; ++order) {
    const auto& screen = ScreenAt(order);
    if (screen.id != SCREEN_SETTINGS_I) screens[screen.key] = Settings_ScreenEnabled(screen.id);
  }
  JsonArray usageOrder = out[UsageOrderKey].to<JsonArray>();
  for (uint8_t i = 0; i < USAGE_PROVIDER_COUNT; ++i) {
    const uint8_t provider = Settings_UsageOrder(i);
    if (provider < USAGE_PROVIDER_COUNT) usageOrder.add(UsageProviderKeys[provider]);
  }
  ScreenSchedule_ToJson(out);
}

void Settings_Export(JsonObject out) {
  Settings_ToJson(out);
  out.remove("hasCartoApiKey");
  out[SchemaVersion] = SETTINGS_SCHEMA_VERSION;
  out[FirmwareVersion] = FW_VERSION;
}

bool Settings_FromJson(JsonObjectConst in) {
  bool changed = false;
  const JsonVariantConst lat = in[Latitude.field.key];
  const JsonVariantConst lon = in[Longitude.field.key];
  if (!lat.isNull() || !lon.isNull()) {
    const double newLat = lat | Settings_Lat();
    const double newLon = lon | Settings_Lon();
    if (newLat != Settings_Lat() || newLon != Settings_Lon() || !Settings_HasLocation()) {
      Settings_SetLocation(newLat, newLon);
      changed = true;
    }
  }

  for (uint8_t i = 0; i < NumberCount; ++i) {
    const auto& def = Numbers[i];
    if (!def.field.key || def.write == Write::Grouped) continue;
    const JsonVariantConst value = in[def.field.key];
    if (!value.isNull()) {
      const int32_t number = def.type == Type::Bool ? value.as<bool>() : value.as<int32_t>();
      changed |= WriteNumber(static_cast<Number>(i), number);
    }
  }
  if (in[numberKey(Number::PlaneAlertMode)].isNull() && in[LegacyAlertDetail].is<bool>()) {
    changed |= WriteNumber(Number::PlaneAlertMode, in[LegacyAlertDetail].as<bool>() ? PA_MODE_DETAIL : PA_MODE_RADAR);
  }
  for (uint8_t i = 0; i < TextCount; ++i) {
    changed |= WriteText(static_cast<Text>(i), in[Texts[i].field.key].as<const char*>());
  }
  for (uint8_t i = 0; i < CLOCK_ZONE_SLOTS; ++i) {
    changed |= WriteClockZone(i, in[ClockZones[i].field.key].as<const char*>());
  }
  uint8_t flags = Settings_PlaneMapFlags();
  for (const auto& option : MapOptions) {
    const JsonVariantConst value = in[option.field.key];
    if (value.isNull()) continue;
    bool enabled;
    if (option.on) {
      const char* text = value.as<const char*>();
      if (!text) continue;
      enabled = strcmp(text, option.on) == 0;
      if (!enabled && strcmp(text, option.off) != 0) continue;
    } else {
      if (!value.is<bool>()) continue;
      enabled = value.as<bool>();
    }
    if (enabled) flags |= option.flag;
    else flags &= ~option.flag;
  }
  if (flags != Settings_PlaneMapFlags()) {
    WriteMapFlags(flags);
    changed = true;
  }

  uint8_t labels = Settings_GetPlaneLabels();
  for (const auto& option : PlaneLabelOptions) {
    const JsonVariantConst value = in[option.field.key];
    if (!value.is<bool>()) continue;
    if (value.as<bool>()) labels |= option.flag;
    else labels &= ~option.flag;
  }
  changed |= WritePlaneLabels(labels);

  const JsonArrayConst bands = in[AltBands.field.key];
  if (bands.size() == BandCount) {
    const uint16_t first = bands[0].as<uint16_t>();
    const uint16_t middle = bands[1].as<uint16_t>();
    const uint16_t last = bands[2].as<uint16_t>();
    if (first != Settings_AltBandM(0) || middle != Settings_AltBandM(1) || last != Settings_AltBandM(2)) {
      Settings_SetAltBandsM(first, middle, last);
      changed = true;
    }
  }
  const JsonArrayConst colors = in[AltColors.field.key];
  for (size_t i = 0; i < colors.size() && i < ColorCount; ++i) {
    const uint16_t color = colors[i].as<uint16_t>();
    if (color != Settings_AltColor(i)) {
      Settings_SetAltColor(i, color);
      changed = true;
    }
  }

  const JsonVariantConst usageOrderValue = in[UsageOrderKey];
  if (!usageOrderValue.isNull()) {
    uint8_t order[USAGE_PROVIDER_COUNT] = {};
    if (parseUsageOrder(usageOrderValue, order)) {
      bool same = true;
      for (uint8_t i = 0; i < USAGE_PROVIDER_COUNT; ++i)
        if (Settings_UsageOrder(i) != order[i]) same = false;
      if (!same && Settings_SetUsageOrder(order, USAGE_PROVIDER_COUNT)) changed = true;
    }
  }

  const uint16_t lo = in[numberKey(Number::AltMin)] | Settings_AltMinFt();
  const uint16_t hi = in[numberKey(Number::AltMax)] | Settings_AltMaxFt();
  if (lo != Settings_AltMinFt() || hi != Settings_AltMaxFt()) {
    Settings_SetAltRangeFt(lo, hi);
    changed = true;
  }
  const JsonObjectConst screens = in[Screens.key];
  if (!screens.isNull()) changed |= WriteScreens(mergedScreens(screens));
  changed |= ScreenSchedule_Apply(in);
  return changed;
}
