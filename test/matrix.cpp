// Exercise the same renderer at the HUB75 resolution, including subpixel detail.
#include "screen.h"
#include "snapshot.h"
#include "panel_jpeg.h"
#include <cassert>
using namespace esphome::artpanel;

int main() {
  static_assert(W == 64 && H == 64 && BYTES == 12288);
  Screen screen;
  Scene scene;
  scene.fade = 0;
  scene.time.valid = true;
  scene.time.hour = 17;
  scene.time.minute = 42;
  scene.time.day = 24;
  scene.time.weekday = 3;
  uint8_t art[BYTES], out[BYTES], png[SNAPSHOT_SIZE];
  for (int i = 0; i < BYTES; ++i) art[i] = i % 251;
  screen.cover(art, 0);
  scene.base = Base::COVER;
  screen.render(scene, 1000, out);
  assert(!memcmp(out, art, BYTES));
  assert(Tune{}.blue == 1.f);
  scene.balance.apply(out);
  assert(!memcmp(out, art, BYTES));
  scene.balance = {90, 95, 100};
  scene.balance.apply(out);
  for (int i = 0; i < BYTES; i += 3) {
    assert(out[i] == (art[i]*90+50)/100);
    assert(out[i+1] == (art[i+1]*95+50)/100);
    assert(out[i+2] == art[i+2]);
  }
  screen.render(scene, 1001, out);
  assert(!memcmp(out, art, BYTES));
  PanelJpeg camera;
  const size_t length = camera.encode(out, 3 * W);
  assert(length > 0 && length <= camera.CAPACITY);
  assert(camera.data[0] == 255 && camera.data[1] == 216 && camera.data[length-1] == 217);
  snapshotPng(png, out);
  assert(png[19] == W && png[23] == H);
  for (int y = 0; y < H; ++y)
    assert(!memcmp(png + 49 + y * (1 + 3 * W), art + y * 3 * W, 3 * W));
  for (int f = 0; f < int(Face::COUNT); ++f) {
    scene.face = scene.overFace = Face(f);
    for (int l = 0; l <= int(ClockLayout::WITH_DATE); ++l) {
      scene.layout = ClockLayout(l);
      scene.base = Base::CLOCK;
      screen.render(scene, 2000, out);
      bool lit = false;
      for (auto value : out) lit |= value > 0;
      assert(lit);
      scene.base = Base::COVER;
      scene.clockOver = true;
      screen.render(scene, 3000, out);
      assert(memcmp(out, art, BYTES));
    }
  }
}
