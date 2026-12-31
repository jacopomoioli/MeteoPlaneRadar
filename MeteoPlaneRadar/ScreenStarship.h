#pragma once
#include <stddef.h>

void ScreenStarship_Enter();
bool ScreenStarship_Tick();
void ScreenStarship_Draw();
bool ScreenStarship_HandleTap(int x, int y);
// Previous or next page of a flight.
void ScreenStarship_ChangePage(int dir);
void ScreenStarship_PageText(char* out, size_t cap);
// Replay speed, +1 for faster. False when no replay is on.
bool ScreenStarship_ChangeSpeed(int dir);
// A running replay holds the automatic screen cycling.
bool ScreenStarship_Replaying();
