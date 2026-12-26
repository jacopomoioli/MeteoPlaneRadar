#include "WebAuth.h"
#include "Settings.h"
#include "Config.h"

bool WebAuth_Admin(WebServer& server, JsonObjectConst body) {
  if (Settings_CheckAdminPassword(body["password"] | "")) return true;
  server.send(403, "application/json", "{\"error\":\"password\"}");
  return false;
}

bool WebAuth_Update(WebServer& server) {
  // The upload callback defers the challenge until the body has been drained.
  return !Settings_HasAdminPassword() ||
         server.authenticate(WEB_ADMIN_USER, Settings_AdminPassword());
}
