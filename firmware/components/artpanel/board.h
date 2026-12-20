// What a board gives the panel: LEDs, keys, a light sensor, a clock, files, and a second core. One file fills these functions in for one
// board (cosmic_unicorn.cpp); nothing else in the firmware knows which board it is. Adapted from the sister project Tidepool.
#pragma once
#include <cstddef>
#include <cstdint>
namespace board {
/** Starts what draws: begin once, then turn again and again, on the second core. The firmware must be able to hold it still while it writes flash. */
void run(void (*begin)(), void (*turn)());

// From here on everything is called by what run() started.
/** The LEDs are made ready. */
void begin();
/** One picture: red, green and blue for every LED (32x32), row by row from the top left, in sRGB. */
void show(const uint8_t *rgb);
/** Every LED off. */
void dark();
/** 0 dark .. 1 as bright as the board should ever be. */
void brightness(float v);
/** The keys that are down, one bit each (KEY_* in panel.h). */
uint32_t keys();
/** The LED nearest to one key (its bit), counted row by row from the top left; negative when there is none. */
int beside(uint32_t key);
/** How light the room is, 0 dark .. 1 as light as the sensor can tell; negative without a sensor. */
float light();
/** A number that differs at every start. */
uint32_t random();

// The clock, from either core.
uint32_t millis();
/** Does nothing for so many milliseconds, and lets the firmware hold this core still meanwhile. */
void wait(uint32_t ms);

// Files, kept while the power is off. Called on the first core only.
/** The whole file into `to`; returns its size, or -1 when there is none or it is larger than `room`. */
int read(const char *file, uint8_t *to, int room);
/** Part of a file from `at` into `to`; returns how many bytes, -1 when there is no such file. */
int readAt(const char *file, long at, uint8_t *to, int count);
/** The whole file, in place of what was there. False: it could not be written, and then there is no such file. */
bool write(const char *file, const uint8_t *from, int size);
/** Adds to the end of a file (a new one when there is none). */
bool append(const char *file, const uint8_t *from, int size);
/** `to` becomes what `from` was, in one step. False when there is no `from`. */
bool rename(const char *from, const char *to);
void remove(const char *file);
/** Every file is gone. */
void format();
}  // namespace board
