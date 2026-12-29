#include "ScreenRegistry.h"
#include "ScreenSchedule.h"
#include "ScreenChatGPT.h"
#include "ScreenClock.h"
#include "ScreenForecast.h"
#include "ScreenISS.h"
#include "ScreenPlanes.h"
#include "ScreenPrinter.h"
#include "ScreenSettings.h"
#include "ScreenStarship.h"
#include "ScreenWeather.h"

static constexpr ScreenDescriptor s_screens[] = {
  {SCREEN_CLOCK_I, "clock", "Clock", ScreenClock_Enter, ScreenClock_Tick,
   ScreenClock_Draw, ScreenClock_HandleTap, nullptr, nullptr},
  {SCREEN_PLANES_I, "planes", "Aircraft", ScreenPlanes_Enter, ScreenPlanes_Tick,
   ScreenPlanes_Draw, ScreenPlanes_HandleTap, ScreenPlanes_ChangeRange, ScreenPlanes_RangeText},
  {SCREEN_ISS_I, "iss", "ISS", ScreenISS_Enter, ScreenISS_Tick,
   ScreenISS_Draw, ScreenISS_HandleTap, nullptr, nullptr},
  {SCREEN_STARSHIP_I, "starship", "Starship", ScreenStarship_Enter, ScreenStarship_Tick,
   ScreenStarship_Draw, ScreenStarship_HandleTap, ScreenStarship_ChangePage, ScreenStarship_PageText},
  {SCREEN_METEO_I, "meteo", "Weather radar", ScreenWeather_Enter, ScreenWeather_Tick,
   ScreenWeather_Draw, ScreenWeather_HandleTap, ScreenWeather_ChangeRange, ScreenWeather_RangeText},
  {SCREEN_FORECAST_I, "forecast", "Forecast", ScreenForecast_Enter, ScreenForecast_Tick,
   ScreenForecast_Draw, ScreenForecast_HandleTap, nullptr, nullptr},
  {SCREEN_CHATGPT_I, "chatgpt", "AI Usage", nullptr, ScreenChatGPT_Tick,
   ScreenChatGPT_Draw, nullptr, nullptr, nullptr},
  {SCREEN_PRINTER_I, "printer", "Printer", nullptr, ScreenPrinter_Tick,
   ScreenPrinter_Draw, nullptr, nullptr, nullptr},
  {SCREEN_SETTINGS_I, "settings", "Settings", ScreenSettings_Enter, ScreenSettings_Tick,
   ScreenSettings_Draw, ScreenSettings_HandleTap, nullptr, nullptr},
};
static_assert(sizeof(s_screens) / sizeof(s_screens[0]) == SCREEN_N, "Screen count");
static_assert(s_screens[SCREEN_N - 1].id == SCREEN_SETTINGS_I,
              "Settings stays at the end of the user-configurable order");
constexpr bool validIds() {
  uint32_t ids = 0;
  for (const auto& screen : s_screens) {
    if (screen.id >= SCREEN_N || (ids & (1u << screen.id))) return false;
    ids |= 1u << screen.id;
  }
  return true;
}
static_assert(validIds(), "Screen IDs must be unique and dense");

const ScreenDescriptor& ScreenAt(uint8_t order) {
  return ScreenDefaultAt(ScreenSchedule_Index(order));
}

const ScreenDescriptor& ScreenDefaultAt(uint8_t order) { return s_screens[order]; }

const ScreenDescriptor* ScreenById(int id) {
  for (const auto& screen : s_screens) {
    if (screen.id == id) return &screen;
  }
  return nullptr;
}
