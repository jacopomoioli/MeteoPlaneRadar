#pragma once
#include <stdint.h>

enum class LauncherPanel : uint8_t { None, Screens, Quick };

bool ScreenLauncher_Open();
void ScreenLauncher_Show(LauncherPanel panel);
void ScreenLauncher_Draw(const int* visible, int count, int active);
// True while the screen selector is open and its displayed local HH:MM is stale.
bool ScreenLauncher_Tick();
// A tap may change or close the panel. Returns a screen ID on direct selection.
int ScreenLauncher_Tap(int x, int y);

void ScreenDots_Draw(const int* visible, int count, int active);
// The full top sixth of the 480 px display, independent of dot visibility.
constexpr bool ScreenLauncher_InTopBand(int y) { return y >= 0 && y < 80; }
