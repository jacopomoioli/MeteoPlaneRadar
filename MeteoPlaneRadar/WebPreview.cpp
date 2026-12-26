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

// The snapshot buffer is sized to the most recently requested resolution.
static NetworkClient s_previewClient;
static uint16_t* s_previewFrame = nullptr;
static size_t s_previewBytes = 0;
static size_t s_previewOffset = 0;
static uint32_t s_previewProgressAt = 0;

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

  // Stop the previous stream before changing or overwriting its buffer.
  if (s_previewClient.fd() >= 0) s_previewClient.stop();

  const int f = s_srv.arg("f").toInt();
  const int factor = f == 1 || f == 2 || f == 4 ? f : 2;
  const size_t bytes = (size_t)(LCD_WIDTH / factor) * (LCD_HEIGHT / factor) * sizeof(uint16_t);
  if (bytes != s_previewBytes) {
    // The old pixels will be discarded, so release them before allocating.
    heap_caps_free(s_previewFrame);
    s_previewFrame = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_previewBytes = s_previewFrame ? bytes : 0;
  }
  if (!s_previewFrame) {
    s_srv.send(503, "text/plain", "Preview unavailable");
    return;
  }

  // Capture on the drawing loop so it cannot swap buffers halfway through.
  if (factor == 1) memcpy(s_previewFrame, frame, bytes);
  else if (factor == 4) downsamplePreview<4>(frame, s_previewFrame);
  else downsamplePreview<2>(frame, s_previewFrame);

  // Keep the shared socket alive after WebServer releases its copy. Send the
  // snapshot a chunk at a time from the loop, using nonblocking socket writes.
  s_srv.setContentLength(s_previewBytes);
  s_srv.send(200, "application/octet-stream");
  s_previewClient = s_srv.client();
  s_previewOffset = 0;
  s_previewProgressAt = millis();
}

void WebPreview_Tick() {
  const int fd = s_previewClient.fd();
  if (fd < 0) return;
  if (WebConfig_UpdateBusy() || millis() - s_previewProgressAt >= 3000) {
    s_previewClient.stop();
    return;
  }
  const auto* bytes = reinterpret_cast<const uint8_t*>(s_previewFrame);
  const size_t count = min(s_previewBytes - s_previewOffset, size_t{8192});
  const int written = ::send(fd, bytes + s_previewOffset, count, MSG_DONTWAIT);
  if (written > 0) {
    s_previewOffset += written;
    s_previewProgressAt = millis();
    if (s_previewOffset == s_previewBytes) s_previewClient.stop();
  } else if (written == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
    s_previewClient.stop();
  }
}
