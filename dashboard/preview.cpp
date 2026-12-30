// Run the firmware drawing code directly in the card. No networking or device access.
#include "screen.h"
using namespace esphome::artpanel;
static uint8_t pixels[BYTES];
// Mode 2 uses a player picture copied here by the card before each draw.
extern "C" uint8_t *background() { return pixels; }
extern "C" uint8_t *preview(int face, int layout, int backdrop, int color, int over, int h24,
                            int hour, int minute, int second, int weekday, int day, int month, float elevation, float azimuth, int phase, int progress, int saturation, int red, int green, int blue) {
  Scene scene;
  scene.time = {true,hour,minute,second,weekday,day,month,phase,elevation,azimuth};
  scene.layout = static_cast<ClockLayout>(layout);
  scene.backdrop = static_cast<Backdrop>(backdrop);
  scene.hours24 = h24;
  scene.progressEnabled = progress;
  for (int i = 0; i < 3; ++i) scene.clockColor[i] = color >> (16 - 8*i);
  if (over != 2) for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
    // Sample sleeve with a setting sun and two overlapping ridges.
    constexpr int scale = W / DESIGN;
    const int u=x/scale, v=y/scale;
    int ink = ((65+v*6)<<16) | ((39+v*2)<<8) | 145;
    if ((u-21)*(u-21)+(v-11)*(v-11) < 43) ink = 0xffb660;
    if (v > 14+abs(u-8)/2) ink = 0x614fb3;
    if (v > 18+abs(u-24)/3) ink = 0x252552;
    for (int i = 0; i < 3; ++i) pixels[3*(y*W+x)+i] = over ? ink >> (16-8*i) : 0;
  }
  if (over) {
    Tune tune; tune.saturation = saturation / 100.f;
    const auto &linear = Linear::get();
    for (int i = 0; i < BYTES; i += 3) {
      float channels[3];
      for (int k = 0; k < 3; k++) channels[k] = linear.from8[pixels[i+k]] / 4095.f;
      Shrink::tuneLinear(channels, tune);
      for (int k = 0; k < 3; k++) pixels[i+k] = linear.to8[(int)(4095 * channels[k])];
    }
  }
  Screen::clock(pixels,static_cast<Face>(face),scene,over);
  if (over && progress) {
    static const uint8_t accent[] = {255,182,96};
    Screen::bar(pixels,.58f,accent);
  }
  const auto gain = [](int n) -> uint8_t { return n >= 50 && n <= 100 ? n : 100; };
  WhiteBalance{gain(red), gain(green), gain(blue)}.apply(pixels);
  return pixels;
}
