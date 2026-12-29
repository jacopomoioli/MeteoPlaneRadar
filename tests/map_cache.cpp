#include "MapCache.h"
#include <esp_partition.h>
#include <cassert>
#include <cstring>
#include <vector>
#include <zlib.h>

static std::vector<uint8_t> flash(0x3e0000, 0xff);
static esp_partition_t partition{flash.size(), false};
static int writesLeft = -1;
static size_t failWriteOffset = flash.size();

// Exact layout written by the previous firmware.
struct DarkHeader {
  double lat, lon;
  int32_t rangeKm, bearing;
  uint32_t savedAt, crc;
};
static_assert(sizeof(DarkHeader) == 32 && offsetof(DarkHeader, crc) == 28);
constexpr size_t SECTOR_BYTES = 4096;
constexpr size_t SLOT_BYTES = 113 * SECTOR_BYTES;
constexpr uint32_t MARKER[] = {0x4843504d, 1};

const esp_partition_t* esp_partition_find_first(int, int, const char* name) {
  assert(!strcmp(name, "spiffs"));
  return &partition;
}

int esp_partition_read(const esp_partition_t*, size_t start, void* dest, size_t size) {
  assert(start + size <= flash.size());
  memcpy(dest, flash.data() + start, size);
  return ESP_OK;
}

int esp_partition_write(const esp_partition_t*, size_t start, const void* src, size_t size) {
  if (!writesLeft || start == failWriteOffset) return -1;
  if (writesLeft > 0) --writesLeft;
  assert(start + size <= flash.size());
  for (size_t i = 0; i < size; ++i)
    flash[start + i] &= static_cast<const uint8_t*>(src)[i];
  return ESP_OK;
}

int esp_partition_erase_range(const esp_partition_t*, size_t start, size_t size) {
  assert(start % 4096 == 0 && size % 4096 == 0 && start + size <= flash.size());
  memset(flash.data() + start, 0xff, size);
  return ESP_OK;
}

int main() {
  constexpr int ranges[] = {10, 25, 50, 100};
  std::vector<uint16_t> image(480 * 480), result(image.size());
  MapKey key{51.5, -0.1, 10, 30};
  uint32_t timestamp = 0;
  const auto expectMiss = [&] {
    const uint32_t previous = timestamp;
    assert(!MapCache_Load(key, result.data(), timestamp));
    assert(timestamp == previous);
  };
  const auto expectHit = [&](uint32_t expectedTime) {
    assert(MapCache_Load(key, result.data(), timestamp));
    assert(timestamp == expectedTime && image == result);
  };

  assert(key.style == 0);
  expectMiss();
  key.style = -1;
  assert(!MapCache_Save(key, image.data(), 123));
  key.style = 3;
  assert(!MapCache_Save(key, image.data(), 123));
  assert(flash.front() == 0xff);

  // Both banks must respect ownership, including data beyond the cache slots.
  key.style = 1;
  flash.back() = 0;
  assert(!MapCache_Save(key, image.data(), 123));
  assert(flash.back() == 0 && flash.front() == 0xff);
  flash.back() = 0xff;
  flash.front() = 0x7f;  // A partially programmed ownership marker.
  assert(MapCache_Save(key, image.data(), 123));
  expectHit(123);
  key.style = 0;
  expectMiss();

  // Load a previously saved dark snapshot before writing any dark slots.
  DarkHeader old{key.lat, key.lon, key.rangeKm, key.bearing, 100, 0};
  const size_t pixelBytes = image.size() * sizeof(image[0]);
  image.back() = 10;
  old.crc = crc32(1, reinterpret_cast<const uint8_t*>(&old), offsetof(DarkHeader, crc));
  old.crc = crc32(old.crc, reinterpret_cast<const uint8_t*>(image.data()), pixelBytes);
  memcpy(flash.data() + SECTOR_BYTES, &old, sizeof(old));
  memcpy(flash.data() + SECTOR_BYTES + sizeof(old), image.data(), pixelBytes);
  expectHit(100);

  for (int range : ranges) {
    key.rangeKm = range;
    key.style = 0;
    image.back() = range;
    if (range != 10) assert(MapCache_Save(key, image.data(), 123));
    key.style = 1;
    image.back() = 100 + range;
    assert(MapCache_Save(key, image.data(), 234));
    key.style = 2;
    expectMiss();
  }
  for (int range : ranges) {
    key.rangeKm = range;
    key.style = 1;
    image.back() = 100 + range;
    expectHit(234);
    key.style = 2;
    image.back() = 200 + range;
    assert(MapCache_Save(key, image.data(), 345));
    key.style = 1;
    expectMiss();
  }
  for (int range : ranges) {
    key.rangeKm = range;
    key.style = 0;
    image.back() = range;
    expectHit(range == 10 ? 100 : 123);
    key.style = 2;
    image.back() = 200 + range;
    expectHit(345);
  }

  key.bearing++;
  expectMiss();
  key.bearing--;
  key.lat += 1;
  expectMiss();
  key.lat -= 1;
  key.style = 3;
  expectMiss();

  key.style = 0;
  key.rangeKm = 10;
  // The keyless firmware used a zero seed and could save notice images.
  const auto* header = flash.data() + SECTOR_BYTES;
  uint32_t legacy = crc32(0, header, offsetof(DarkHeader, crc));
  legacy = crc32(legacy, header + sizeof(old), pixelBytes);
  memcpy(flash.data() + SECTOR_BYTES + offsetof(DarkHeader, crc), &legacy, sizeof(legacy));
  expectMiss();
  image.back() = 10;
  assert(MapCache_Save(key, image.data(), 456));
  expectHit(456);
  flash[2 * SECTOR_BYTES] ^= 1;
  expectMiss();

  // A changed style field cannot turn a Voyager snapshot into Positron.
  const int32_t changedStyle = 1;
  const size_t firstLightSlot = SECTOR_BYTES + 4 * SLOT_BYTES;
  memcpy(flash.data() + firstLightSlot + sizeof(DarkHeader), &changedStyle, sizeof(changedStyle));
  key.style = 1;
  expectMiss();

  // Interrupt a light write during its payload and a dark write at its header.
  key.rangeKm = 25;
  writesLeft = 10;
  assert(!MapCache_Save(key, image.data(), 567));
  expectMiss();
  key.style = 2;
  expectMiss();
  key.style = 0;
  image.back() = 25;
  expectHit(123);
  writesLeft = -1;
  failWriteOffset = SECTOR_BYTES + SLOT_BYTES;
  assert(!MapCache_Save(key, image.data(), 678));
  expectMiss();
  key.rangeKm = 50;
  image.back() = 50;
  expectHit(123);
  key.style = 2;
  image.back() = 250;
  expectHit(345);
  assert(!memcmp(flash.data(), MARKER, sizeof(MARKER)));
}
