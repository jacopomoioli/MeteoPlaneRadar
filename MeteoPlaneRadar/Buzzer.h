#pragma once

enum class BuzzerSound { QuotaReset, QuotaEmpty, Squawk, Test };

// Called from the main loop, including feed publication callbacks.
void Buzzer_Request(BuzzerSound sound);
void Buzzer_Tick(bool updating);
