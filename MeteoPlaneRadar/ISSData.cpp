#include "ISSData.h"
#include "FeedJobs.h"
#include "Net.h"
#include "Outside.h"
#include "SrcHealth.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <memory>

static constexpr char NASA_URL[] =
  "https://nasa-public-data.s3.amazonaws.com/iss-coords/current/ISS_OEM/ISS.OEM_J2K_EPH.txt";
static constexpr char DOCKING_URL[] =
  "https://ll.thespacedevs.com/2.3.0/docking_events/"
  "?space_station_target__id=4&docked=true&format=json&limit=20";
static constexpr char BACKUP_URL[] =
  "https://api.wheretheiss.at/v1/satellites/25544/positions?units=kilometers&timestamps=";

static constexpr unsigned long MINUTE = 60000UL;
static constexpr unsigned long NASA_REFRESH = 180 * MINUTE;
static constexpr unsigned long DOCK_REFRESH = 30 * MINUTE;
static constexpr unsigned long DOCK_EXPIRY = 360 * MINUTE;
static constexpr size_t OEM_CAPACITY = 1024 * 1024;
static constexpr int BACKUP_STEP = 360;
static constexpr int BACKUP_COUNT = 10;

static SrcHealth s_nasaHealth, s_dockHealth, s_backupHealth;
static const char* s_nasaStatus = "Waiting for NASA";
static const char* s_dockError = "Loading docking status";
static ISSDock s_ports[ISS_PORT_COUNT];
static bool s_otherPort;
static std::unique_ptr<ISSOrbit> s_orbit;
static ISSPosition s_backup[BACKUP_COUNT];
static time_t s_backupStart;

static FeedJob s_job;
static uint32_t s_revision;
static const char* s_fetchError;
static std::unique_ptr<ISSOrbit> s_candidate;
static ISSPosition s_backupResult[BACKUP_COUNT];
static time_t s_backupResultStart;
static ISSDock s_dockResult[ISS_PORT_COUNT];
static bool s_otherResult;

uint32_t ISSData_Revision() { return s_revision; }

static void fetchOrbit() {
  auto* body = static_cast<uint8_t*>(heap_caps_malloc(OEM_CAPACITY, MALLOC_CAP_SPIRAM));
  if (!body) {
    s_fetchError = "NASA buffer unavailable";
    return;
  }
  s_fetchError = nullptr;
  if (Net_GetBinary(NASA_URL, body, OEM_CAPACITY, nullptr, "ISS NASA", true, 30000)) {
    s_candidate.reset(new (std::nothrow) ISSOrbit);
    if (!s_candidate || !s_candidate->load(reinterpret_cast<char*>(body), time(nullptr))) {
      s_fetchError = "NASA file has no usable position";
      s_candidate.reset();
    }
  } else {
    s_fetchError = "NASA download failed";
  }
  heap_caps_free(body);
  if (!s_candidate) Serial.printf("ISS: %s\n", s_fetchError);
}

static bool backupPosition(double utc, ISSPosition& point) {
  const double index = (utc - s_backupStart) / BACKUP_STEP;
  if (!s_backupStart || index < 0 || index > BACKUP_COUNT - 1) return false;

  // Interpolate four equally spaced positions. Unwrap longitudes around the
  // nearby sample so crossing the date line does not send the marker around Earth.
  const int base = constrain(static_cast<int>(index) - 1, 0, BACKUP_COUNT - 4);
  const double u = index - base;
  const double weights[] = {
    -(u-1)*(u-2)*(u-3)/6, u*(u-2)*(u-3)/2,
    -u*(u-1)*(u-3)/2, u*(u-1)*(u-2)/6
  };
  const double origin = s_backup[base + 1].longitude;
  ISSPosition p{};
  for (int i = 0; i < 4; ++i) {
    const auto& sample = s_backup[base + i];
    p.latitude += weights[i] * sample.latitude;
    p.longitude += weights[i] * remainder(sample.longitude - origin, 360.0);
    p.altitudeKm += weights[i] * sample.altitudeKm;
  }
  p.longitude = remainder(p.longitude + origin, 360.0);
  point = p;
  return true;
}

static bool fetchBackup() {
  const time_t start = time(nullptr) - 4 * BACKUP_STEP;
  char url[240];
  size_t len = strlcpy(url, BACKUP_URL, sizeof(url));
  for (int i = 0; i < BACKUP_COUNT; ++i) {
    len += snprintf(url + len, sizeof(url) - len, "%s%lld",
                    i ? "," : "", static_cast<long long>(start + i * BACKUP_STEP));
  }
  String body;
  if (!Net_GetString(url, body, "ISS backup", true)) return false;
  JsonDocument filter, doc;
  filter[0]["id"] = filter[0]["timestamp"] = true;
  filter[0]["latitude"] = filter[0]["longitude"] = filter[0]["altitude"] = true;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) return false;
  const JsonArrayConst rows = doc.as<JsonArrayConst>();
  if (rows.size() != BACKUP_COUNT) return false;

  ISSPosition values[BACKUP_COUNT];
  int i = 0;
  for (JsonObjectConst row : rows) {
    ISSPosition value{row["latitude"] | NAN, row["longitude"] | NAN, row["altitude"] | NAN};
    if ((row["id"] | 0) != 25544 || row["timestamp"].as<int64_t>() != start + i * BACKUP_STEP ||
        !(fabs(value.latitude) <= 55 && fabs(value.longitude) <= 180 &&
          value.altitudeKm >= 250 && value.altitudeKm <= 600))
      return false;
    values[i++] = value;
  }
  memcpy(s_backupResult, values, sizeof(values));
  s_backupResultStart = start;
  return true;
}

static int portIndex(int id) {
  switch (id) {
    case 12:  // Legacy Node 2 forward name
    case 19: return HARMONY_FORWARD;
    case 30: return HARMONY_ZENITH;
    case 21: return HARMONY_NADIR;
    case 1:  return UNITY_NADIR;
    case 2:  return ZVEZDA_AFT;
    case 3:  return POISK_ZENITH;
    case 13: return RASSVET_NADIR;
    case 42: return PRICHAL_NADIR;
    default: return -1;
  }
}

static ISSVehicle vehicleType(const char* type, const char* name) {
  if (strcasestr(type, "Dragon") || strcasestr(name, "Dragon")) return ISS_DRAGON;
  if (strcasestr(type, "Soyuz") || strcasestr(name, "Soyuz")) return ISS_SOYUZ;
  if (strcasestr(type, "Progress") || strcasestr(name, "Progress")) return ISS_PROGRESS;
  if (strcasestr(type, "Cygnus") || strcasestr(name, "Cygnus")) return ISS_CYGNUS;
  if (strcasestr(type, "HTV") || strcasestr(name, "HTV")) return ISS_HTV;
  if (strcasestr(type, "Starliner") || strcasestr(name, "Starliner")) return ISS_STARLINER;
  if (strcasestr(type, "Dream Chaser") || strcasestr(name, "Dream Chaser")) return ISS_DREAM_CHASER;
  return ISS_OTHER;
}

static bool parseDocks(const String& body, time_t now) {
  JsonDocument filter, doc;
  filter["next"] = filter["count"] = true;
  JsonObject selected = filter["results"][0].to<JsonObject>();
  selected["docking"] = selected["departure"] = true;
  selected["docking_location"]["id"] = true;
  selected["space_station_target"]["id"] = true;
  auto spacecraft = selected["flight_vehicle_chaser"]["spacecraft"];
  spacecraft["name"] = spacecraft["spacecraft_config"]["name"] = true;
  selected["payload_flight_chaser"]["payload"]["name"] = true;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) return false;
  JsonArrayConst rows = doc["results"].as<JsonArrayConst>();
  if (rows.isNull() || !doc["next"].isNull() ||
      (doc["count"] | -1) != static_cast<int>(rows.size())) return false;

  ISSDock latest[ISS_PORT_COUNT]{};
  double times[ISS_PORT_COUNT]{};
  bool other = false;
  for (JsonObjectConst row : rows) {
    if ((row["space_station_target"]["id"] | 0) != 4) return false;
    double arrival, departure;
    if (!ISS_ParseUtc(row["docking"] | "", arrival)) return false;
    const char* departureText = row["departure"] | "";
    if (*departureText && !ISS_ParseUtc(departureText, departure)) return false;
    if (arrival > now || (*departureText && departure <= now)) continue;

    const int port = portIndex(row["docking_location"]["id"] | 0);
    if (port < 0) {
      other = true;
      continue;
    }
    if (arrival <= times[port]) continue;
    times[port] = arrival;

    const JsonObjectConst craft = row["flight_vehicle_chaser"]["spacecraft"];
    const char* type = craft["spacecraft_config"]["name"] | "";
    const char* name = craft["name"] | "";
    if (!*name) name = row["payload_flight_chaser"]["payload"]["name"] | "";
    auto& dock = latest[port];
    dock.vehicle = vehicleType(type, name);
    if (!*name) name = *type ? type : "Unknown vehicle";
    if (dock.vehicle == ISS_DRAGON && strncmp(name, "Crew Dragon ", 12) == 0) name += 5;
    const char* cygnusMission = dock.vehicle == ISS_CYGNUS ? strcasestr(name, "NG-") : nullptr;
    if (cygnusMission) {
      // Keep the mission number visible when the feed includes a long dedication.
      const int len = strcspn(cygnusMission, " (");
      snprintf(dock.name, sizeof(dock.name), "Cygnus %.*s", len, cygnusMission);
    } else {
      strlcpy(dock.name, name, sizeof(dock.name));
      if (char* dedication = strstr(dock.name, " (")) *dedication = '\0';
    }
  }
  memcpy(s_dockResult, latest, sizeof(latest));
  s_otherResult = other;
  return true;
}

static bool due(const SrcHealth& health) {
  return !health.tried || health.nextIn() == 0;
}

void ISSData_Tick() {
  if (s_job.busy() || WiFi.status() != WL_CONNECTED || !Outside_TimeValid()) return;

  if (due(s_dockHealth)) {
    s_job.submit([] {
      String body;
      if (!Net_GetString(DOCKING_URL, body, "ISS docks", true))
        s_fetchError = "Docking download failed";
      else
        s_fetchError = parseDocks(body, time(nullptr)) ? nullptr : "Docking data unreadable";
    }, [] {
      if (s_fetchError) {
        s_dockError = s_fetchError;
        s_dockHealth.failed(2 * MINUTE, DOCK_REFRESH);
      } else {
        memcpy(s_ports, s_dockResult, sizeof(s_ports));
        s_otherPort = s_otherResult;
        s_dockHealth.result(true, DOCK_REFRESH);
      }
    });
    return;
  }
  if (due(s_nasaHealth)) {
    s_job.submit(fetchOrbit, [] {
      if (s_candidate) {
        s_orbit = std::move(s_candidate);
        ++s_revision;
        s_nasaStatus = "NASA trajectory";
        const double untilEndMs = (s_orbit->end() - time(nullptr) - 300) * 1000;
        const auto wait = static_cast<unsigned long>(fmax(MINUTE, fmin(NASA_REFRESH, untilEndMs)));
        s_nasaHealth.result(true, wait);
      } else {
        s_nasaStatus = s_fetchError;
        s_nasaHealth.failed(MINUTE, 15 * MINUTE);
      }
    });
    return;
  }

  if (!due(s_backupHealth)) return;
  // With a good NASA orbit, check availability at most once per second.
  static time_t lastBackupCheck;
  const time_t now = time(nullptr);
  if (now == lastBackupCheck) return;
  lastBackupCheck = now;
  ISSPosition current;
  if (s_orbit && s_orbit->position(now, current)) return;
  s_job.submit([] {
    s_backupResultStart = 0;
    fetchBackup();
  }, [] {
    if (s_backupResultStart) {
      memcpy(s_backup, s_backupResult, sizeof(s_backup));
      s_backupStart = s_backupResultStart;
      ++s_revision;
      s_backupHealth.result(true, ISS_POSITION_REFRESH_MS);
    } else {
      s_backupHealth.failed(MINUTE, 10 * MINUTE);
    }
  });
}

bool ISSData_UsingBackup() {
  ISSPosition p;
  const time_t now = time(nullptr);
  return (!s_orbit || !s_orbit->position(now, p)) && backupPosition(now, p);
}

bool ISSData_Position(double utc, ISSPosition& position, bool backup) {
  return backup ? backupPosition(utc, position) :
                               s_orbit && s_orbit->position(utc, position);
}

const char* ISSData_PositionStatus() {
  ISSPosition p;
  if (s_orbit && s_orbit->position(time(nullptr), p))
    return s_nasaHealth.down() ? "Cached NASA trajectory" : "NASA trajectory";
  if (ISSData_UsingBackup()) return "Backup position feed";
  return s_nasaStatus;
}

const ISSDock* ISSData_Docks() {
  return s_dockHealth.age() <= DOCK_EXPIRY ? s_ports : nullptr;
}

const char* ISSData_DockingStatus() {
  if (!ISSData_Docks()) return s_dockHealth.everOk ? "Docking data expired" : s_dockError;
  if (s_dockHealth.down() || WiFi.status() != WL_CONNECTED) return "Cached docking status";
  return s_otherPort ? "Vehicle at an unshown port" : "";
}
