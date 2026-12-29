#pragma once
#include <cstdint>

namespace board {
// The renderer publishes RGB pixels and the ESPHome loop presents them.
using Output = void (*)(const uint8_t *rgb, uint8_t brightness);
void present(Output output);

template<class Pixel, class Matrix>
void paint(Matrix &matrix, const uint8_t *rgb, uint8_t level) {
  static int previous = -1;
  if (level != previous) {
    matrix.set_brightness(level);
    previous = level;
  }
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x, rgb += 3)
      matrix.draw_pixel_at(x, y, Pixel(rgb[0], rgb[1], rgb[2]));
  matrix.update();
}
}
