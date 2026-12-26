#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// Validates a partial config or a backup. On failure, error identifies the
// invalid setting. Missing schemaVersion means a legacy backup.
bool Settings_Validate(JsonObjectConst cfg, String& error);

// Describes supported settings by JSON key, with defaults, ranges and restart
// requirements. Passwords and network credentials aren't part of this schema.
void Settings_Describe(JsonObject out);
bool Settings_RequiresRestart(const char* key);
// Move restart-bound fields out of a validated patch before applying live edits.
bool Settings_StageRestart(JsonObject patch, JsonDocument& pending);

constexpr uint8_t SETTINGS_SCHEMA_VERSION = 1;
void Settings_Export(JsonObject out);
