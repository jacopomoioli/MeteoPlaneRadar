#pragma once
#include "WiFiClientSecure.h"
constexpr int HTTP_CODE_OK = 200;
class HTTPClient {
 public:
  void setConnectTimeout(int) {}
  void setTimeout(int) {}
  void setReuse(bool) {}
  bool begin(WiFiClientSecure&, const char*) { return true; }
  void setUserAgent(const char*) {}
  void addHeader(const char*, const char*) {}
  int GET() { return HTTP_CODE_OK; }
  void end() {}
};
