// The settings the panel keeps, by name, in a small file of its own (copied from the sister project Tidepool, where it has kept
// settings across many versions): erasing everything after a countdown, and the check that the second core still draws. Nothing of
// Arduino or ESPHome is included here, so that a computer compiles and tests it (test/core.cpp).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace esphome {
namespace artpanel {

/** A setting that the panel keeps. Numbers outside least..most are not believed. */
struct Setting { const char *name; bool text; float usual = 0, least = 0, most = 0; };
/** Every setting, under the name that stands in the file. A name never changes its meaning: a new meaning gets a new name, and a name that is
 *  no longer used is left out here and then travels along unread. Texts of a select are kept as the option is spelled in panel.yaml. */
inline constexpr Setting SETTINGS[] = {
  {"clock-player", true}, {"player", true}, {"home-assistant", true},  // the media player's entity ID, and how the panel reaches Home Assistant (http://...:8123; empty: guessed from where it connects from)
  {"lit", false, 1, 0, 1}, {"brightness", false, 50, 0, 100}, {"auto-brightness", false, 0, 0, 1}, {"least-brightness", false, 8, 1, 100},
  {"face", true}, {"layout", true}, {"over-layout", true}, {"over-face", true}, {"clock-backdrop", true}, {"clock-always", false, 0, 0, 1}, {"hours24", false, 1, 0, 1}, {"clock-color", true},
  {"idle", true}, {"paused", true}, {"words", false, 1, 0, 1}, {"progress", false, 0, 0, 1}, {"fade", false, 800, 0, 5000},
  {"night", true}, {"night-from", false, 1320, 0, 1439}, {"night-to", false, 420, 0, 1439}, {"night-does", true}, {"night-brightness", false, 10, 1, 100}, {"night-light", false, 3, 0, 100},
  {"red-gain", false, 100, 50, 100}, {"green-gain", false, 100, 50, 100}, {"blue-gain", false, 100, 50, 100},
  {"saturation", false, 120, 50, 200}, {"fit", true}, {"keys-control", false, 1, 0, 1}, {"local-api", false, 1, 0, 1}, {"pushed-for", false, 30, 0, 86400},
  {"updates", true},  // where newer versions are announced: the address of a manifest, empty for nowhere
  {"joined", false, 0, 0, 1},  // 1 once the panel has been on Wi-Fi under this firmware (panel.cpp, work)
  {"freezes", false, 0, 0, 100000},  // how often the panel restarted because the picture stood still
  {"source", true}, {"spotify-client", true}, {"spotify-token", true}, {"check-certificates", false, 1, 0, 1},  // Spotify (spotify.cpp); the token is the refresh token, as the setup site got it: never logged, never an entity's state
  {"hotspot", false, 1, 0, 1}, {"hotspot-password", true},  // 0: the panel's own network was turned off with the volume keys; the password this panel made for it (hotspot.h)
};

/** The settings as one small text file: a first line "panel-settings 1", then "name=value" for each setting that was ever changed. Only what
 *  differs from the usual is kept: what was never touched follows the usual of a newer version. What a version does not know it writes back unchanged. */
class Settings {
 public:
  static constexpr int COUNT = sizeof SETTINGS / sizeof *SETTINGS, LONGEST = 400, VERSION = 1;
  Settings() { for (int i = 0; i < COUNT; i++) usual_[i] = SETTINGS[i].usual; }
  static int find(const char *name, size_t length) { for (int i = 0; i < COUNT; i++) if (strlen(SETTINGS[i].name) == length && !memcmp(SETTINGS[i].name, name, length)) return i; return -1; }
  static int find(const char *name) { return find(name, strlen(name)); }
  /** What it is now: as kept, or the usual. NAN and an empty text for a name that does not exist. */
  float number(const char *name) const { const int i = find(name); return i < 0 || SETTINGS[i].text ? NAN : has_[i] ? number_[i] : usual_[i]; }
  std::string text(const char *name) const { const int i = find(name); return i < 0 || !SETTINGS[i].text ? std::string() : has_[i] ? text_[i] : usualText_[i]; }
  bool has(const char *name) const { const int i = find(name); return i >= 0 && has_[i]; }
  void usually(const char *name, float v) { const int i = find(name); if (i >= 0 && !SETTINGS[i].text) usual_[i] = v; }
  void usually(const char *name, const std::string &v) { const int i = find(name); if (i >= 0 && SETTINGS[i].text) usualText_[i] = clean(v); }
  /** True when this changed something, so that the file has to be written. A number that is not believed changes nothing. */
  bool set(const char *name, float v) {
    const int i = find(name); if (i < 0 || SETTINGS[i].text || !believed(i, v) || same(v, has_[i] ? number_[i] : usual_[i])) return false; number_[i] = v; has_[i] = true; return true;
  }
  bool set(const char *name, const std::string &v) {
    const int i = find(name); if (i < 0 || !SETTINGS[i].text) return false; const std::string t = clean(v); if (t == (has_[i] ? text_[i] : usualText_[i])) return false; text_[i] = t; has_[i] = true; return true;
  }
  /** Takes over a file. False when it is not a file of settings at all; a line that makes no sense is left out and the others still count. */
  bool read(const char *file, size_t size) {
    static const char HEAD[] = "panel-settings "; const size_t head = sizeof HEAD - 1; if (size < head || memcmp(file, HEAD, head)) return false;
    const char *p = static_cast<const char *>(memchr(file, '\n', size)), *const end = file + size; other_.clear();
    while (p && p < end) {
      const char *line = p + 1, *stop = static_cast<const char *>(memchr(line, '\n', end - line)); p = stop; if (!stop) stop = end; if (stop > line && stop[-1] == '\r') stop--;
      const char *is = static_cast<const char *>(memchr(line, '=', stop - line)); if (!is || is == line) continue; const int i = find(line, is - line); const std::string value(is + 1, stop - is - 1);
      if (i < 0) { if (other_.size() + (stop - line) + 1 <= OTHER) other_.append(line, stop - line).push_back('\n'); continue; }  // of another version
      if (SETTINGS[i].text) { text_[i] = clean(value); has_[i] = true; continue; }
      char *rest; const float v = strtof(value.c_str(), &rest); if (rest == value.c_str() || *rest || !believed(i, v)) continue; number_[i] = v; has_[i] = true;
    }
    return true;
  }
  std::string write() const {
    std::string all = "panel-settings " + std::to_string(VERSION) + "\n"; char number[24];
    for (int i = 0; i < COUNT; i++) if (has_[i]) { all += SETTINGS[i].name; all += '='; if (SETTINGS[i].text) all += text_[i]; else { snprintf(number, sizeof number, "%.7g", (double) number_[i]); all += number; } all += '\n'; }
    return all + other_;
  }

 private:
  static constexpr size_t OTHER = 512;
  static bool same(float a, float b) { return a == b || (std::isnan(a) && std::isnan(b)); }
  static bool believed(int i, float v) { return v >= SETTINGS[i].least && v <= SETTINGS[i].most; }
  /** One line and not too long: a text must not be able to start a line of its own. */
  static std::string clean(const std::string &v) { std::string t = v.substr(0, LONGEST); for (char &c : t) if (static_cast<unsigned char>(c) < 32) c = ' '; return t; }
  float number_[COUNT]{}, usual_[COUNT]; std::string text_[COUNT], usualText_[COUNT], other_; bool has_[COUNT]{};
};

/** Erasing everything, so that it cannot happen by accident. It begins when the button in Home Assistant is pressed, or when both brightness keys
 *  have been down for HOLD; then the LEDs count down for COUNT. Letting go of the keys stops it, and after the button any key on the panel or a
 *  second press does. */
struct Erase {
  static constexpr uint32_t HOLD = 1500, COUNT = 10000;
  bool counting = false, byKeys = false, held = false, done = false; uint32_t since = 0;
  /** Called for every picture. Returns the seconds to show while it counts, 0 when nothing is going on, and -1 once, when everything is to be erased now. */
  int step(bool asked, bool both, bool other, uint32_t now) {
    if (done) return 0;
    if (!counting) {
      if (asked) { counting = true; byKeys = false; since = now; } else if (!both) held = false; else if (!held) { held = true; since = now; } else if (now - since >= HOLD) { counting = byKeys = true; since = now; }
      return counting ? (int) (COUNT / 1000) : 0;
    }
    if (byKeys ? !both : asked || other || both) { counting = held = false; return 0; }
    const uint32_t gone = now - since; if (gone >= COUNT) { counting = false; done = true; return -1; } return (int) ((COUNT - gone + 999) / 1000);
  }
};

/** The second core marks every picture with the time; true when the last mark is older than limit. */
inline bool frozen(uint32_t now, uint32_t mark, uint32_t limit) { return (int32_t) (now - mark) > (int32_t) limit; }

/** Whether minute `now` of the day (0..1439) lies in the night from `from` to `to`, which may pass midnight. from == to: never. */
inline bool atNight(int now, int from, int to) { return from == to ? false : from < to ? now >= from && now < to : now >= from || now < to; }

/** How bright the LEDs are for a room this light (0..100 on the eye's scale, NAN when the board cannot tell): `most` in a lit room and down
 *  to `least` in a dark one, in between along the eye's scale. */
inline float roomBrightness(float room, float least, float most) {
  if (std::isnan(room)) return most;
  const float t = room < 5 ? 0 : room > 45 ? 1 : (room - 5) / 40; return least + (most - least) * t;
}

}  // namespace artpanel
}  // namespace esphome
