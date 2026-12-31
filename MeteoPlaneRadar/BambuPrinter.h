#pragma once
// Live connection to a Bambu Lab printer on the local network: MQTT over TLS
// on port 8883, signed in with the access code shown on the printer. It only
// reads status; the one message it sends asks for a complete report.
#include <stddef.h>
#include <stdint.h>
#include "BambuReport.h"

enum class PrinterLink : uint8_t {
  Off,            // screen disabled
  NotConfigured,  // address or access code missing
  Connecting,
  Online,
  Unreachable,    // no answer at that address, or the connection was lost
  Rejected,       // the printer refused the access code
};

struct PrinterStatus {
  PrinterLink link = PrinterLink::Off;
  bool haveReport = false;
  PrinterReport report;
  unsigned long remainingAt = 0;   // millis() when remainingMin last changed
};

// Call from the UI task: picks up changed settings and starts the client.
void BambuPrinter_Tick();
// Changes whenever BambuPrinter_Get() would return something new.
uint32_t BambuPrinter_Version();
void BambuPrinter_Get(PrinterStatus& out);
// Online and running, preparing or paused with a job.
bool BambuPrinter_Active();
void BambuPrinter_StatusText(char* out, size_t cap);
