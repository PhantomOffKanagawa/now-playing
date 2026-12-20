// The Pimoroni Cosmic Unicorn: 32x32 LEDs, nine keys and a light sensor on a Pico W. Everything the firmware knows about this board is in
// this file (board.h says what each function is for). The driver of the LEDs is Pimoroni's (MIT license), fetched by scripts/esphome.mjs.
// Adapted from the sister project Tidepool.
#include "board.h"
#include "cosmic_unicorn.hpp"
#include "pico/rand.h"
#include <Arduino.h>
#include <LittleFS.h>
using Unicorn = pimoroni::CosmicUnicorn;
static Unicorn unicorn;
static void (*volatile first)(), (*volatile again)();

// Started by the Arduino core, and only so: then ESPHome can hold this core still while it writes flash.
bool core1_separate_stack = true;
void setup1() { while (!again) delay(1); first(); }
void loop1() { again(); }

namespace board {
void run(void (*begin)(), void (*turn)()) { first = begin; again = turn; }
void begin() { unicorn.init(); }
void show(const uint8_t *p) { for (int y = 0; y < Unicorn::HEIGHT; y++) for (int x = 0; x < Unicorn::WIDTH; x++, p += 3) unicorn.set_pixel(x, y, p[0], p[1], p[2]); }
void dark() { unicorn.clear(); }
void brightness(float v) { unicorn.set_brightness(v); }
uint32_t keys() {
  static const uint8_t KEYS[] = {Unicorn::SWITCH_A, Unicorn::SWITCH_B, Unicorn::SWITCH_C, Unicorn::SWITCH_D, Unicorn::SWITCH_SLEEP, Unicorn::SWITCH_BRIGHTNESS_UP, Unicorn::SWITCH_BRIGHTNESS_DOWN, Unicorn::SWITCH_VOLUME_UP, Unicorn::SWITCH_VOLUME_DOWN};
  uint32_t down = 0; for (int i = 0; i < 9; i++) if (unicorn.is_pressed(KEYS[i])) down |= 1u << i; return down;
}
/** Seen from the front the two brightness keys are at the bottom of the right edge, beside the third row of LEDs from the bottom and the last one. */
int beside(uint32_t key) { return key == 32 ? 29 * Unicorn::WIDTH + Unicorn::WIDTH - 1 : key == 64 ? 31 * Unicorn::WIDTH + Unicorn::WIDTH - 1 : -1; }
/** The sensor between the LEDs, 12 bits. It also sees the light of the LEDs around it. */
float light() { return unicorn.light() / 4095.f; }
uint32_t random() { return get_rand_32(); }
uint32_t millis() { return ::millis(); }
void wait(uint32_t ms) { delay(ms); }

// The store where ESPHome also puts a waiting update.
static bool store() { static int ok = -1; if (ok < 0) ok = LittleFS.begin(); return ok; }
int read(const char *file, uint8_t *to, int room) {
  if (!store()) return -1; File f = LittleFS.open(file, "r"); if (!f) return -1; const int n = (int) f.size(); const bool ok = n <= room && f.read(to, n) == n; f.close(); return ok ? n : -1;
}
int readAt(const char *file, long at, uint8_t *to, int count) {
  if (!store()) return -1; File f = LittleFS.open(file, "r"); if (!f) return -1; int n = -1; if (f.seek(at)) n = (int) f.read(to, count); f.close(); return n;
}
bool write(const char *file, const uint8_t *from, int size) {
  if (!store()) return false; File f = LittleFS.open(file, "w"); if (!f) return false; const bool ok = f.write(from, size) == (size_t) size; f.close(); if (!ok) LittleFS.remove(file); return ok;
}
bool append(const char *file, const uint8_t *from, int size) {
  if (!store()) return false; File f = LittleFS.open(file, "a"); if (!f) return false; const bool ok = f.write(from, size) == (size_t) size; f.close(); return ok;
}
bool rename(const char *from, const char *to) { return store() && LittleFS.rename(from, to); }
void remove(const char *file) { if (store()) LittleFS.remove(file); }
void format() { if (store()) LittleFS.format(); }
}  // namespace board
