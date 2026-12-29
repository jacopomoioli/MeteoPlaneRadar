#pragma once
constexpr int WL_CONNECTED = 1;
struct TestWiFi {
  bool online = true;
  int status() const { return online ? WL_CONNECTED : 0; }
};
inline TestWiFi WiFi;
