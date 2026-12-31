#include "ScreenSchedule.h"
#include "ScreenRegistry.h"
#include "SettingsDefinitions.h"
#include "Config.h"
#include <Preferences.h>
#include <cstring>

namespace {
constexpr char storageKey[] = "screenCycle";
constexpr uint16_t maxSeconds = 3600;
constexpr uint8_t dataCount = SCREEN_N - 1;
static_assert(SCREEN_N <= 32, "Screen mask uses 32 bits");

struct Schedule {
  uint8_t order[SCREEN_N];     // indexes into the default registry
  uint16_t seconds[SCREEN_N];  // indexed by stable screen ID

  Schedule() : seconds{} {
    for (uint8_t i = 0; i < SCREEN_N; ++i) order[i] = i;
  }
};
Schedule current;

int indexOf(const char* key) {
  if (key) {
    for (uint8_t i = 0; i < dataCount; ++i)
      if (!strcmp(key, ScreenDefaultAt(i).key)) return i;
  }
  return -1;
}

bool parse(JsonObjectConst cfg, Schedule& next, String& error) {
  if (cfg.containsKey("screenOrder")) {
    JsonArrayConst order = cfg["screenOrder"];
    if (order.isNull() || !order.size() || order.size() > dataCount) {
      error = "Screen order must list the data screens.";
      return false;
    }
    uint32_t used = 0;
    uint8_t pos = 0;
    for (JsonVariantConst key : order) {
      const int i = indexOf(key.as<const char*>());
      if (i < 0 || (used & (1u << i))) {
        error = "Unknown or repeated screen in screen order.";
        return false;
      }
      used |= 1u << i;
      next.order[pos++] = i;
    }
    // Backups from older firmware do not know the newest screens.
    for (uint8_t i = 0; i < dataCount; ++i)
      if (!(used & (1u << i))) next.order[pos++] = i;
  }
  if (cfg.containsKey("screenSeconds")) {
    JsonObjectConst values = cfg["screenSeconds"];
    if (values.isNull()) {
      error = "Expected durations by screen name.";
      return false;
    }
    for (JsonPairConst kv : values) {
      const int i = indexOf(kv.key().c_str());
      if (i < 0 || !kv.value().is<uint16_t>() || kv.value().as<uint16_t>() > maxSeconds) {
        error = "Use 0 to 3600 seconds for each data screen.";
        return false;
      }
      next.seconds[ScreenDefaultAt(i).id] = kv.value().as<uint16_t>();
    }
  }
  return true;
}

void describeValues(JsonArray order, JsonObject seconds, const Schedule& schedule) {
  for (uint8_t i = 0; i < dataCount; ++i) {
    const auto& screen = ScreenDefaultAt(schedule.order[i]);
    order.add(screen.key);
    seconds[screen.key] = schedule.seconds[screen.id];
  }
}
}  // namespace

uint8_t ScreenSchedule_Index(uint8_t order) {
  return order < SCREEN_N ? current.order[order] : 0;
}

uint16_t ScreenSchedule_Seconds(uint8_t id, uint16_t globalSeconds) {
  if (!globalSeconds || id >= SCREEN_N || !current.seconds[id]) return globalSeconds;
  return current.seconds[id];
}

void ScreenSchedule_Reset() { current = Schedule{}; }

void ScreenSchedule_Load(Preferences& prefs) {
  ScreenSchedule_Reset();
  if (!prefs.isKey(storageKey)) return;
  // Three bytes per entry: persistent ID, seconds low byte, seconds high byte.
  // New screens get appended in their default order when upgrading.
  uint8_t data[3 * 31];
  const size_t n = prefs.getBytes(storageKey, data, sizeof(data));
  if (!n || n % 3) return;
  Schedule loaded;
  uint32_t used = 0;
  uint8_t pos = 0;
  for (size_t j = 0; j < n; j += 3) {
    const uint8_t id = data[j];
    if (id >= SCREEN_N || id == SCREEN_SETTINGS_I) continue;
    const uint16_t seconds = data[j+1] | (uint16_t(data[j+2]) << 8);
    if ((used & (1u << id)) || seconds > maxSeconds) return;
    for (uint8_t i = 0; i < dataCount; ++i) {
      if (ScreenDefaultAt(i).id != id) continue;
      loaded.order[pos++] = i;
      loaded.seconds[id] = seconds;
      used |= 1u << id;
      break;
    }
  }
  for (uint8_t i = 0; i < dataCount; ++i)
    if (!(used & (1u << ScreenDefaultAt(i).id))) loaded.order[pos++] = i;
  current = loaded;
}

void ScreenSchedule_ToJson(JsonObject out) {
  describeValues(out["screenOrder"].to<JsonArray>(), out["screenSeconds"].to<JsonObject>(), current);
}

void ScreenSchedule_Describe(JsonObject out) {
  auto order = out["screenOrder"].to<JsonObject>();
  auto seconds = out["screenSeconds"].to<JsonObject>();
  order["label"] = "Screen order";
  seconds["label"] = "Screen durations";
  seconds["description"] = "Zero uses the global cycling interval.";
  seconds["min"] = 0;
  seconds["max"] = maxSeconds;
  order["restart"] = false;
  seconds["restart"] = false;
  describeValues(order["default"].to<JsonArray>(), seconds["default"].to<JsonObject>(), Schedule{});
}

bool ScreenSchedule_Validate(JsonObjectConst cfg, String& error) {
  Schedule next = current;
  return parse(cfg, next, error);
}

bool ScreenSchedule_Apply(JsonObjectConst cfg) {
  Schedule next = current;
  String error;
  if (!parse(cfg, next, error)) return false;
  if (!memcmp(current.order, next.order, sizeof(current.order)) &&
      !memcmp(current.seconds, next.seconds, sizeof(current.seconds))) return false;
  uint8_t data[3 * dataCount];
  for (uint8_t i = 0; i < dataCount; ++i) {
    const uint8_t id = ScreenDefaultAt(next.order[i]).id;
    data[3*i] = id;
    data[3*i+1] = next.seconds[id] & 255;
    data[3*i+2] = next.seconds[id] >> 8;
  }
  Preferences prefs;
  if (!prefs.begin(SettingsData::Namespace, false)) return false;
  const bool saved = prefs.putBytes(storageKey, data, sizeof(data)) == sizeof(data);
  prefs.end();
  if (saved) current = next;
  return saved;
}
