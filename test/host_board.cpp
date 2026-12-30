// The board of board.h on a computer, for the tests: files in memory, a clock that the test moves, keys that the test presses, and the
// last picture kept for looking at. The second core is not started: a test calls Panel::turn() itself.
#include "board.h"
#include "color.h"
#include <cstring>
#include <map>
#include <string>
#include <vector>
namespace host {
uint32_t now = 1000, down = 0; float lightLevel = .2f, bright = -1; uint8_t picture[esphome::artpanel::BYTES]; int shows = 0; bool started = false;
std::map<std::string, std::vector<uint8_t>> files;
void (*begin)() = nullptr; void (*turn)() = nullptr;
}  // namespace host
namespace board {
void run(void (*b)(), void (*t)()) { host::begin = b; host::turn = t; host::started = true; }
void begin() {}
void show(const uint8_t *rgb) { memcpy(host::picture, rgb, sizeof host::picture); host::shows++; }
void dark() { memset(host::picture, 0, sizeof host::picture); }
void brightness(float v) { host::bright = v; }
uint32_t keys() { return host::down; }
int beside(uint32_t key) { return key == 32 ? 29 * 32 + 31 : key == 64 ? 31 * 32 + 31 : -1; }
float light() { return host::lightLevel; }
uint32_t random() { static uint32_t x = 12345; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
uint32_t millis() { return host::now; }
void wait(uint32_t ms) { host::now += ms; }
int read(const char *f, uint8_t *to, int room) { auto it = host::files.find(f); if (it == host::files.end() || (int) it->second.size() > room) return -1; memcpy(to, it->second.data(), it->second.size()); return (int) it->second.size(); }
int readAt(const char *f, long at, uint8_t *to, int count) { auto it = host::files.find(f); if (it == host::files.end()) return -1; long n = (long) it->second.size() - at; if (n < 0) return 0; if (n > count) n = count; memcpy(to, it->second.data() + at, n); return (int) n; }
bool write(const char *f, const uint8_t *from, int size) { host::files[f].assign(from, from + size); return true; }
bool append(const char *f, const uint8_t *from, int size) { auto &v = host::files[f]; v.insert(v.end(), from, from + size); return true; }
bool rename(const char *from, const char *to) { auto it = host::files.find(from); if (it == host::files.end()) return false; host::files[to] = it->second; host::files.erase(from); return true; }
void remove(const char *f) { host::files.erase(f); }
void format() { host::files.clear(); }
}  // namespace board
