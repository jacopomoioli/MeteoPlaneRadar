#pragma once
#include <ArduinoJson.h>
#include <Arduino.h>
class Preferences;

// Order is a position in the launcher. IDs in the API and in NVS stay fixed.
uint8_t ScreenSchedule_Index(uint8_t order);
uint16_t ScreenSchedule_Seconds(uint8_t id, uint16_t globalSeconds);
void ScreenSchedule_Load(Preferences& prefs);
void ScreenSchedule_Reset();
void ScreenSchedule_ToJson(JsonObject out);
void ScreenSchedule_Describe(JsonObject out);
bool ScreenSchedule_Validate(JsonObjectConst cfg, String& error);
bool ScreenSchedule_Apply(JsonObjectConst cfg);
