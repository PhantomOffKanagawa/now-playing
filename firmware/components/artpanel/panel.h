// The panel, whatever board it has: what it keeps, its keys, the handing over of pictures between the two cores, and the loop on the
// second core that draws. Nothing of ESPHome, Arduino or a board's driver is included here or in panel.cpp: the hardware comes through
// board.h, and the firmware around it through three functions that artpanel.cpp fills in (restart, forget, said).
#pragma once
#include <cstring>
#include <string>
#include "hotspot.h"
#include "screen.h"
#include "settings.h"

namespace esphome {
namespace artpanel {

/** The keys of the Cosmic Unicorn, one bit each, as board::keys() reports them. */
enum : uint32_t { KEY_A = 1, KEY_B = 2, KEY_C = 4, KEY_D = 8, KEY_SLEEP = 16, KEY_BRIGHTER = 32, KEY_DARKER = 64, KEY_LOUDER = 128, KEY_QUIETER = 256 };

/** The second core draws, the first one runs the firmware and tells it what to draw. What is handed over is taken between two pictures. */
class Panel {
 public:
  virtual ~Panel() = default;
  /** On the first core. start: once, before anything else; it reads what was kept and starts the second core. work: again and again; net
   *  says how the panel stands with Wi-Fi, for what the LEDs show about its own network. stop: before a restart or a new version. */
  void start(); void work(Net net); void stop();

  // ---- pictures, from the first core. False: the second core has not taken the last one yet; try again a moment later.
  bool cover(const uint8_t *rgb) { return hand(rgb, 1); }
  bool image(const uint8_t *rgb, bool fade) { return hand(rgb, fade ? 3 : 2); }
  /** Words that pass once along the bottom; empty stops them. */
  void words(const std::string &text);
  /** What the screen shows (decide() in screen.h). */
  void scene(const Scene &s) { seq_ = seq_ + 1; fence(); scene_ = s; fence(); seq_ = seq_ + 1; }
  /** How bright the LEDs are, 0 off .. 1, after night and the room's light. */
  void level(float v) { level_ = v; }
  /** A short notice in the middle of the LEDs, such as the volume, for `ms`. */
  void notice(const char *one, const char *two, uint32_t ms);
  /** The last picture that was drawn, for whoever asks the local API. */
  const uint8_t *shown() const { return shown_; }

  /** Which keys were pressed since the last time (KEY_*). A volume key on a panel on Wi-Fi is one press; off Wi-Fi the volume keys belong to the panel's own network. */
  uint32_t keys() { uint32_t k = 0; while (keysOut_ != keysIn_) { k |= pressed_[keysOut_ & 15]; keysOut_ = keysOut_ + 1; } return k; }
  /** Everything is erased after a countdown on the LEDs: Wi-Fi, the key of Home Assistant and all settings. Asked again while it counts, it stops. */
  void erase() { erase_ = true; }

  // ---- settings (settings.h): kept in a file by name, never in ESPHome's own block, where a new version would move them. keep() is what an
  // entity calls when it changes; until recall(), which on_boot calls, nothing is kept: every entity first reports the value it is made with.
  void recall() { recalled_ = true; }
  bool recalled() const { return recalled_; }
  void keep(const char *name, float v) { if (recalled_ && kept_.set(name, v)) keptAt_ = board_millis() | 1; }
  void keep(const char *name, const std::string &v) { if (recalled_ && kept_.set(name, v)) keptAt_ = board_millis() | 1; }
  float kept(const char *name) const { return kept_.number(name); }
  std::string kept_text(const char *name) const { return kept_.text(name); }
  void usually(const char *name, float v) { kept_.usually(name, v); }
  void usually(const char *name, const std::string &v) { kept_.usually(name, v); }
  /** How often the panel restarted itself because the picture stood still. */
  float freezes() const { return kept_.number("freezes"); }
  /** While a new version is written the first core is held up again and again; that is not a picture that stands still. */
  void updating(bool on) { updating_ = on; }
  bool updating() const { return updating_; }

  // ---- the panel's own network (hotspot.h)
  /** Before start(): its name, and the password that the build was given for it; without one the panel makes its own at the first start. */
  void hotspot(const std::string &name, const std::string &given) { snprintf(network_, sizeof network_, "%s", name.c_str()); snprintf(pass_, sizeof pass_, "%s", given.c_str()); }
  /** For the firmware's Wi-Fi and for the LEDs only: never write it to the log or show it in Home Assistant. */
  const char *hotspot_password() const { return pass_; }
  bool hotspot_allowed() const { return kept_.number("hotspot") > 0; }
  /** What the volume keys ask of the firmware's Wi-Fi, once for each time: open the network now, allow it again, or close it. */
  int hotspot_asked() { const int ask = ask_; if (!ask || !recalled_) return 0; ask_ = 0; keep("hotspot", ask != HotspotShow::CLOSE); return ask; }
  const char *hotspot_now() const { const Net net = (Net) net_; return !hotspot_allowed() ? "off by the keys" : net == OPEN_NEW || net == OPEN_LOST ? "open" : "opens when Wi-Fi is lost"; }

  // ---- how it is
  float fps() const { return fps_; }
  /** How light the room is, 0 to 100 on the eye's scale (every doubling of light adds the same), smoothed; NAN without a sensor. */
  float room_light() const { const float v = glow_; return v < 0 ? NAN : 100 * logf(1 + v * 4095) / logf(4096); }
  /** Milliseconds of work for one picture, on average and at most. */
  float work_ms() const { return work_; }
  float most_ms() const { return most_; }

  /** On the second core (board::run). */
  void begin(); void turn();

 protected:
  virtual void restart() = 0; virtual void forget() = 0; virtual void said(char level, const char *text) = 0;
  void log(char level, const char *format, ...) __attribute__((format(printf, 3, 4)));
  static uint32_t board_millis();
  void read_settings(); void write_settings(); void wipe(); void secret(); bool notify(uint8_t *rgb);
  bool hand(const uint8_t *rgb, uint8_t kind) { if (box_) return false; memcpy(inbox_, rgb, BYTES); fence(); box_ = kind; return true; }

  Settings kept_; uint32_t keptAt_ = 0; bool recalled_ = false, wiped_ = false, updating_ = false;
  /** Between the two cores without atomics, which the chip's cores do not have: one writes and the other reads each of these, and a barrier keeps the order. */
  static void fence() { __sync_synchronize(); }
  Screen screen_; Scene scene_; volatile uint32_t seq_ = 0;
  uint8_t inbox_[BYTES], shown_[BYTES]; volatile uint8_t box_ = 0;
  char wordsIn_[200] = ""; volatile bool wordsNew_ = false;
  char note_[2][16] = {"", ""}; volatile uint32_t noteUntil_ = 0;
  volatile uint16_t pressed_[16]{}; volatile uint8_t keysIn_ = 0, keysOut_ = 0;  // keys pressed on the second core, read on the first
  volatile bool erase_ = false, wipe_ = false; volatile uint8_t net_ = ALONE, ask_ = 0; volatile uint32_t mark_ = 0;
  volatile float level_ = .5f, fps_ = 0, glow_ = -1, work_ = 0, most_ = 0;
  /** The panel's own network: its name, its password and the two lines the LEDs show of it, the code that joins it, and what the LEDs show now. */
  char network_[33]{}, pass_[64]{}, shownName_[33]{}, one_[32]{}, two_[32]{}, hint_[112]{}, lost_[80]{}; Qr code_; bool coded_ = false; HotspotShow show_;
};

}  // namespace artpanel
}  // namespace esphome
