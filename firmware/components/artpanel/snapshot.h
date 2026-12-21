// One filter byte per row, one uncompressed deflate block. No compressor heap on the panel.
#pragma once
#include "color.h"
#include <cstring>
#include <initializer_list>
namespace esphome {
namespace artpanel {
constexpr int SNAPSHOT_RAW = BYTES + H, SNAPSHOT_SIZE = 68 + SNAPSHOT_RAW;
inline void snapshotPng(uint8_t *out, const uint8_t *rgb) {
  static_assert(W < 256 && H < 256 && SNAPSHOT_RAW < 65536);
  auto writeBigEndian32 = [&](uint32_t n) { for (int i = 24; i >= 0; i -= 8) *out++ = n >> i; };
  auto checksum = [&](const uint8_t *start) {
    uint32_t crc = 0xffffffff;
    while (start < out) {
      crc ^= *start++;
      for (int i = 0; i < 8; i++) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    writeBigEndian32(~crc);
  };
  writeBigEndian32(0x89504e47); writeBigEndian32(0x0d0a1a0a);
  writeBigEndian32(13); uint8_t *start = out;
  writeBigEndian32(0x49484452); writeBigEndian32(W); writeBigEndian32(H); writeBigEndian32(0x08020000); *out++ = 0; checksum(start);
  writeBigEndian32(SNAPSHOT_RAW + 11); start = out;
  writeBigEndian32(0x49444154); *out++ = 0x78; *out++ = 1; *out++ = 1;
  for (int n : {SNAPSHOT_RAW, 65535-SNAPSHOT_RAW}) { *out++ = n & 255; *out++ = n >> 8; }
  const uint8_t *raw = out;
  for (int y = 0; y < H; y++) {
    *out++ = 0;
    memcpy(out, rgb + y*3*W, 3*W);
    out += 3*W;
  }
  uint32_t a = 1, b = 0;
  while (raw < out) { a = (a + *raw++) % 65521; b = (b+a) % 65521; }
  writeBigEndian32((b << 16) | a); checksum(start);
  writeBigEndian32(0); writeBigEndian32(0x49454e44); writeBigEndian32(0xae426082);
}
}  // namespace artpanel
}  // namespace esphome
