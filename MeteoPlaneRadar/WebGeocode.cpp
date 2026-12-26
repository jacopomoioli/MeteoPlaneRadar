#include "WebGeocode.h"
#include "Config.h"
#include <ArduinoJson.h>
#include "Net.h"
#include "FeedJobs.h"
#include <lwip/sockets.h>
#include <errno.h>

static FeedJob s_geocodeJob;
static NetworkClient s_geocodeClient;
static char s_geocodeUrl[220];
static String s_geocodeBody, s_geocodeResponse;
static bool s_geocodeOk;
static size_t s_geocodeOffset;
static unsigned long s_geocodeSentAt;

static bool fetchGeocode() {
  s_geocodeBody = "";
  String body;
  if (!Net_GetString(s_geocodeUrl, body, "GEOKOD")) return false;

  JsonDocument filter;
  JsonObject f = filter["results"].add<JsonObject>();
  f["name"] = true; f["latitude"] = true; f["longitude"] = true; f["country"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
    return false;
  }

  JsonDocument out;
  JsonArray arr = out.to<JsonArray>();
  for (JsonObjectConst r : doc["results"].as<JsonArrayConst>()) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = r["name"];
    o["country"] = r["country"];
    o["lat"] = r["latitude"];
    o["lon"] = r["longitude"];
  }
  return serializeJson(out, s_geocodeBody) > 0;
}

static void publishGeocode() {
  if (s_geocodeClient.fd() < 0) { s_geocodeBody = String(); return; }
  const char* body = s_geocodeOk ? s_geocodeBody.c_str() : "[]";
  char header[144];
  snprintf(header, sizeof(header),
           "HTTP/1.1 %s\r\nContent-Type: application/json\r\n"
           "Content-Length: %u\r\nConnection: close\r\n\r\n",
           s_geocodeOk ? "200 OK" : "502 Bad Gateway", (unsigned)strlen(body));
  s_geocodeResponse = header;
  s_geocodeResponse += body;
  s_geocodeBody = String();
  s_geocodeOffset = 0;
  s_geocodeSentAt = millis();
}

void WebGeocode_Tick() {
  const int fd = s_geocodeClient.fd();
  if (fd < 0 || !s_geocodeResponse.length()) return;
  const int written = ::send(fd, s_geocodeResponse.c_str() + s_geocodeOffset,
                             s_geocodeResponse.length() - s_geocodeOffset, MSG_DONTWAIT);
  if (written > 0) {
    s_geocodeOffset += written;
    s_geocodeSentAt = millis();
    if (s_geocodeOffset < s_geocodeResponse.length()) return;
  } else if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) &&
             millis() - s_geocodeSentAt < 3000) {
    return;
  }
  s_geocodeClient.stop();
  s_geocodeResponse = String();
}

// Town name -> coordinates, so nobody has to look up their latitude by hand.
// Proxied through the device because the page is served from the device and a
// browser would refuse the cross-origin call.
void WebGeocode_Request(WebServer& s_srv) {
  String q = s_srv.arg("q");
  if (q.length() == 0) { s_srv.send(400, "application/json", "[]"); return; }

  if (s_geocodeJob.busy() || s_geocodeClient.fd() >= 0) {
    s_srv.send(503, "application/json", "[]");
    return;
  }
  String enc;
  for (size_t i = 0; i < q.length(); i++) {
    char ch = q[i];
    if (isalnum((unsigned char)ch)) enc += ch;
    else { char b[4]; snprintf(b, sizeof(b), "%%%02X", (unsigned char)ch); enc += b; }
  }

  snprintf(s_geocodeUrl, sizeof(s_geocodeUrl), "%s?name=%s&count=8&language=en&format=json",
           GEOCODE_URL, enc.c_str());

  if (!s_geocodeJob.submit([] { s_geocodeOk = fetchGeocode(); }, publishGeocode)) {
    s_srv.send(503, "application/json", "[]");
    return;
  }
  // Retain the socket while WebServer goes back to servicing other clients.
  s_geocodeClient = s_srv.client();
}
