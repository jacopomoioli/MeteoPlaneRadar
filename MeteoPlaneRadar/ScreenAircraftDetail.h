#pragma once
#include <Arduino.h>

struct Aircraft;

constexpr int DETAIL_PW = 332;
constexpr int DETAIL_PH = 294;

const char* ScreenAircraftDetail_SelectedHex();
const Aircraft* ScreenAircraftDetail_Selected();
bool ScreenAircraftDetail_Open();
bool ScreenAircraftDetail_PhotoExpanded();
bool ScreenAircraftDetail_Following();
bool ScreenAircraftDetail_Missing();
bool ScreenAircraftDetail_IsWatched(const Aircraft& aircraft);

void ScreenAircraftDetail_Select(const char* hex, bool follow = false);
void ScreenAircraftDetail_Close(const char* reason);
void ScreenAircraftDetail_PollSucceeded();
bool ScreenAircraftDetail_Tick();

bool ScreenAircraftDetail_HandleTap(int x, int y);
bool ScreenAircraftDetail_DrawExpanded();
void ScreenAircraftDetail_Draw(uint16_t iconColor, uint16_t topBearing,
                               bool alert, bool alertWindow);
