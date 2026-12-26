#pragma once

// All calls belong on the display task. Network handlers only queue requests.
void ScreenManager_Begin(bool portalActive);
void ScreenManager_Resume();
void ScreenManager_Input();
void ScreenManager_SourceChanged();
void ScreenManager_Tick(bool locating);
bool ScreenManager_AlertActive();
int MPR_CurrentScreen();
