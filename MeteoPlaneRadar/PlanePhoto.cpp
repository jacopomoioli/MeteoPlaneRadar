#include "PlanePhoto.h"
#include "ADSB.h"
#include "NetSink.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <esp32s3/rom/tjpgd.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <time.h>

namespace {

constexpr uint16_t PHOTO_WIDTH = 160;
constexpr uint16_t PHOTO_HEIGHT = 112;
constexpr unsigned EXPANDED_DIAGONAL = 480;
constexpr size_t THUMB_LIMIT = 48 * 1024;
constexpr size_t EXPANDED_LIMIT = 512 * 1024;
constexpr size_t INFO_LIMIT = 1536;
constexpr char TAG[] = "Aircraft photo";
constexpr char SOURCE[] = "https://airport-data.com";
constexpr char THUMB_PREFIX[] = "https://airport-data.com/images/aircraft/thumbnails/";
constexpr char IMAGE_PREFIX[] = "https://image.airport-data.com/aircraft/";

// Public ISRG trust anchors from https://letsencrypt.org/certificates/.
constexpr char PHOTO_CA[] = R"cert(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
)cert";

struct PhotoKey {
  char hex[7];
  char reg[sizeof(Aircraft::reg)];
};

struct CachedPhoto {
  PlanePhoto view = {};
  std::unique_ptr<uint16_t, decltype(&free)> pixels{nullptr, free};
};

enum class PhotoJob : uint8_t { Idle, Thumbnail, Expanded };

PhotoKey s_selection = {};
PhotoKey s_request = {};
CachedPhoto s_thumbnail;
CachedPhoto s_expanded;
char s_originalFile[14] = "";
bool s_expandedAttempted = false;
unsigned long s_requestedAt = 0;
// Each job writes its own buffer. The thumbnail can still be drawn while the
// larger photo is downloading and decoding.
std::atomic<PhotoJob> s_job{PhotoJob::Idle};

bool sameKey(const PhotoKey& a, const PhotoKey& b) {
  return strcmp(a.hex, b.hex) == 0 && strcmp(a.reg, b.reg) == 0;
}

long getBody(const char* url, uint8_t* buf, size_t cap) {
  if (!Net_HeapOk(TAG)) return -1;

  WiFiClientSecure client;
  client.setCACert(PHOTO_CA);
  client.setHandshakeTimeout(5);

  HTTPClient http;
  http.setConnectTimeout(2500);
  http.setTimeout(3000);
  if (!http.begin(client, url) || http.GET() != HTTP_CODE_OK) return -1;

  const int declared = http.getSize();
  if (declared >= 0 && static_cast<size_t>(declared) >= cap) return -1;
  return Net_ReadBody(http, buf, cap, TAG, nullptr, false);
}

bool thumbnailUrl(const char* url) {
  if (!url || strncmp(url, THUMB_PREFIX, sizeof(THUMB_PREFIX) - 1) != 0) return false;
  const char* path = url + sizeof(THUMB_PREFIX) - 1;
  const size_t pathLen = strspn(path, "0123456789/");
  return pathLen > 0 && strcmp(path + pathLen, ".jpg") == 0;
}

struct PhotoDecode {
  const uint8_t* input;
  size_t remaining;
  uint16_t* pixels;
  uint16_t width, height;   // target size, preserving the JPEG's aspect ratio
  unsigned sourceWidth, sourceHeight;
};

UINT readJpeg(JDEC* jpeg, BYTE* dst, UINT count) {
  auto& decode = *static_cast<PhotoDecode*>(jpeg->device);
  if (count > decode.remaining) count = static_cast<UINT>(decode.remaining);
  if (dst) memcpy(dst, decode.input, count);
  decode.input += count;
  decode.remaining -= count;
  return count;
}

UINT storeJpeg(JDEC* jpeg, void* bitmap, JRECT* rect) {
  auto& decode = *static_cast<PhotoDecode*>(jpeg->device);
  const unsigned w = decode.width, h = decode.height;
  const unsigned srcW = decode.sourceWidth, srcH = decode.sourceHeight;
  const unsigned blockW = rect->right - rect->left + 1;
  const auto* rgb = static_cast<const uint8_t*>(bitmap);
  // Only visit destination pixels whose source falls within this JPEG block.
  const unsigned left = (rect->left * w + srcW - 1) / srcW;
  const unsigned top = (rect->top * h + srcH - 1) / srcH;
  const unsigned right = ((rect->right + 1) * w + srcW - 1) / srcW;
  const unsigned bottom = ((rect->bottom + 1) * h + srcH - 1) / srcH;
  for (unsigned y = top; y < bottom; ++y) {
    for (unsigned x = left; x < right; ++x) {
      const unsigned sx = x * srcW / w - rect->left;
      const unsigned sy = y * srcH / h - rect->top;
      const uint8_t* p = rgb + (sy * blockW + sx) * 3;
      decode.pixels[y * w + x] = ((p[0] & 0xF8) << 8) | ((p[1] & 0xFC) << 3) | (p[2] >> 3);
    }
  }
  return 1;
}

bool decodePhoto(const uint8_t* jpegData, size_t size, CachedPhoto& result, bool expanded) {
  alignas(4) uint8_t work[4096];
  JDEC jpeg = {};
  PhotoDecode decode = {jpegData, size, nullptr, 0, 0, 0, 0};
  if (jd_prepare(&jpeg, readJpeg, work, sizeof(work), &decode) != JDR_OK) return false;
  const unsigned inputLimit = expanded ? 4096 : 512;
  if (!jpeg.width || !jpeg.height || jpeg.width > inputLimit || jpeg.height > inputLimit) return false;

  unsigned w, h;
  if (expanded) {
    const float scale = std::min(1.0f, EXPANDED_DIAGONAL / hypotf(jpeg.width, jpeg.height));
    w = std::max(1u, static_cast<unsigned>(jpeg.width * scale));
    h = std::max(1u, static_cast<unsigned>(jpeg.height * scale));
  } else {
    w = std::min<unsigned>(PHOTO_WIDTH, jpeg.width);
    h = std::max(1u, w * jpeg.height / jpeg.width);
    if (h > PHOTO_HEIGHT) {
      h = PHOTO_HEIGHT;
      w = std::max(1u, h * jpeg.width / jpeg.height);
    }
  }
  // Use the ROM decoder's native 1/2, 1/4 or 1/8 scale when it still
  // produces enough pixels for the final fit.
  unsigned shift = 0;
  while (shift < 3 && (jpeg.width >> (shift + 1)) >= w && (jpeg.height >> (shift + 1)) >= h) ++shift;
  result.pixels.reset(static_cast<uint16_t*>(
      heap_caps_malloc(w * h * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
  if (!result.pixels) return false;
  decode.pixels = result.pixels.get();
  decode.sourceWidth = jpeg.width >> shift;
  decode.sourceHeight = jpeg.height >> shift;
  decode.width = w;
  decode.height = h;
  if (jd_decomp(&jpeg, storeJpeg, shift) != JDR_OK) {
    result.pixels.reset();
    return false;
  }

  result.view.pixels = result.pixels.get();
  result.view.width = decode.width;
  result.view.height = decode.height;
  return true;
}

void fetchThumbnail() {
  std::unique_ptr<uint8_t, decltype(&free)> buffer(
      static_cast<uint8_t*>(heap_caps_malloc(THUMB_LIMIT + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)), free);
  if (!buffer) return;

  char query[112];
  snprintf(query, sizeof(query), "%s/api/ac_thumb.json?m=%s&r=%s&n=1",
           SOURCE, s_request.hex, s_request.reg);
  if (getBody(query, buffer.get(), INFO_LIMIT) <= 0) return;

  JsonDocument doc;
  if (deserializeJson(doc, reinterpret_cast<const char*>(buffer.get()))) return;
  const JsonObjectConst item = doc["data"][0];
  const char* image = item["image"].as<const char*>();
  const char* photographer = item["photographer"] | "";
  if (!thumbnailUrl(image) || !*photographer) return;

  const long size = getBody(image, buffer.get(), THUMB_LIMIT + 1);
  if (size <= 0 || !decodePhoto(buffer.get(), size, s_thumbnail, false)) return;
  snprintf(s_thumbnail.view.photographer, sizeof(s_thumbnail.view.photographer), "%s", photographer);

  // The photo page serves the larger copy under the same numeric filename.
  const char* file = strrchr(image, '/') + 1;
  if (strspn(file, "0123456789") == 9) snprintf(s_originalFile, sizeof(s_originalFile), "%s", file);
}

void fetchExpanded() {
  std::unique_ptr<uint8_t, decltype(&free)> buffer(
      static_cast<uint8_t*>(heap_caps_malloc(EXPANDED_LIMIT + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)), free);
  if (!buffer) return;
  char url[sizeof(IMAGE_PREFIX) + sizeof(s_originalFile)];
  snprintf(url, sizeof(url), "%s%s", IMAGE_PREFIX, s_originalFile);
  const long size = getBody(url, buffer.get(), EXPANDED_LIMIT + 1);
  if (size <= 0 || !decodePhoto(buffer.get(), size, s_expanded, true)) return;
  memcpy(s_expanded.view.photographer, s_thumbnail.view.photographer, sizeof(s_expanded.view.photographer));
}

void photoWorker(void*) {
  if (s_job.load(std::memory_order_acquire) == PhotoJob::Expanded) fetchExpanded();
  else fetchThumbnail();
  s_job.store(PhotoJob::Idle, std::memory_order_release);
  vTaskDelete(nullptr);
}

}  // namespace

void PlanePhoto_Select(const Aircraft* aircraft) {
  s_selection = {};
  if (!aircraft || strlen(aircraft->hex) != 6 ||
      strspn(aircraft->hex, "0123456789abcdefABCDEF") != 6) return;
  memcpy(s_selection.hex, aircraft->hex, 6);
  if (strspn(aircraft->reg, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-") ==
      strlen(aircraft->reg)) {
    memcpy(s_selection.reg, aircraft->reg, sizeof(s_selection.reg));
  }
}

void PlanePhoto_Tick() {
  if (!s_selection.hex[0] || s_job.load(std::memory_order_acquire) != PhotoJob::Idle) return;
  const bool same = sameKey(s_selection, s_request);
  const bool haveThumbnail = same && s_thumbnail.view.pixels;
  if (haveThumbnail) {
    // The thumbnail is in, so the high-res copy is the only tier left. Queue
    // it right away instead of waiting for a tap on it - by the time the user
    // opens the fullscreen view the download is usually under way or done.
    if (s_expandedAttempted || !s_originalFile[0]) return;
  } else if (same && millis() - s_requestedAt < 60000UL) {
    return;
  }
  // HTTPS verification needs a valid clock. The app sets it during its normal
  // Internet sync. Leave the request pending until then.
  if (WiFi.status() != WL_CONNECTED || time(nullptr) < 1735689600) return;

  if (haveThumbnail) {
    s_expandedAttempted = true;
  } else {
    s_request = s_selection;
    s_requestedAt = millis();
    s_thumbnail = {};
    s_expanded = {};
    s_originalFile[0] = '\0';
    s_expandedAttempted = false;
  }
  s_job.store(haveThumbnail ? PhotoJob::Expanded : PhotoJob::Thumbnail, std::memory_order_release);
  if (xTaskCreate(photoWorker, "plane-photo", 8192, nullptr, 1, nullptr) != pdPASS)
    s_job.store(PhotoJob::Idle, std::memory_order_release);
}

const PlanePhoto* PlanePhoto_Get() {
  if (s_job.load(std::memory_order_acquire) == PhotoJob::Thumbnail ||
      !sameKey(s_selection, s_request) || !s_thumbnail.view.pixels)
    return nullptr;
  return &s_thumbnail.view;
}

const PlanePhoto* PlanePhoto_GetExpanded() {
  if (s_job.load(std::memory_order_acquire) != PhotoJob::Idle ||
      !sameKey(s_selection, s_request) || !s_expanded.view.pixels)
    return nullptr;
  return &s_expanded.view;
}
