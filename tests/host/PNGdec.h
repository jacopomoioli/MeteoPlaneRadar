#pragma once
#include <cstdint>
constexpr int PNG_SUCCESS = 0, PNG_CHECK_CRC = 1, PNG_RGB565_LITTLE_ENDIAN = 0;
struct PNGDRAW { int iWidth, y; };
struct PNG {
  int (*draw)(PNGDRAW*);
  int openRAM(uint8_t*, int, int (*callback)(PNGDRAW*)) {
    draw = callback;
    return PNG_SUCCESS;
  }
  int getWidth() const { return 256; }
  int getHeight() const { return 256; }
  int decode(void*, int) {
    for (PNGDRAW row{256, 0}; row.y < 256; ++row.y)
      if (!draw(&row)) return -1;
    return PNG_SUCCESS;
  }
  void close() {}
  void getLineAsRGB565(PNGDRAW* row, uint16_t* out, int, int) {
    for (int x = 0; x < 256; ++x) out[x] = row->y * 256 + x;
  }
};
