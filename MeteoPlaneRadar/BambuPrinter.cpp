#include "BambuPrinter.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <atomic>
#include <memory>
#include <string.h>
#include "Config.h"
#include "NetSink.h"
#include "Settings.h"
#include "WebConfig.h"

namespace {

constexpr uint16_t PORT = 8883;
constexpr size_t MAX_PACKET = 64 * 1024;       // a full report is 10-20 kB
constexpr uint32_t PACKET_LIMIT = 1024 * 1024; // beyond this the stream is corrupt
constexpr uint16_t KEEPALIVE_S = 60;
constexpr unsigned long PING_MS = 25000;
constexpr unsigned long SILENCE_MS = 75000;
constexpr unsigned long FIRST_REPORT_MS = 20000;
constexpr unsigned long READ_MS = 8000;
constexpr unsigned long RETRY_MIN_MS = 5000;
constexpr unsigned long RETRY_MAX_MS = 60000;

struct Target {
  char host[PRINTER_HOST_MAX + 1] = "";
  char code[PRINTER_CODE_MAX + 1] = "";
  bool enabled = false;
  bool ready() const { return enabled && *host && *code; }
};

SemaphoreHandle_t lock;
TaskHandle_t worker;
Target target;                          // guarded by lock
PrinterStatus status;                   // guarded by lock
std::atomic<uint32_t> targetVersion{0};
std::atomic<uint32_t> statusVersion{0};

class Guard {
 public:
  Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }
};

// Results of a session for settings that have since changed are dropped.
void setLink(PrinterLink link, uint32_t version) {
  Guard guard;
  if (status.link == link || version != targetVersion.load()) return;
  status.link = link;
  statusVersion++;
}

// --- Minimal MQTT 3.1.1 client, QoS 0 ---------------------------------------
class Packet {
 public:
  explicit Packet(uint8_t type) : type_(type) {}
  void byte(uint8_t v) { if (n_ < sizeof(body_)) body_[n_++] = v; else overflow_ = true; }
  void word(uint16_t v) { byte(v >> 8); byte(v & 0xFF); }
  void raw(const char* s) { while (*s) byte(*s++); }
  void text(const char* s) { word(strlen(s)); raw(s); }

  bool send(WiFiClientSecure& client) {
    if (overflow_) return false;
    uint8_t out[sizeof(body_) + 3];
    size_t n = 0;
    out[n++] = type_;
    size_t left = n_;
    do {
      uint8_t digit = left & 0x7F;
      left >>= 7;
      out[n++] = left ? digit | 0x80 : digit;
    } while (left);
    memcpy(out + n, body_, n_);
    n += n_;
    return client.write(out, n) == n;
  }

 private:
  uint8_t type_;
  uint8_t body_[256];
  size_t n_ = 0;
  bool overflow_ = false;
};

struct Session {
  WiFiClientSecure client;
  const uint32_t version;
  char* buffer;
  size_t length = 0;

  Session(uint32_t v, char* b) : version(v), buffer(b) {}

  bool wanted() const {
    return version == targetVersion.load() && WiFi.status() == WL_CONNECTED && !WebConfig_UpdateBusy();
  }

  // dst == nullptr discards the bytes.
  bool read(char* dst, size_t count) {
    unsigned long last = millis();
    uint8_t scratch[128];
    while (count) {
      const int waiting = client.available();
      if (waiting > 0) {
        uint8_t* to = dst ? reinterpret_cast<uint8_t*>(dst) : scratch;
        const size_t want = dst ? count : min(count, sizeof(scratch));
        const int got = client.read(to, want);
        if (got <= 0) return false;
        if (dst) dst += got;
        count -= got;
        last = millis();
        continue;
      }
      if (waiting < 0 || !client.connected() || !wanted() || millis() - last > READ_MS) return false;
      vTaskDelay(pdMS_TO_TICKS(10));
    }
    return true;
  }

  // Returns the fixed header byte, or 0 on failure. An oversized packet is
  // skipped and returned with length 0.
  uint8_t readPacket() {
    uint8_t type, digit;
    if (!read(reinterpret_cast<char*>(&type), 1)) return 0;
    uint32_t size = 0;
    int shift = 0;
    do {
      if (shift > 21 || !read(reinterpret_cast<char*>(&digit), 1)) return 0;
      size |= uint32_t(digit & 0x7F) << shift;
      shift += 7;
    } while (digit & 0x80);
    if (size > PACKET_LIMIT) return 0;
    const bool fits = size < MAX_PACKET;
    if (!read(fits ? buffer : nullptr, size)) return 0;
    length = fits ? size : 0;
    buffer[length] = '\0';
    return type;
  }

  // The printer's certificate is issued to its serial number, which the topic
  // names need. Saves the user from looking it up and typing it in.
  bool serialNumber(char* out, size_t cap) {
    const mbedtls_x509_crt* cert = client.getPeerCertificate();
    if (!cert) return false;
    char subject[160];
    if (mbedtls_x509_dn_gets(subject, sizeof(subject), &cert->subject) <= 0) return false;
    const char* cn = strstr(subject, "CN=");
    if (!cn) return false;
    cn += 3;
    size_t n = 0;
    while (isalnum(static_cast<unsigned char>(cn[n])) && n + 1 < cap) { out[n] = cn[n]; ++n; }
    out[n] = '\0';
    return n >= 8;
  }
};

void publishReport(const PrinterReport& report, uint32_t version) {
  Guard guard;
  if (version != targetVersion.load()) return;
  if (!status.haveReport || status.report.remainingMin != report.remainingMin) status.remainingAt = millis();
  status.report = report;
  status.haveReport = true;
  status.link = PrinterLink::Online;
  statusVersion++;
}

PrinterLink runSession(const Target& to, uint32_t version, char* buffer) {
  if (!Net_HeapOk("PRINTER")) {
    // Another download is using the memory for a moment; not the printer's fault.
    vTaskDelay(pdMS_TO_TICKS(2000));
    return PrinterLink::Connecting;
  }
  // Off the task stack, which the TLS handshake needs.
  std::unique_ptr<Session> session(new (std::nothrow) Session(version, buffer));
  std::unique_ptr<PrinterReport> report(new (std::nothrow) PrinterReport);
  if (!session || !report) return PrinterLink::Unreachable;

  WiFiClientSecure& client = session->client;
  // Printers use a certificate from Bambu Lab's private CA.
  client.setInsecure();
  client.setHandshakeTimeout(NET_TLS_HANDSHAKE_S);
  if (!client.connect(to.host, PORT, 6000)) return PrinterLink::Unreachable;

  char serial[32];
  if (!session->serialNumber(serial, sizeof(serial))) {
    Serial.println("PRINTER: no serial number in the certificate");
    return PrinterLink::Unreachable;
  }

  char id[24];
  snprintf(id, sizeof(id), "mpr-%08lx", static_cast<unsigned long>(ESP.getEfuseMac() >> 16));
  Packet hello(0x10);
  hello.text("MQTT");
  hello.byte(4);
  hello.byte(0xC2);                     // user name, password, clean session
  hello.word(KEEPALIVE_S);
  hello.text(id);
  hello.text("bblp");
  hello.text(to.code);
  if (!hello.send(client)) return PrinterLink::Unreachable;
  if (session->readPacket() != 0x20 || session->length != 2) return PrinterLink::Unreachable;
  if (buffer[1] != 0) {
    Serial.printf("PRINTER: sign-in refused (%d)\n", buffer[1]);
    return buffer[1] == 4 || buffer[1] == 5 ? PrinterLink::Rejected : PrinterLink::Unreachable;
  }

  char topic[64];
  snprintf(topic, sizeof(topic), "device/%s/report", serial);
  Packet subscribe(0x82);
  subscribe.word(1);
  subscribe.text(topic);
  subscribe.byte(0);
  snprintf(topic, sizeof(topic), "device/%s/request", serial);
  Packet request(0x30);
  request.text(topic);
  request.raw("{\"pushing\":{\"sequence_id\":\"0\",\"command\":\"pushall\",\"version\":1,\"push_target\":1}}");
  if (!subscribe.send(client) || !request.send(client)) return PrinterLink::Unreachable;

  const unsigned long started = millis();
  unsigned long lastPacket = started, lastPing = started;
  bool any = false;
  while (session->wanted()) {
    const unsigned long now = millis();
    if (now - lastPacket > SILENCE_MS || (!any && now - started > FIRST_REPORT_MS)) return PrinterLink::Unreachable;
    if (now - lastPing > PING_MS) {
      lastPing = now;
      Packet ping(0xC0);
      if (!ping.send(client)) return PrinterLink::Unreachable;
    }
    const int waiting = client.available();
    if (waiting < 0 || (waiting == 0 && !client.connected())) return PrinterLink::Unreachable;
    if (waiting == 0) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    const uint8_t type = session->readPacket();
    if (!type) return PrinterLink::Unreachable;
    lastPacket = millis();
    if ((type & 0xF0) != 0x30 || session->length < 2) continue;
    const size_t offset = 2 + (uint8_t(buffer[0]) << 8 | uint8_t(buffer[1])) + (type & 0x06 ? 2 : 0);
    if (offset >= session->length) continue;
    if (BambuReport_Merge(*report, buffer + offset, session->length - offset)) {
      if (!any) Serial.printf("PRINTER: connected, heap %u B\n", (unsigned)ESP.getFreeHeap());
      any = true;
      publishReport(*report, version);
    }
  }
  return PrinterLink::Connecting;
}

void run(void*) {
  char* buffer = nullptr;
  uint32_t seen = 0;
  unsigned long retry = RETRY_MIN_MS;
  for (;;) {
    Target to;
    const uint32_t version = targetVersion.load();
    { Guard guard; to = target; }
    if (version != seen) {
      seen = version;
      retry = RETRY_MIN_MS;
    }
    if (!to.ready() || WebConfig_UpdateBusy()) { vTaskDelay(pdMS_TO_TICKS(500)); continue; }
    if (WiFi.status() != WL_CONNECTED) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    if (!buffer) buffer = static_cast<char*>(heap_caps_malloc(MAX_PACKET, MALLOC_CAP_SPIRAM));
    if (!buffer) { vTaskDelay(pdMS_TO_TICKS(5000)); continue; }

    const unsigned long started = millis();
    const PrinterLink result = runSession(to, version, buffer);
    if (version != targetVersion.load()) continue;   // new settings: start over at once
    setLink(result, version);
    if (result == PrinterLink::Connecting) continue; // Wi-Fi or update, handled above
    if (millis() - started > RETRY_MAX_MS) retry = RETRY_MIN_MS;   // it had been working
    if (result == PrinterLink::Rejected) retry = RETRY_MAX_MS;
    const unsigned long since = millis();
    while (millis() - since < retry && version == targetVersion.load()) vTaskDelay(pdMS_TO_TICKS(200));
    retry = min(retry * 2, RETRY_MAX_MS);
  }
}

}  // namespace

void BambuPrinter_Tick() {
  static bool failed = false;
  if (failed) return;
  if (!lock) {
    lock = xSemaphoreCreateMutex();
    if (!lock) { failed = true; return; }
  }
  const bool enabled = Settings_ScreenEnabled(SCREEN_PRINTER_I);
  const char* host = Settings_PrinterHost();
  const char* code = Settings_PrinterCode();
  // Only this task writes the target, so comparing needs no lock.
  if (enabled != target.enabled || strcmp(host, target.host) || strcmp(code, target.code)) {
    Guard guard;
    target.enabled = enabled;
    strlcpy(target.host, host, sizeof(target.host));
    strlcpy(target.code, code, sizeof(target.code));
    status = {};
    status.link = !enabled ? PrinterLink::Off : target.ready() ? PrinterLink::Connecting : PrinterLink::NotConfigured;
    targetVersion++;
    statusVersion++;
  }
  if (!worker && target.ready() && xTaskCreate(run, "printer", 9216, nullptr, 1, &worker) != pdPASS) {
    worker = nullptr;
    failed = true;
    Serial.println("PRINTER: could not start task");
  }
}

uint32_t BambuPrinter_Version() { return statusVersion.load(); }

void BambuPrinter_Get(PrinterStatus& out) {
  if (!lock) { out = {}; return; }
  Guard guard;
  out = status;
}

bool BambuPrinter_Active() {
  if (!lock) return false;
  Guard guard;
  return status.link == PrinterLink::Online && status.haveReport &&
         BambuReport_HasActivity(status.report);
}

void BambuPrinter_StatusText(char* out, size_t cap) {
  PrinterLink link = PrinterLink::Off;
  if (lock) { Guard guard; link = status.link; }
  const char* text = "-";
  switch (link) {
    case PrinterLink::Off: break;
    case PrinterLink::NotConfigured: text = "Set the address and access code"; break;
    case PrinterLink::Connecting: text = "Connecting"; break;
    case PrinterLink::Online: text = "OK"; break;
    case PrinterLink::Unreachable: text = "Unreachable"; break;
    case PrinterLink::Rejected: text = "Access code rejected"; break;
  }
  strlcpy(out, text, cap);
}
