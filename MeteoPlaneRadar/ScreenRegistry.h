#pragma once
#include <stddef.h>
#include "Config.h"

struct ScreenDescriptor {
  uint8_t id;
  const char* key;
  const char* name;
  void (*enter)();
  bool (*tick)();
  void (*draw)();
  bool (*tap)(int x, int y);
  void (*changeRange)(int dir);
  void (*rangeText)(char*, size_t);
};

// Both take positions in [0, SCREEN_N), independent of the stored ID.
// ScreenAt follows the configured order; ScreenDefaultAt ignores it.
const ScreenDescriptor& ScreenAt(uint8_t order);
const ScreenDescriptor& ScreenDefaultAt(uint8_t order);
const ScreenDescriptor* ScreenById(int id);
