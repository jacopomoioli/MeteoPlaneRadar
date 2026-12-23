// =============================================================================
//  MeteoPlaneRadar
//  Open-Meteo forecast + air quality. See Forecast.h.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "Forecast.h"
#include "FeedJobs.h"
#include "SrcHealth.h"
#include "TimeZone.h"
#include "Net.h"
#include "Settings.h"
#include "Outside.h"
#include "Status.h"
#include <ArduinoJson.h>
#include <WiFi.h>

// --- Forecast state ---
struct ForecastSnapshot {
  FcHour hours[FORECAST_HOURS];
  FcDay days[FORECAST_DAYS];
  int hourN, dayN;
  bool valid, curOk;
  float temp, precip, wind;
  int code;
  int16_t windDir;
  time_t sunrise, sunset;
};
static ForecastSnapshot s_forecast{}, s_forecastResult{};

struct AirQualitySnapshot {
  bool valid = false;
  int aqi = -1;
  float pm25 = 0, pm10 = 0;
  int pollen = -1;
  const char* pollenWorst = "";
};
static AirQualitySnapshot s_air, s_airResult;
static FeedJob s_job;
static double s_lat, s_lon;
static bool s_fetchOk, s_haveOffset, s_haveCurrent;
static int s_offset;

static unsigned long s_lastTry, s_aqLastTry;
static SrcHealth s_health;
static bool s_everTried, s_forceNext, s_aqEverTried;
static uint32_t s_revision;

uint32_t Forecast_Revision() { return s_revision; }
void Forecast_Invalidate() { s_forceNext = true; }

bool Forecast_Valid()        { return s_forecast.valid; }
const SrcHealth& Forecast_Health() { return s_health; }
int  Forecast_HourCount()    { return s_forecast.hourN; }
const FcHour* Forecast_Hours() { return s_forecast.hours; }
int  Forecast_DayCount()     { return s_forecast.dayN; }
const FcDay*  Forecast_Days()  { return s_forecast.days; }

bool  Forecast_CurrentValid() { return s_forecast.curOk; }
float Forecast_CurrentTemp()  { return s_forecast.temp; }
float Forecast_CurrentPrecip(){ return s_forecast.precip; }
float Forecast_CurrentWind()  { return s_forecast.wind; }
int Forecast_CurrentWindDir() { return s_forecast.windDir; }

void Forecast_FormatWindUnit(char* out, size_t cap, int direction) {
  static const char* const points[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  if (direction < 0 || direction > 360) snprintf(out, cap, "km/h");
  else snprintf(out, cap, "km/h %s", points[((direction + 22) / 45) % 8]);
}
int   Forecast_CurrentCode()  { return s_forecast.code; }

bool Forecast_SunTimes(time_t* rise, time_t* set) {
  if (!s_forecast.sunrise || !s_forecast.sunset) return false;
  if (rise) *rise = s_forecast.sunrise;
  if (set)  *set  = s_forecast.sunset;
  return true;
}

// -----------------------------------------------------------------------------
//  Forecast
// -----------------------------------------------------------------------------
static int16_t windDirection(JsonVariantConst value) {
  const float degrees = value | -1.0f;
  return degrees >= 0.0f && degrees <= 360.0f ? lroundf(degrees) : -1;
}

static bool fetchForecast() {
  char url[512];
  // forecast_hours starts at the CURRENT hour, so hourly[0] is always "now" and
  // no searching through a day-aligned array is needed.
  snprintf(url, sizeof(url),
    "%s?latitude=%.4f&longitude=%.4f"
    "&current=temperature_2m,precipitation,weather_code,wind_speed_10m,wind_direction_10m"
    "&hourly=temperature_2m,precipitation,weather_code,wind_speed_10m,wind_direction_10m"
    "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_sum,"
    "wind_speed_10m_max,sunrise,sunset"
    "&timeformat=unixtime&timezone=auto&forecast_hours=%d&forecast_days=%d",
    FORECAST_URL, s_lat, s_lon,
    FORECAST_HOURS, FORECAST_DAYS);

  String body;
  if (!Net_GetString(url, body, "FORECAST")) {
    return false;
  }

  // timezone=auto rather than timezone=UTC, which is what this asked for up to
  // 0.7.0. Two things change and both are wanted:
  //
  //   1. The answer carries utc_offset_seconds for the user's own coordinates,
  //      which is where the clock gets its time zone from (TimeZone.h). No
  //      extra request, because this one runs every half hour anyway.
  //   2. The DAILY rows are now bucketed by local days. They used to be UTC
  //      days, so "today's maximum" ran from 02:00 to 02:00 in Czech summer.
  //
  // timeformat=unixtime keeps every timestamp a plain UTC epoch either way, so
  // nothing downstream had to change: the hourly rows are still instants, and
  // the daily rows are still the instant at which that local day began.
  JsonDocument filter;
  filter["utc_offset_seconds"] = true;
  filter["current"]["temperature_2m"] = true;
  filter["current"]["precipitation"]  = true;
  filter["current"]["weather_code"]   = true;
  filter["current"]["wind_speed_10m"] = true;
  filter["current"]["wind_direction_10m"] = true;
  JsonObject fh = filter["hourly"].to<JsonObject>();
  fh["time"] = true; fh["temperature_2m"] = true; fh["precipitation"] = true;
  fh["weather_code"] = true; fh["wind_speed_10m"] = true; fh["wind_direction_10m"] = true;
  JsonObject fd = filter["daily"].to<JsonObject>();
  fd["time"] = true; fd["weather_code"] = true;
  fd["temperature_2m_max"] = true; fd["temperature_2m_min"] = true;
  fd["precipitation_sum"] = true; fd["wind_speed_10m_max"] = true;
  fd["sunrise"] = true; fd["sunset"] = true;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body,
                                             DeserializationOption::Filter(filter));
  body = String();                 // free the payload before touching anything else
  if (err) { Serial.printf("FORECAST: JSON %s\n", err.c_str()); return false; }

  JsonVariantConst offset = doc["utc_offset_seconds"];
  s_haveOffset = !offset.isNull();
  s_offset = offset.as<int>();
  s_haveCurrent = false;

  // --- current ---
  JsonObjectConst cur = doc["current"];
  if (!cur.isNull() && !cur["temperature_2m"].isNull()) {
    s_forecastResult.temp   = cur["temperature_2m"].as<float>();
    s_forecastResult.precip = cur["precipitation"] | 0.0f;
    s_forecastResult.code   = cur["weather_code"] | 0;
    s_forecastResult.wind   = cur["wind_speed_10m"] | 0.0f;
    s_forecastResult.windDir = windDirection(cur["wind_direction_10m"]);
    s_forecastResult.curOk = true;
    s_haveCurrent = true;
  }

  // --- hourly ---
  JsonArrayConst ht = doc["hourly"]["time"];
  JsonArrayConst hT = doc["hourly"]["temperature_2m"];
  JsonArrayConst hP = doc["hourly"]["precipitation"];
  JsonArrayConst hC = doc["hourly"]["weather_code"];
  JsonArrayConst hW = doc["hourly"]["wind_speed_10m"];
  JsonArrayConst hDir = doc["hourly"]["wind_direction_10m"];
  s_forecastResult.hourN = 0;
  if (!ht.isNull()) {
    for (size_t i = 0; i < ht.size() && s_forecastResult.hourN < FORECAST_HOURS; i++) {
      s_forecastResult.hours[s_forecastResult.hourN].t      = (time_t)ht[i].as<long long>();
      s_forecastResult.hours[s_forecastResult.hourN].temp   = hT.isNull() ? 0 : hT[i].as<float>();
      s_forecastResult.hours[s_forecastResult.hourN].precip = hP.isNull() ? 0 : hP[i].as<float>();
      s_forecastResult.hours[s_forecastResult.hourN].code   = hC.isNull() ? 0 : hC[i].as<int>();
      s_forecastResult.hours[s_forecastResult.hourN].wind   = hW.isNull() ? 0 : hW[i].as<float>();
      s_forecastResult.hours[s_forecastResult.hourN].windDir = windDirection(hDir[i]);
      s_forecastResult.hourN++;
    }
  }

  // --- daily ---
  // Index 0 is TODAY and is kept (0.7.0 - it used to be dropped). The hourly
  // rows only reach six hours out, so on an evening they say nothing about the
  // day as a whole; "today, 19/11, 4 mm" is a different and still useful fact
  // at nine in the evening. The screen labels the first three days by name and
  // the rest by weekday.
  JsonArrayConst dt  = doc["daily"]["time"];
  JsonArrayConst dC  = doc["daily"]["weather_code"];
  JsonArrayConst dMx = doc["daily"]["temperature_2m_max"];
  JsonArrayConst dMn = doc["daily"]["temperature_2m_min"];
  JsonArrayConst dP  = doc["daily"]["precipitation_sum"];
  JsonArrayConst dW  = doc["daily"]["wind_speed_10m_max"];
  JsonArrayConst dSr = doc["daily"]["sunrise"];
  JsonArrayConst dSs = doc["daily"]["sunset"];
  s_forecastResult.dayN = 0;
  if (!dt.isNull()) {
    if (!dSr.isNull() && dSr.size() > 0) s_forecastResult.sunrise = (time_t)dSr[0].as<long long>();
    if (!dSs.isNull() && dSs.size() > 0) s_forecastResult.sunset  = (time_t)dSs[0].as<long long>();
    for (size_t i = 0; i < dt.size() && s_forecastResult.dayN < FORECAST_DAYS; i++) {
      s_forecastResult.days[s_forecastResult.dayN].t      = (time_t)dt[i].as<long long>();
      s_forecastResult.days[s_forecastResult.dayN].code   = dC.isNull()  ? 0 : dC[i].as<int>();
      s_forecastResult.days[s_forecastResult.dayN].tmax   = dMx.isNull() ? 0 : dMx[i].as<float>();
      s_forecastResult.days[s_forecastResult.dayN].tmin   = dMn.isNull() ? 0 : dMn[i].as<float>();
      s_forecastResult.days[s_forecastResult.dayN].precip = dP.isNull()  ? 0 : dP[i].as<float>();
      s_forecastResult.days[s_forecastResult.dayN].wind   = dW.isNull()  ? 0 : dW[i].as<float>();
      s_forecastResult.days[s_forecastResult.dayN].sunrise = dSr.isNull() ? 0 : (time_t)dSr[i].as<long long>();
      s_forecastResult.days[s_forecastResult.dayN].sunset  = dSs.isNull() ? 0 : (time_t)dSs[i].as<long long>();
      s_forecastResult.dayN++;
    }
  }

  s_forecastResult.valid = (s_forecastResult.hourN > 0 || s_forecastResult.dayN > 0);

  return true;
}

static void publishForecast() {
  s_lastTry = millis();
  s_everTried = true;
  if (s_forceNext) return;
  if (!s_fetchOk) {
    Status_Set(ST_FORECAST, "download or parse failed");
    s_health.result(false, FORECAST_RETRY_MS);
    return;
  }
  s_forecast = s_forecastResult;
  ++s_revision;
  if (s_haveOffset) TimeZone_SetOffset(s_offset);
  if (s_haveCurrent) Outside_NoteTemp(s_forecast.temp);
  s_health.result(s_forecast.valid, s_forecast.valid ? FORECAST_PERIOD_MS : FORECAST_RETRY_MS);

  // Does day zero really land on today?
  //
  // The screen labels every daily row by running localtime_r() over the epoch
  // the API sent, and that only gives the right weekday if the epoch really is
  // the instant the LOCAL day began. It should be - that is what timezone=auto
  // means - but it is an assumption about someone else's encoding, and this
  // firmware has been bitten once already by trusting a description of an API
  // instead of the API. So it checks, on the device, where the answer counts.
  //
  // A mismatch is not fatal and nothing is thrown away: the temperatures are
  // still right, only the labels would be off by a day. It goes in the log and
  // on the status page so it cannot pass unnoticed.
  if (s_forecast.dayN > 0 && Outside_TimeValid()) {
    const time_t now = time(nullptr);
    struct tm nowLt, dayLt;
    localtime_r(&now, &nowLt);
    localtime_r(&s_forecast.days[0].t, &dayLt);
    if (nowLt.tm_yday != dayLt.tm_yday) {
      Serial.printf("FORECAST: WARNING, first day is %d/%d, today is %d/%d\n",
                    dayLt.tm_mday, dayLt.tm_mon + 1, nowLt.tm_mday, nowLt.tm_mon + 1);
      Status_Set(ST_FORECAST, "OK, %d h / %d d - dates do not match", s_forecast.hourN, s_forecast.dayN);
      return;
    }
  }

  Serial.printf("Forecast: %d hours, %d days, sunrise/sunset %s\n",
                s_forecast.hourN, s_forecast.dayN, (s_forecast.sunrise && s_forecast.sunset) ? "ok" : "missing");
  Status_Set(ST_FORECAST, "OK, %d h / %d d", s_forecast.hourN, s_forecast.dayN);
}

// -----------------------------------------------------------------------------
//  Air quality
// -----------------------------------------------------------------------------
static bool fetchAirQuality() {
  char url[320];
  snprintf(url, sizeof(url),
    "%s?latitude=%.4f&longitude=%.4f"
    "&current=european_aqi,pm2_5,pm10,alder_pollen,birch_pollen,grass_pollen"
    "&timeformat=unixtime&timezone=UTC",
    AIRQUALITY_URL, s_lat, s_lon);

  String body;
  if (!Net_GetString(url, body, "OVZDUSI")) return false;

  JsonDocument filter;
  JsonObject fc = filter["current"].to<JsonObject>();
  fc["european_aqi"] = true; fc["pm2_5"] = true; fc["pm10"] = true;
  fc["alder_pollen"] = true; fc["birch_pollen"] = true; fc["grass_pollen"] = true;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body,
                                             DeserializationOption::Filter(filter));
  body = String();
  if (err) { Serial.printf("AIR QUALITY: JSON %s\n", err.c_str()); return false; }

  JsonObjectConst cur = doc["current"];
  if (cur.isNull()) return false;

  s_airResult.aqi  = cur["european_aqi"].isNull() ? -1 : cur["european_aqi"].as<int>();
  s_airResult.pm25 = cur["pm2_5"] | 0.0f;
  s_airResult.pm10 = cur["pm10"]  | 0.0f;

  // Pollen is a European-only product and reads zero out of season, so "no
  // data" and "no pollen" have to stay distinguishable: a missing key means we
  // show nothing at all rather than a confident zero.
  s_airResult.pollen = -1;
  s_airResult.pollenWorst = "";
  static constexpr struct { const char* key; const char* name; } P[] = {
    { "alder_pollen", "alder" },
    { "birch_pollen", "birch" },
    { "grass_pollen", "grass" },
  };
  for (auto& p : P) {
    JsonVariantConst v = cur[p.key];
    if (v.isNull()) continue;
    float f = v.as<float>();
    if (f > s_airResult.pollen) {
      s_airResult.pollen = f;
      s_airResult.pollenWorst = p.name;
    }
  }

  s_airResult.valid = (s_airResult.aqi >= 0) || (s_airResult.pm25 > 0) || (s_airResult.pm10 > 0);
  Serial.printf("Air quality: AQI %d, PM2.5 %.1f, pollen %.0f\n", s_airResult.aqi, s_airResult.pm25, s_airResult.pollen);
  return s_airResult.valid;
}

bool  AirQuality_Valid()  { return s_air.valid; }
int   AirQuality_Aqi()    { return s_air.aqi; }
float AirQuality_Pm25()   { return s_air.pm25; }
float AirQuality_PollenMax() { return s_air.pollen; }
const char* AirQuality_PollenWorst() { return s_air.pollenWorst; }

// -----------------------------------------------------------------------------
void Forecast_Tick() {
  if (s_job.busy() || WiFi.status() != WL_CONNECTED) return;
  if (s_forceNext) {
    s_everTried = false;
    s_aqEverTried = false;
    s_forceNext = false;
  }

  const unsigned long now = millis();
  s_lat = Settings_Lat();
  s_lon = Settings_Lon();
  if (!s_everTried || now - s_lastTry >= (s_forecast.valid ? FORECAST_PERIOD_MS : FORECAST_RETRY_MS)) {
    s_forecastResult = s_forecast;
    s_job.submit([] { s_fetchOk = fetchForecast(); }, publishForecast);
    return;
  }

  if (!s_aqEverTried || now - s_aqLastTry >= (s_air.valid ? AQ_PERIOD_MS : AQ_RETRY_MS)) {
    s_airResult = s_air;
    s_job.submit([] { fetchAirQuality(); }, [] {
      if (!s_forceNext) {
        s_air = s_airResult;
        ++s_revision;
      }
      s_aqEverTried = true;
      s_aqLastTry = millis();
    });
  }
}
