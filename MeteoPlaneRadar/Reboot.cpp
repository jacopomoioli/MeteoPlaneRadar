#include "Reboot.h"
#include <Arduino.h>
#include "esp_attr.h"
#include "esp_system.h"

static constexpr uint32_t REBOOT_MAGIC = 0x4D505200U;
static RTC_NOINIT_ATTR uint32_t s_rebootNote;

void Reboot_Now(RebootReason reason) {
  s_rebootNote = REBOOT_MAGIC | static_cast<uint8_t>(reason);
  ESP.restart();
}

static const char* readRebootNote() {
  const uint32_t note = s_rebootNote;
  s_rebootNote = 0;
  if (esp_reset_reason() != ESP_RST_SW || (note & 0xFFFFFF00U) != REBOOT_MAGIC) return nullptr;

  switch (static_cast<RebootReason>(note & 0xFF)) {
    case RebootReason::Requested:             return "restart requested";
    case RebootReason::Settings:              return "settings applied";
    case RebootReason::FirmwareUpdate:        return "firmware updated";
    case RebootReason::FactoryReset:          return "factory reset";
    case RebootReason::DisplayInitialization: return "display initialization failed";
    case RebootReason::DisplayRecovery:       return "display recovery failed";
    case RebootReason::AccessPointIdle:       return "Wi-Fi access point idle";
  }
  return nullptr;
}

const char* Reboot_LastRequestedReason() {
  static const char* const reason = readRebootNote();
  return reason;
}
