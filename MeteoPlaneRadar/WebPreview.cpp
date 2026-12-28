// =============================================================================
//  MeteoPlaneRadar
//  Live display snapshots and non-blocking transfer.
//
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
// =============================================================================
#include "WebPreview.h"
#include "WebConfig.h"
#include "Gestures.h"
#include "Display_ST7701.h"
#include "Config.h"
#include "NightMode.h"
#include <esp_heap_caps.h>
#include <lwip/sockets.h>
#include <errno.h>
#include <stdlib.h>

// A second browser or a screenshot must never truncate a frame in flight.
// Allocate on demand, with an upper bound of two full-size PSRAM buffers.
struct PreviewStream {
  NetworkClient client;
  uint16_t* frame = nullptr;
  size_t bytes = 0;
  size_t offset = 0;
  uint32_t progressAt = 0;

  void release() {
    heap_caps_free(frame);
    frame = nullptr;
    bytes = 0;
  }
};
static PreviewStream streams[2];

// Average each block in RGB565 to preserve thin lines and small text.
template<int Factor>
static void downsamplePreview(const uint16_t* frame, uint16_t* out) {
  constexpr int ow = LCD_WIDTH / Factor, oh = LCD_HEIGHT / Factor;
  constexpr unsigned samples = Factor * Factor;
  for (int oy = 0; oy < oh; ++oy) {
    for (int ox = 0; ox < ow; ++ox) {
      unsigned red = 0, green = 0, blue = 0;
      for (int dy = 0; dy < Factor; ++dy) {
        const uint16_t* row = frame + (size_t)(oy * Factor + dy) * LCD_WIDTH;
        for (int dx = 0; dx < Factor; ++dx) {
          const uint16_t p = row[ox * Factor + dx];
          red += p >> 11;
          green += (p >> 5) & 63;
          blue += p & 31;
        }
      }
      *out++ = (((red + samples / 2) / samples) << 11) |
               (((green + samples / 2) / samples) << 5) |
                ((blue + samples / 2) / samples);
    }
  }
}

void WebPreview_Send(WebServer& s_srv) {
  s_srv.sendHeader("Cache-Control", "no-store");
  const uint16_t* frame = LCD_DisplayedFrame();
  if (WebConfig_UpdateBusy() || !frame) {
    s_srv.send(503, "text/plain", "Preview unavailable");
    return;
  }
  // Wait for the loop that handled the gesture to finish drawing.
  if (s_srv.hasArg("touch") && Gestures_RemotePending(strtoul(s_srv.arg("touch").c_str(), nullptr, 10))) {
    s_srv.send(202);
    return;
  }
  if (NightMode_ScreenOff()) {
    s_srv.send(204);
    return;
  }

  const int f = s_srv.arg("f").toInt();
  const int factor = f == 1 || f == 2 || f == 4 ? f : 2;
  const size_t bytes = (size_t)(LCD_WIDTH / factor) * (LCD_HEIGHT / factor) * sizeof(uint16_t);
  PreviewStream* slot = nullptr;
  for (auto& stream : streams) {
    if (stream.client.fd() >= 0) continue;
    slot = &stream;
    if (stream.bytes == bytes) break;
  }
  if (!slot) {
    s_srv.sendHeader("Retry-After", "1");
    s_srv.send(429, "text/plain", "Preview busy");
    return;
  }
  if (bytes != slot->bytes) {
    slot->release();
    slot->frame = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (slot->frame) slot->bytes = bytes;
  }
  if (!slot->frame) {
    s_srv.send(503, "text/plain", "Preview unavailable");
    return;
  }

  // Capture on the drawing loop so it cannot swap buffers halfway through.
  if (factor == 1) memcpy(slot->frame, frame, bytes);
  else if (factor == 4) downsamplePreview<4>(frame, slot->frame);
  else downsamplePreview<2>(frame, slot->frame);

  // Keep the shared socket alive after WebServer releases its copy. Send the
  // snapshot a chunk at a time from the loop, using nonblocking socket writes.
  s_srv.setContentLength(bytes);
  s_srv.send(200, "application/octet-stream");
  slot->client = s_srv.client();
  slot->offset = 0;
  slot->progressAt = millis();
}

static void pump(PreviewStream& stream) {
  const int fd = stream.client.fd();
  const uint32_t idle = millis() - stream.progressAt;
  if (fd < 0) {
    if (stream.frame && idle >= 15000) stream.release();
    return;
  }
  if (WebConfig_UpdateBusy() || idle >= 5000) {
    stream.client.stop();
    return;
  }
  const auto* bytes = reinterpret_cast<const uint8_t*>(stream.frame);
  const size_t count = min(stream.bytes - stream.offset, size_t{8192});
  const int written = ::send(fd, bytes + stream.offset, count, MSG_DONTWAIT);
  if (written > 0) {
    stream.offset += written;
    stream.progressAt = millis();
    if (stream.offset == stream.bytes) stream.client.stop();
  } else if (written == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR &&
                              errno != ENOBUFS && errno != ENOMEM)) {
    stream.client.stop();
  }
}

void WebPreview_Tick() {
  for (auto& stream : streams) pump(stream);
}
