#include "MapCache.h"
#include "Config.h"
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

namespace {

struct SnapshotHeader {
  double lat, lon;
  int32_t rangeKm, bearing;
  uint32_t savedAt;
  uint32_t crc;
  int32_t style;
};
// Dark slots keep their original header and payload offsets. Light slots
// append a style field because Positron and Voyager share a bank.
constexpr size_t DARK_HEADER_BYTES = offsetof(SnapshotHeader, style);
constexpr size_t LIGHT_HEADER_BYTES = DARK_HEADER_BYTES + sizeof(int32_t);
static_assert(DARK_HEADER_BYTES == 32 && offsetof(SnapshotHeader, crc) == 28,
              "Unexpected map cache header layout");

constexpr float RANGES_KM[] = PLANE_RANGES_KM;
constexpr size_t RANGE_COUNT = sizeof(RANGES_KM) / sizeof(RANGES_KM[0]);
constexpr size_t PIXEL_BYTES = 480u * 480u * sizeof(uint16_t);
constexpr size_t SECTOR_BYTES = 4096;
constexpr size_t SNAPSHOT_BYTES = DARK_HEADER_BYTES + PIXEL_BYTES;
constexpr size_t SLOT_BYTES = (SNAPSHOT_BYTES + SECTOR_BYTES - 1) / SECTOR_BYTES * SECTOR_BYTES;
static_assert(LIGHT_HEADER_BYTES + PIXEL_BYTES <= SLOT_BYTES, "Light snapshot exceeds slot size");
constexpr size_t CACHE_BYTES = SECTOR_BYTES + 2 * RANGE_COUNT * SLOT_BYTES;
constexpr uint32_t PARTITION_MARKER[] = {0x4843504d, 0x00000001};  // MPCH, format 1

// Stage flash I/O in internal RAM; the caller's image may live in PSRAM.
uint32_t scratch[256];
static_assert(PIXEL_BYTES % sizeof(scratch) == 0, "Map cache block size must divide the image");

const esp_partition_t* cachePartition() {
  static const esp_partition_t* partition =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "spiffs");
  if (!partition || partition->encrypted || partition->size < CACHE_BYTES) return nullptr;
  return partition;
}

size_t slotOffset(const MapKey& key) {
  if (!isfinite(key.lat) || !isfinite(key.lon) || key.style < 0 || key.style > 2) return 0;
  const size_t bank = key.style == 0 ? 0 : RANGE_COUNT;
  for (size_t i = 0; i < RANGE_COUNT; ++i) {
    if (RANGES_KM[i] == key.rangeKm) return SECTOR_BYTES + (bank + i) * SLOT_BYTES;
  }
  return 0;
}

bool openPartition(const esp_partition_t* partition, bool claimBlank) {
  uint32_t marker[sizeof(PARTITION_MARKER) / sizeof(PARTITION_MARKER[0])];
  if (esp_partition_read(partition, 0, marker, sizeof(marker)) != ESP_OK) return false;
  if (memcmp(marker, PARTITION_MARKER, sizeof(marker)) == 0) return true;
  if (!claimBlank) return false;

  // Claim only an erased partition. Also allow an interrupted marker write
  // if only bits from our marker were programmed and everything else is blank.
  for (size_t i = 0; i < sizeof(marker) / sizeof(marker[0]); ++i) {
    if ((marker[i] & PARTITION_MARKER[i]) != PARTITION_MARKER[i]) return false;
  }
  for (size_t offset = sizeof(marker); offset < partition->size;) {
    const size_t remaining = partition->size - offset;
    const size_t length = remaining < sizeof(scratch) ? remaining : sizeof(scratch);
    if (esp_partition_read(partition, offset, scratch, length) != ESP_OK) return false;
    const auto* bytes = reinterpret_cast<const uint8_t*>(scratch);
    for (size_t i = 0; i < length; ++i) {
      if (bytes[i] != 0xff) return false;
    }
    offset += length;
  }
  return esp_partition_erase_range(partition, 0, SECTOR_BYTES) == ESP_OK &&
         esp_partition_write(partition, 0, PARTITION_MARKER, sizeof(PARTITION_MARKER)) == ESP_OK;
}

uint32_t headerCrc(const SnapshotHeader& header) {
  // Change the snapshot revision without losing ownership of the partition.
  // Revision 0 may contain CARTO's key-required placeholder tiles.
  constexpr uint32_t snapshotRevision = 1;
  uint32_t crc = esp_rom_crc32_le(snapshotRevision, reinterpret_cast<const uint8_t*>(&header),
                                 offsetof(SnapshotHeader, crc));
  if (header.style != 0)
    crc = esp_rom_crc32_le(crc, reinterpret_cast<const uint8_t*>(&header.style),
                          sizeof(header.style));
  return crc;
}

}  // namespace

bool MapCache_Load(const MapKey& key, uint16_t* pixels, uint32_t& savedAt) {
  const size_t slot = slotOffset(key);
  const esp_partition_t* partition = cachePartition();
  if (!pixels || slot == 0 || !partition || !openPartition(partition, false)) return false;

  const size_t headerBytes = key.style == 0 ? DARK_HEADER_BYTES : LIGHT_HEADER_BYTES;
  SnapshotHeader header{};
  if (esp_partition_read(partition, slot, &header, headerBytes) != ESP_OK ||
      header.lat != key.lat || header.lon != key.lon ||
      header.rangeKm != key.rangeKm || header.bearing != key.bearing ||
      header.style != key.style) return false;

  uint32_t crc = headerCrc(header);
  auto* output = reinterpret_cast<uint8_t*>(pixels);
  for (size_t offset = 0; offset < PIXEL_BYTES; offset += sizeof(scratch)) {
    if (esp_partition_read(partition, slot + headerBytes + offset,
                           scratch, sizeof(scratch)) != ESP_OK) return false;
    const auto* bytes = reinterpret_cast<const uint8_t*>(scratch);
    crc = esp_rom_crc32_le(crc, bytes, sizeof(scratch));
    memcpy(output + offset, bytes, sizeof(scratch));
  }
  if (crc != header.crc) return false;

  savedAt = header.savedAt;
  return true;
}

bool MapCache_Save(const MapKey& key, const uint16_t* pixels, uint32_t savedAt) {
  const size_t slot = slotOffset(key);
  const esp_partition_t* partition = cachePartition();
  if (!pixels || slot == 0 || !partition || !openPartition(partition, true)) return false;
  if (esp_partition_erase_range(partition, slot, SLOT_BYTES) != ESP_OK) return false;

  const size_t headerBytes = key.style == 0 ? DARK_HEADER_BYTES : LIGHT_HEADER_BYTES;
  SnapshotHeader header{key.lat, key.lon, key.rangeKm, key.bearing, savedAt, 0, key.style};
  header.crc = headerCrc(header);
  const auto* input = reinterpret_cast<const uint8_t*>(pixels);
  for (size_t offset = 0; offset < PIXEL_BYTES; offset += sizeof(scratch)) {
    memcpy(scratch, input + offset, sizeof(scratch));
    header.crc = esp_rom_crc32_le(header.crc, reinterpret_cast<const uint8_t*>(scratch),
                                  sizeof(scratch));
    if (esp_partition_write(partition, slot + headerBytes + offset,
                            scratch, sizeof(scratch)) != ESP_OK) return false;
  }
  // Write the header last so an interrupted payload write cannot be loaded.
  return esp_partition_write(partition, slot, &header, headerBytes) == ESP_OK;
}
