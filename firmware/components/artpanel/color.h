// Colors for LEDs: sRGB to linear light and back, the area-average shrink that turns any picture into the LED grid, and the
// color tuning that makes a cover look right on bare LEDs. Nothing of Arduino or ESPHome is included here, so that a computer
// compiles and tests it (test/core.cpp) and the preview tool draws exactly what the panel draws.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

namespace esphome {
namespace artpanel {

/** The LEDs of the panel: three bytes each, row by row from the top left. */
#ifndef ARTPANEL_SIDE
#define ARTPANEL_SIDE 32
#endif
constexpr int W = ARTPANEL_SIDE, H = W, BYTES = W * H * 3;
constexpr int DESIGN = 32;
static_assert(W == DESIGN || W == 2 * DESIGN);

// Keep bulk pixel data out of the S3's internal DMA and networking heap.
#ifdef ESP_PLATFORM
inline void *pixelMemory(size_t size) { return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
template<size_t N> class Pixels {
  uint8_t *data_;
 public:
  Pixels() : data_(static_cast<uint8_t *>(pixelMemory(N))) {
    if (!data_) abort();
    memset(data_, 0, N);
  }
  ~Pixels() { free(data_); }
  Pixels(const Pixels &) = delete;
  Pixels &operator=(const Pixels &) = delete;
  operator uint8_t *() { return data_; }
  operator const uint8_t *() const { return data_; }
};
#else
inline void *pixelMemory(size_t size) { return malloc(size); }
template<size_t N> using Pixels = uint8_t[N];
#endif
using FramePixels = Pixels<BYTES>;

// Apply once to the final frame, leaving source pixels and fade buffers untouched.
struct WhiteBalance {
  uint8_t red = 100, green = 100, blue = 100;
  void apply(uint8_t *rgb) const {
    if (red == 100 && green == 100 && blue == 100) return;
    for (int i = 0; i < BYTES; i += 3) {
      rgb[i] = (rgb[i] * red + 50) / 100;
      rgb[i+1] = (rgb[i+1] * green + 50) / 100;
      rgb[i+2] = (rgb[i+2] * blue + 50) / 100;
    }
  }
};

/** Linear light in 12 bits (0..4095) for every 8-bit sRGB value, and the way back from 12 bits. Averaging and fading happen in
 *  linear light: averaging sRGB values directly makes every edge between a dark and a light area too dark. */
struct Linear {
  uint16_t from8[256];
  uint8_t to8[4096];
  Linear() {
    for (int i = 0; i < 256; i++) {
      const float c = i / 255.f;
      from8[i] = (uint16_t) lroundf(4095.f * (c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f)));
    }
    for (int i = 0; i < 4096; i++) {
      const float l = i / 4095.f;
      to8[i] = (uint8_t) lroundf(255.f * (l <= .0031308f ? l * 12.92f : 1.055f * powf(l, 1 / 2.4f) - .055f));
    }
  }
  static const Linear &get() {
    static const Linear table;
    return table;
  }
};

/** How a cover is tuned for LEDs. LEDs have no black and are far more saturated than a screen's pixels in some colors and less
 *  in others, so a picture that is right on a phone looks washed out or muddy on them. */
struct Tune {
  /** Saturation, 1 as it is: covers look paler on LEDs, so a little more is usual. */
  float saturation = 1.2f;
  /** Linear light below this (0..1) becomes black: the dimmest steps of an LED flicker and look dirty in the dark parts of a cover. */
  float floor = .004f;
  /** Contrast around the middle grey of linear light, 1 as it is. */
  float contrast = 1.f;
  /** White balance: how much of each color, 1 as it is. The Cosmic Unicorn's white is slightly blue. */
  float red = 1.f, green = 1.f, blue = W == 32 ? .92f : 1.f;
};

/** How a picture that is not square fills the LEDs. */
enum class Fit : uint8_t { CROP, FIT, STRETCH };

/** Shrinks a picture of any size to the LEDs by the area each of its pixels covers: every LED becomes the average, in linear light,
 *  of exactly the part of the picture behind it, also when the sizes do not divide. A picture smaller than the LEDs is enlarged the
 *  same way, which keeps pixel art crisp when the sizes divide (16 to 32) and blends neighbors when they do not. Rows can come in any
 *  order and in parts (GIF frames, interlaced rows); a pixel with alpha covers its share. Needs 16 KB while it works. */
class Shrink {
 public:
  Shrink() = default; Shrink(const Shrink &) = delete; Shrink &operator=(const Shrink &) = delete;
  ~Shrink() { free(sum_); free(cover_); }
  /** The largest picture: beyond it the sums could overflow. A JPEG is decoded smaller by its decoder before it comes here. */
  static constexpr int MOST = 1024;
  /** A new picture of w x h pixels. False when it is too large or empty. */
  bool begin(int w, int h, Fit fit = Fit::CROP) {
    if (w <= 0 || h <= 0 || w > MOST || h > MOST) return false;
    // The sums come from the heap when first needed, in two blocks of 12 and 4 KB: blocks of that size are to be had where one of 16 KB
    // (the two as one) was not, once a connection's buffer had come and gone (decode.cpp says more). Kept until the Shrink goes.
    if (!sum_) sum_ = (uint32_t *) pixelMemory(W * H * 3 * sizeof(uint32_t));
    if (!cover_) cover_ = (uint32_t *) pixelMemory(W * H * sizeof(uint32_t));
    if (!sum_ || !cover_) return false;
    memset(sum_, 0, W * H * 3 * sizeof(uint32_t));
    memset(cover_, 0, W * H * sizeof(uint32_t));
    w_ = w; h_ = h;
    // The part of the picture that is used (sx, sy, sw, sh) and where it goes on the LEDs (dx, dy, dw, dh).
    sx_ = 0; sy_ = 0; sw_ = w; sh_ = h; dx_ = 0; dy_ = 0; dw_ = W; dh_ = H;
    if (fit == Fit::CROP) {
      if (w > h) { sw_ = h; sx_ = (w - h) / 2; } else if (h > w) { sh_ = w; sy_ = (h - w) / 2; }
    } else if (fit == Fit::FIT) {
      if (w > h) { dh_ = (H * h + w / 2) / w; if (dh_ < 1) dh_ = 1; dy_ = (H - dh_) / 2; }
      else if (h > w) { dw_ = (W * w + h / 2) / h; if (dw_ < 1) dw_ = 1; dx_ = (W - dw_) / 2; }
    }
    return true;
  }
  int width() const { return w_; }
  int height() const { return h_; }
  /** Pixels of row y from column x on: count of them, each `bytes` long (3: RGB, 4: RGBA) in sRGB. */
  void row(int y, int x, const uint8_t *pixels, int count, int bytes) {
    if (y < sy_ || y >= sy_ + sh_) return;
    const Linear &L = Linear::get();
    // In units where a source pixel is dw (or dh) wide and an LED is sw (or sh): pixel x covers [x*dw, (x+1)*dw) and LED i covers [i*sw, (i+1)*sw).
    const int ry = y - sy_; int y0 = ry * dh_, y1 = y0 + dh_;
    int cy[H], wy[H], ny = 0;  // the LED rows this row covers: one or two when it shrinks, more when it is enlarged
    for (int c = y0 / sh_; c * sh_ < y1 && c < dh_ && ny < H; c++) {
      const int a = c * sh_ > y0 ? c * sh_ : y0, b = (c + 1) * sh_ < y1 ? (c + 1) * sh_ : y1; if (b > a) { cy[ny] = c; wy[ny++] = b - a; }
    }
    for (int i = 0; i < count; i++, pixels += bytes) {
      const int rx = x + i - sx_; if (rx < 0 || rx >= sw_) continue;
      const int x0 = rx * dw_, x1 = x0 + dw_; const int alpha = bytes == 4 ? pixels[3] : 255; if (!alpha) continue;
      const uint32_t r = L.from8[pixels[0]], g = L.from8[pixels[1]], b = L.from8[pixels[2]];
      for (int c = x0 / sw_; c * sw_ < x1 && c < dw_; c++) {
        const int a = c * sw_ > x0 ? c * sw_ : x0, e = (c + 1) * sw_ < x1 ? (c + 1) * sw_ : x1; if (e <= a) continue;
        for (int k = 0; k < ny; k++) {
          const int at = (cy[k] + dy_) * W + c + dx_; const uint32_t w = (uint32_t) (e - a) * wy[k];
          const uint32_t seen = alpha == 255 ? w : (w * alpha + 127) / 255;
          sum_[at * 3] += seen * r; sum_[at * 3 + 1] += seen * g; sum_[at * 3 + 2] += seen * b; cover_[at] += seen;
        }
      }
    }
  }
  /** The picture into `rgb` (8-bit sRGB), on `background` where the picture leaves an LED uncovered or partly transparent.
   *  `over`: what is under the picture instead of the background (an earlier frame of a GIF), or null. */
  void finish(uint8_t *rgb, const Tune &tune, const uint8_t background[3] = nullptr, const uint8_t *over = nullptr) const {
    const Linear &L = Linear::get(); static const uint8_t BLACK[3] = {0, 0, 0}; const uint8_t *bg = background ? background : BLACK;
    const uint32_t full = (uint32_t) sw_ * sh_;
    for (int i = 0; i < W * H; i++) {
      const uint32_t c = cover_[i] > full ? full : cover_[i]; float pic[3] = {0, 0, 0};
      // What the picture shows here is tuned on its own and then laid over what is under it, which was tuned before (an earlier frame) or is a chosen color.
      if (c) { for (int k = 0; k < 3; k++) pic[k] = (float) ((double) sum_[i * 3 + k] / c / 4095.0); tuneLinear(pic, tune); }
      for (int k = 0; k < 3; k++) {
        const float under = L.from8[over ? over[i * 3 + k] : bg[k]] / 4095.f, v = full ? pic[k] * c / full + under * (full - c) / full : under;
        rgb[i * 3 + k] = L.to8[(int) lroundf(v * 4095.f)];
      }
    }
  }
  /** How much of LED i the picture covered, 0..1: for a GIF frame that was disposed of. */
  float covered(int i) const { const uint32_t full = (uint32_t) sw_ * sh_; return full ? (float) (cover_[i] > full ? full : cover_[i]) / full : 0; }

  /** How much of LED (cx, cy) lies inside a rectangle of the picture, 0..1: where a GIF frame was, when it is to be cleared. */
  float share(int cx, int cy, int rx, int ry, int rw, int rh) const {
    if (cx < dx_ || cx >= dx_ + dw_ || cy < dy_ || cy >= dy_ + dh_) return 0;
    // The LED covers [a, b) of the picture in each direction.
    const float ax = sx_ + (float) (cx - dx_) * sw_ / dw_, bx = sx_ + (float) (cx - dx_ + 1) * sw_ / dw_, ay = sy_ + (float) (cy - dy_) * sh_ / dh_, by = sy_ + (float) (cy - dy_ + 1) * sh_ / dh_;
    const float ox = fminf(bx, (float) (rx + rw)) - fmaxf(ax, (float) rx), oy = fminf(by, (float) (ry + rh)) - fmaxf(ay, (float) ry);
    return ox <= 0 || oy <= 0 ? 0 : ox * oy / ((bx - ax) * (by - ay));
  }
  /** The tuning of one color in linear light, 0..1 each. */
  static void tuneLinear(float v[3], const Tune &t) {
    const float y = .2126f * v[0] + .7152f * v[1] + .0722f * v[2];
    const float gain[3] = {t.red, t.green, t.blue};
    for (int k = 0; k < 3; k++) {
      float c = y + (v[k] - y) * t.saturation;
      if (t.contrast != 1.f) c = .18f * powf(c > 0 ? c / .18f : 0, t.contrast);
      c *= gain[k];
      v[k] = c < t.floor ? 0 : c > 1 ? 1 : c;
    }
  }

 private:
  uint32_t *sum_ = nullptr, *cover_ = nullptr;
  int w_ = 0, h_ = 0, sx_ = 0, sy_ = 0, sw_ = 1, sh_ = 1, dx_ = 0, dy_ = 0, dw_ = W, dh_ = H;
};

/** A color that belongs to the cover and stands out on it, for the clock and the progress bar: the average of the brightest
 *  quarter of the most saturated LEDs, lifted to full brightness. White when the cover is grey. */
inline void accentOf(const uint8_t *rgb, uint8_t out[3]) {
  const Linear &L = Linear::get();
  const auto saturation = [](const uint8_t *p) {
    const int mx = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]), mn = p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]);
    return mx < 40 ? 0.f : (float) (mx - mn) / 255.f;  // saturation times brightness: a dark color does not stand out
  };
  float best = 0, sum[3] = {0, 0, 0};
  for (int i = 0; i < W * H; i++) best = fmaxf(best, saturation(rgb + i * 3));
  if (best < .25f) { out[0] = out[1] = out[2] = 255; return; }
  for (int i = 0; i < W * H; i++) if (saturation(rgb + i * 3) >= best * .75f) for (int k = 0; k < 3; k++) sum[k] += L.from8[rgb[i * 3 + k]];
  const float most = fmaxf(sum[0], fmaxf(sum[1], sum[2]));
  for (int k = 0; k < 3; k++) out[k] = L.to8[(int) lroundf(sum[k] / most * 4095.f)];
}

}  // namespace artpanel
}  // namespace esphome
