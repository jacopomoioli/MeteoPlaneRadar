#include "Buzzer.h"
#include "TCA9554.h"
#include <Arduino.h>

namespace {
// Alternating on/off times from tmp/buzzer/sounds.py. EXIO8 only gates the
// buzzer, so the preview's pitch changes cannot be reproduced.
constexpr uint16_t RESET[] = {90, 20, 90, 20, 140};
constexpr uint16_t EMPTY[] = {90, 20, 90, 20, 160};
constexpr uint16_t SQUAWK[] = {45, 15, 45, 15, 45, 15, 45, 15, 45};
constexpr uint16_t TEST[] = {1000};

struct Pattern {
  const uint16_t* times;
  uint8_t count;
};
constexpr Pattern PATTERNS[] = {{RESET, 5}, {EMPTY, 5}, {SQUAWK, 9}, {TEST, 1}};
constexpr BuzzerSound PRIORITY[] = {BuzzerSound::Squawk, BuzzerSound::QuotaReset,
                                   BuzzerSound::QuotaEmpty, BuzzerSound::Test};
constexpr uint8_t soundMask(BuzzerSound sound) { return 1u << static_cast<unsigned>(sound); }

uint8_t pending;
Pattern playing{};
uint8_t step;
unsigned long started;
bool needsOff;
}

void Buzzer_Request(BuzzerSound sound) {
  pending |= soundMask(sound);
}

void Buzzer_Tick(bool updating) {
  if (updating) {
    pending = 0;
    playing = {};
  }
  if (!playing.count && needsOff) {
    needsOff = !TCA9554_SetPin(EXIO_BUZZER, false);
    if (needsOff) return;
  }
  if (updating) return;

  if (playing.count) {
    if (millis() - started < playing.times[step]) return;
    if (++step == playing.count) {
      playing = {};
      needsOff = !TCA9554_SetPin(EXIO_BUZZER, false);
      return;
    }
  } else {
    for (BuzzerSound sound : PRIORITY) {
      if (!(pending & soundMask(sound))) continue;
      pending &= ~soundMask(sound);
      playing = PATTERNS[static_cast<unsigned>(sound)];
      step = 0;
      break;
    }
    if (!playing.count) return;
  }

  const bool on = step % 2 == 0;
  // Even a failed high write may have reached the expander; retry silence.
  const bool written = TCA9554_SetPin(EXIO_BUZZER, on);
  needsOff = on || !written;
  if (!written) playing = {};
  started = millis();
}
