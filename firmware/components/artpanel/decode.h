// Pictures to LEDs: a JPEG, PNG or GIF (also an animated one) as it arrives, shrunk to 32x32 and tuned for LEDs (color.h). JPEG goes
// through bitbank's JPEGDEC, which decodes a large cover at an eighth of its size so that a 640 pixel cover costs little; PNG through
// bitbank's PNGdec; GIF through the small decoder in decode.cpp, which lays each frame over the last one at the size of the LEDs and so
// never needs memory for a frame at its own size. Nothing of Arduino or ESPHome is used, so a computer runs the same code (tools/preview.cpp).
#pragma once
#include <cstdint>
#include "color.h"
#include "stream.h"

namespace esphome {
namespace artpanel {

enum class Kind : uint8_t { UNKNOWN, JPEG, PNG, GIF };
/** What kind of picture a file is, by its first bytes. */
inline Kind sniff(const uint8_t *b, int n) {
  if (n >= 3 && b[0] == 0xff && b[1] == 0xd8 && b[2] == 0xff) return Kind::JPEG;
  if (n >= 8 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8)) return Kind::PNG;
  if (n >= 6 && (!memcmp(b, "GIF87a", 6) || !memcmp(b, "GIF89a", 6))) return Kind::GIF;
  return Kind::UNKNOWN;
}
inline const char *kindName(Kind k) { return k == Kind::JPEG ? "JPEG" : k == Kind::PNG ? "PNG" : k == Kind::GIF ? "GIF" : "unknown"; }

/** How a picture is decoded. */
struct Look {
  Fit fit = Fit::CROP;
  Tune tune;
  /** Under transparent parts and around a picture that does not fill the LEDs. */
  uint8_t background[3] = {0, 0, 0};
  /** At most so many frames of an animation; the rest is left out. */
  int frames = 1;
};

/** What became of a decode. */
struct Decoded {
  bool ok = false; Kind kind = Kind::UNKNOWN; int width = 0, height = 0, frames = 0, scale = 1; char why[80] = "";
  /** The most memory the decoder asked for at once, in bytes. */
  long memory = 0;
};

/** Receives each frame: 32x32 sRGB, and how long it stays in milliseconds (0 for a still picture). False stops the decoding. */
using FrameSink = bool (*)(void *user, const uint8_t *rgb, uint32_t ms, int index);
/** Called now and then while a large picture is decoded, so that the firmware can keep its watchdog fed. */
extern void (*decode_tick)();

/** Decodes the picture in `window` (its kind from its first bytes), sending every frame to `sink`. */
Decoded decodePicture(Window &window, const Look &look, FrameSink sink, void *user);


}  // namespace artpanel
}  // namespace esphome
