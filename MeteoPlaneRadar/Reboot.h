#pragma once
#include <stdint.h>

enum class RebootReason : uint8_t {
  Requested = 1,
  Settings,
  FirmwareUpdate,
  FactoryReset,
  DisplayInitialization,
  DisplayRecovery,
  AccessPointIdle,
};

void Reboot_Now(RebootReason reason);

// The firmware's reason for this boot, when a tagged software restart caused it.
const char* Reboot_LastRequestedReason();
