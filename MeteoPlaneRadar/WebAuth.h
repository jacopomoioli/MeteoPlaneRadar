#pragma once
#include <ArduinoJson.h>
#include <WebServer.h>

// JSON failures send a 403. The update handler issues its own HTTP challenge.
bool WebAuth_Admin(WebServer& server, JsonObjectConst body);
bool WebAuth_Update(WebServer& server);
