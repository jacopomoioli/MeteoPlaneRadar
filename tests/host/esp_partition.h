#pragma once
#include <stddef.h>

struct esp_partition_t {
  size_t size;
  bool encrypted;
};
constexpr int ESP_PARTITION_TYPE_DATA = 1, ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 130, ESP_OK = 0;
const esp_partition_t* esp_partition_find_first(int, int, const char*);
int esp_partition_read(const esp_partition_t*, size_t, void*, size_t);
int esp_partition_write(const esp_partition_t*, size_t, const void*, size_t);
int esp_partition_erase_range(const esp_partition_t*, size_t, size_t);
