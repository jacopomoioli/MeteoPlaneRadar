#pragma once
#include <stdint.h>

enum class LauncherPanel : uint8_t { None, Screens, Quick };

bool ScreenLauncher_Open();
void ScreenLauncher_Show(LauncherPanel panel);
void ScreenLauncher_Draw(const int* visible, int count, int active);
// A tap may change or close the panel. Returns a screen ID on direct selection.
int ScreenLauncher_Tap(int x, int y);

void ScreenDots_Draw(const int* visible, int count, int active);
bool ScreenDots_Hit(int x, int y, int count);
