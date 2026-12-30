// A progressive JPEG's first interleaved DC scan gives the average of each
// 8x8 block. Stream those directly to the LED resampler without buffering
// the full-resolution image or the subsequent detail scans.
#pragma once
#include "color.h"
#include "stream.h"

namespace esphome {
namespace artpanel {
class ProgressivePreview {
  struct Codebook {
    uint8_t counts[16]{}, values[12]{};
    int size = 0;
  } tables_[4];
  struct Channel {
    int id = 0, h = 0, v = 0, quant = 0, table = 0, dc = 0;
    int sample[4]{};
  } channel_[3];
  int quant_[4]{}, order_[3]{}, count_ = 0, restart_ = 0, shift_ = 0;
  Window &input_;
  int pos_ = 2, bits_ = 0, current_ = 0;
  bool error_ = false;
  int byte() {
    uint8_t v = 0;
    if (error_ || input_.read(pos_++, &v, 1) != 1) error_ = true;
    return v;
  }
  int word() { const int high = byte(); return high * 256 + byte(); }
  int bit() {
    if (!bits_) {
      current_ = byte();
      if (current_ == 255 && (terminator = byte()) != 0) error_ = true;
      bits_ = 8;
    }
    return (current_ >> --bits_) & 1;
  }
  bool block(Channel &c, int index) {
    const Codebook &t = tables_[c.table];
    int code = 0, first = 0, offset = 0;
    for (int n : t.counts) {
      code = 2 * code + bit();
      if (code >= first && code < first + n) {
        const int symbol = offset + code - first;
        if (symbol >= t.size) return false;
        const int length = t.values[symbol];
        if (length > 11) return false;
        int delta = 0;
        for (int i = 0; i < length; ++i) delta = 2 * delta + bit();
        if (length && delta < (1 << (length - 1))) delta -= (1 << length) - 1;
        c.dc += delta;
        if (error_ || c.dc < -2048 || c.dc > 2047) return false;
        c.sample[index] = c.dc * (1 << shift_) * quant_[c.quant] / 8;
        return true;
      }
      offset += n;
      first = 2 * (first + n);
    }
    return false;
  }
  bool tables(int marker, int end) {
    while (pos_ < end && !error_) {
      const int spec = byte(), id = spec & 15;
      if (id > 3 || spec > 19) return false;
      if (marker == 0xdb) {
        if (spec > 3) return false;
        quant_[id] = byte();
        pos_ += 63;
      } else {
        Codebook t;
        for (auto &n : t.counts) { n = byte(); t.size += n; }
        if (spec >= 16) { pos_ += t.size; continue; }
        if (t.size > 12) return false;
        for (int i = 0; i < t.size; ++i) t.values[i] = byte();
        tables_[id] = t;
      }
    }
    return pos_ == end && !error_;
  }
  static uint8_t clip(int n) { return n < 0 ? 0 : n > 255 ? 255 : n; }
  bool scan(Shrink &shrink, Fit fit, void (*tick)()) {
    const int w = (width + 7) / 8, h = (height + 7) / 8;
    int sx = 1, sy = 1;
    // A non-interleaved grayscale scan always has one block per MCU,
    // even when the frame header declares a 2x2 sampling factor.
    if (count_ == 1) channel_[0].h = channel_[0].v = 1;
    for (int k = 0; k < count_; ++k) {
      if (channel_[k].h > sx) sx = channel_[k].h;
      if (channel_[k].v > sy) sy = channel_[k].v;
    }
    if (!shrink.begin(w,h,fit)) return false;
    int unit = 0;
    for (int y = 0; y < h; y += sy) {
      if (tick) tick();
      for (int x = 0; x < w; x += sx, ++unit) {
        if (restart_ && unit && unit % restart_ == 0) {
          bits_ = 0;
          if (word() != 0xffd0 + ((unit / restart_ - 1) & 7)) return false;
          for (auto &c : channel_) c.dc = 0;
        }
        for (int k = 0; k < count_; ++k) {
          auto &c = channel_[order_[k]];
          for (int i = 0; i < c.h * c.v; ++i) if (!block(c,i)) return false;
        }
        ++units;
        for (int j = 0; j < sy && y+j < h; ++j) {
          uint8_t row[6];
          for (int i = 0; i < sx; ++i) {
            const auto sample = [&](const Channel &c) {
              return c.sample[(j*c.v/sy)*c.h + i*c.h/sx];
            };
            const int l = 128 + sample(channel_[0]);
            const int cb = sample(channel_[1]), cr = sample(channel_[2]);
            row[3*i] = clip(l + 359*cr/256);
            row[3*i+1] = clip(l - (88*cb + 183*cr)/256);
            row[3*i+2] = clip(l + 454*cb/256);
          }
          shrink.row(y+j,x,row,x+sx > w ? w-x : sx,3);
        }
      }
    }
    return !error_;
  }
 public:
  explicit ProgressivePreview(Window &input) : input_(input) {}
  int width = 0, height = 0;
  int position() const { return pos_; }
  int marker = 0, components = 0, units = 0, sampling = 0;
  int terminator = 0;
  // Probe only buffered bytes so the baseline decoder can still start at byte zero.
  bool progressive() {
    int at = 2;
    uint8_t b[4];
    while (at + 4 <= input_.bufferCapacity() && input_.read(at,b,4) == 4 && b[0] == 255) {
      if (b[1] == 255) { ++at; continue; }
      if (b[1] == 0xc2) return true;
      if (b[1] == 0xc0 || b[1] == 0xda) break;
      at += 2 + b[2]*256 + b[3];
    }
    return false;
  }
  bool decode(Shrink &shrink, Fit fit, void (*tick)()) {
    while (!error_ && pos_ < 1024*1024) {
      if (byte() != 255) return false;
      int m = byte();
      while (m == 255 && pos_ < 1024*1024) m = byte();
      marker = m;
      const int length = word(), end = pos_ + length - 2;
      if (length < 2 || error_) return false;
      if (m == 0xc2) {
        if (count_ || byte() != 8) return false;
        height = word(); width = word(); count_ = byte();
        if (!width || !height || width > 8192 || height > 8192 || (count_ != 1 && count_ != 3)) return false;
        for (int i = 0; i < count_; ++i) {
          auto &c = channel_[i];
          c.id = byte();
          sampling = byte();
          c.h = sampling >> 4; c.v = sampling & 15; c.quant = byte();
          if (!c.h || !c.v || c.h > 2 || c.v > 2 || c.quant > 3) return false;
        }
      } else if (m == 0xdd) restart_ = word();
      else if (m == 0xdb || m == 0xc4) {
        if (!tables(m,end)) return false;
      } else if (m == 0xda) {
        components = byte();
        if (!count_ || components != count_) return false;
        int seen = 0;
        for (int i = 0; i < count_; ++i) {
          const int id = byte();
          int k = 0;
          while (k < count_ && channel_[k].id != id) ++k;
          if (k == count_ || (seen & (1 << k))) return false;
          seen |= 1 << k; order_[i] = k;
          auto &c = channel_[k];
          c.table = byte() >> 4;
          if (c.table > 3 || !quant_[c.quant]) return false;
        }
        if (word() != 0) return false;
        shift_ = byte();
        return !error_ && shift_ <= 4 && pos_ == end && scan(shrink,fit,tick);
      } else pos_ = end;
      if (pos_ != end) return false;
    }
    return false;
  }
};
}  // namespace artpanel
}  // namespace esphome
