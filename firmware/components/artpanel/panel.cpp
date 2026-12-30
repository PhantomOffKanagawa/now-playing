// The second core's loop, which draws about 60 pictures a second whatever the first core is busy with (a cover that is fetched and
// decoded, Home Assistant, a file being written), and what the first core keeps. Adapted from the sister project Tidepool.
#include "panel.h"
#include <cstdarg>
#include <cstdio>
#include "board.h"

namespace esphome {
namespace artpanel {

static Panel *self;
static const char *const KEPT = "/settings", *const NEXT = "/settings.new";
uint32_t Panel::board_millis() { return board::millis(); }

void Panel::log(char level, const char *format, ...) { char text[160]; va_list more; va_start(more, format); vsnprintf(text, sizeof text, format, more); va_end(more); said(level, text); }

void Panel::start() {
  read_settings(); secret(); mark_ = board::millis(); self = this;
  board::run([] { self->begin(); }, [] { self->turn(); });
}

void Panel::read_settings() {
  std::string all(4096, 0); const int size = board::read(KEPT, (uint8_t *) all.data(), (int) all.size());
  if (size >= 0) kept_.read(all.data(), size);
}
/** Written beside the file and then put in its place in one step: a power cut leaves the old file or the new one, never half of one. */
void Panel::write_settings() {
  keptAt_ = 0; if (wiped_) return; const std::string all = kept_.write();
  if (!board::write(NEXT, (const uint8_t *) all.data(), (int) all.size()) || !board::rename(NEXT, KEPT)) { board::remove(NEXT); log('W', "The settings could not be kept"); return; }
  log('D', "Kept the settings: %d bytes", (int) all.size());
}

/** The password of the panel's own network: the one the build was given, else the one this panel made, else a new one, which is then kept. */
void Panel::secret() {
  if (!pass_[0]) {
    const std::string kept = kept_.text("hotspot-password");
    if (ownPassword(kept.c_str())) snprintf(pass_, sizeof pass_, "%s", kept.c_str()); else { makePassword(pass_, board::random); kept_.set("hotspot-password", std::string(pass_)); keptAt_ = board::millis() | 1; }
  }
  snprintf(shownName_, sizeof shownName_, "%s", network_); for (char &c : shownName_) c = (char) toupper((unsigned char) c);
  const Glyph *font = Font::get().table();
  const bool said = passLines(font, W, pass_, one_, two_); char join[Qr::MOST + 2]; coded_ = joinText(join, sizeof join, network_, pass_) > 0 && code_.make(join);
  snprintf(hint_, sizeof hint_, said ? "NO WI-FI - JOIN %s - PASSWORD %s%s" : "NO WI-FI - JOIN %s - THE PASSWORD IS %s %s", shownName_, one_, two_);
  lostWords(lost_, sizeof lost_, shownName_);
}

/** Wi-Fi, the key of Home Assistant, every setting and the idle picture; then a restart, into the panel's own network. */
void Panel::wipe() { wiped_ = true; log('W', "Erasing Wi-Fi and settings"); board::format(); forget(); restart(); }

void Panel::work(Net net) {
  // A panel that has never been on Wi-Fi under this firmware (just installed, perhaps over another one that left a saved network behind)
  // shows how to set it up as soon as its own network opens, as a new panel does, instead of waiting for a network it may never reach.
  if (net == JOINED && kept_.number("joined") <= 0 && kept_.set("joined", 1)) keptAt_ = board::millis() | 1;
  if (net == OPEN_LOST && kept_.number("joined") <= 0) net = OPEN_NEW;
  net_ = net;
  if (keptAt_ && board::millis() - keptAt_ > 3000) write_settings();  // once it has been still for a moment, as a slider sends many
  if (wipe_ && !wiped_) wipe();
  // The chip's own watchdog sees only this core. A second core that has not drawn for 15 seconds is restarted from here.
  if (!updating_ && !wiped_ && frozen(board::millis(), mark_, 15000)) { log('E', "The picture stands still: restarting"); kept_.set("freezes", kept_.number("freezes") + 1); write_settings(); wiped_ = true; restart(); }
}
void Panel::stop() { if (keptAt_ && !wiped_) write_settings(); }

void Panel::words(const std::string &text) {
  for (uint32_t t = board::millis(); wordsNew_ && board::millis() - t < 50;) board::wait(2);
  snprintf(wordsIn_, sizeof wordsIn_, "%s", text.c_str()); fence(); wordsNew_ = true;
}
void Panel::notice(const char *one, const char *two, uint32_t ms) {
  noteUntil_ = 0; fence(); snprintf(note_[0], sizeof note_[0], "%s", one); snprintf(note_[1], sizeof note_[1], "%s", two ? two : ""); fence(); noteUntil_ = (board::millis() + ms) | 1;
}

/** One of the screens about the panel's own network, in place of the picture. */
bool Panel::notify(uint8_t *rgb) {
  static const char *const OFF[] = {"HOTSPOT", "OFF"}, *const STAYS[] = {"HOTSPOT", "OFF", "WI-FI", "STAYS ON"}, *const SET[] = {"WI-FI", "IS SET UP"}; const Glyph *font = Font::get().table();
  switch (show_.screen) {
    case HotspotShow::TEXT: return passwordScreen(rgb, W, H, font, shownName_, one_, two_, show_.aside(board::millis()));
    case HotspotShow::CODE: return codeScreen(rgb, W, H, code_);
    case HotspotShow::OFF: artpanel::notice(rgb, W, H, font, OFF, 2); break;
    case HotspotShow::STAYS: artpanel::notice(rgb, W, H, font, STAYS, 4); break;
    case HotspotShow::SET: artpanel::notice(rgb, W, H, font, SET, 2); break;
    default: return false;
  }
  return true;
}

void Panel::begin() { board::begin(); }

void Panel::turn() {
  const uint32_t began = board::millis(); mark_ = began;
  if (wipe_) { board::dark(); board::wait(30); return; }  // everything is being erased
  static uint32_t held = 0, told = began, frames = 0, busy = 0, longest = 0, repeatAt = 0; static bool off = false;
  // Keys: a press is reported once; the brightness keys repeat while held, so that holding one walks the brightness.
  const uint32_t down = board::keys(); uint32_t hit = down & ~held; held = down;
  const bool both = (down & (KEY_BRIGHTER | KEY_DARKER)) == (KEY_BRIGHTER | KEY_DARKER);
  if (both) hit &= ~(KEY_BRIGHTER | KEY_DARKER); else if (down & (KEY_BRIGHTER | KEY_DARKER)) { if (hit & (KEY_BRIGHTER | KEY_DARKER)) repeatAt = began + 400; else if ((int32_t) (began - repeatAt) >= 0) { hit |= down & (KEY_BRIGHTER | KEY_DARKER); repeatAt = began + 150; } }
  // While the password or the code shows, the brightness keys change how bright that is.
  const int brighter = show_.words() ? (hit & KEY_BRIGHTER ? 1 : 0) - (hit & KEY_DARKER ? 1 : 0) : 0; if (show_.words()) hit &= ~(KEY_BRIGHTER | KEY_DARKER);
  static Erase erase; const bool asked = erase_; if (asked) erase_ = false;
  const int left = erase.step(asked, both, hit & (KEY_A | KEY_B | KEY_C | KEY_D | KEY_SLEEP), began); if (left < 0) { wipe_ = true; return; }
  // The volume keys: on Wi-Fi they are the player's volume; off it they belong to the panel's own network (hotspot.h). Both held turn that network off either way.
  static HotspotKeys volume; const Net net = (Net) net_; int vk = volume.step(down & KEY_LOUDER, down & KEY_QUIETER, both || left != 0, began);
  if (net == JOINED && (vk == HotspotKeys::TEXT || vk == HotspotKeys::CODE)) { hit |= vk == HotspotKeys::TEXT ? KEY_LOUDER : KEY_QUIETER; vk = HotspotKeys::NONE; }
  else hit &= ~(KEY_LOUDER | KEY_QUIETER);
  if (const int ask = show_.step(net, vk, coded_, began, brighter); ask) ask_ = (uint8_t) ask;
  if (hit & 0x1ff && left == 0) { pressed_[keysIn_ & 15] = (uint16_t) hit; fence(); keysIn_ = keysIn_ + 1; }
  // What the first core handed over.
  if (box_) { fence(); if (box_ == 1) screen_.cover(inbox_, began); else screen_.image(inbox_, began, box_ == 3); fence(); box_ = 0; }
  if (wordsNew_) { fence(); if (wordsIn_[0]) screen_.words(wordsIn_, began); else screen_.stopWords(); fence(); wordsNew_ = false; }
  Scene scene; for (int tries = 0; tries < 8; tries++) { const uint32_t a = seq_; fence(); scene = scene_; fence(); if (!(a & 1) && a == seq_) break; }
  // The picture: a screen about the panel's own network, or what the first core wants, with what passes over it.
  scene.noWifi = net == OPEN_NEW || net == OPEN_LOST;
  static FramePixels out; const bool screen = show_.screen != HotspotShow::PICTURE; const bool drawn = screen && notify(out);
  if (!drawn) screen_.render(scene, began, out);
  if (drawn && show_.words()) keyHint(out, W, H, board::beside(KEY_BRIGHTER), board::beside(KEY_DARKER), began);
  static uint32_t opened = 0;
  if (drawn || (net != OPEN_NEW && net != OPEN_LOST)) opened = 0;
  else {
    if (!opened) opened = began | 1;
    openSign(out, W, H);
    if (const int shift = hintShift(began - opened); shift >= 0 && hint_[0]) { const char *words = net == OPEN_LOST ? lost_ : hint_; const int x = DESIGN - shift; if (x + Font::get().width(words) >= 0) { Screen::shade(out, 0, DESIGN - 7, DESIGN, 7, .28f); static const uint8_t WHITE[3] = {255, 255, 255}; Screen::text(out, words, x, DESIGN - 6, WHITE); } }
  }
  if (noteUntil_ && (int32_t) (noteUntil_ - began) > 0) { Screen::shade(out, 0, 9, DESIGN, 14, .15f); static const uint8_t WHITE[3] = {255, 255, 255}; Screen::centered(out, note_[0], note_[1][0] ? 10 : 13, WHITE); if (note_[1][0]) Screen::centered(out, note_[1], 17, WHITE); }
  if (left > 0) { Screen::dim(out, .15f); for (int i = 0; i < W * H; i++) out[i * 3] = (uint8_t) (out[i * 3] / 2 + 60); static const uint8_t WHITE[3] = {255, 255, 255}; char s[12]; snprintf(s, sizeof s, "%d", left); Screen::centered(out, "ERASE", 4, WHITE); Screen::centered(out, s, 16, WHITE); }
  // How bright: as set, except for a screen a key asked for, which shows on a dark panel too.
  const float set = level_; float light = set;
  if (left > 0) light = fmaxf(set, .5f); else if (screen && (set > 0 || show_.byKey)) light = show_.words() ? show_.light(began) : fmaxf(set, .5f);
  scene.balance.apply(out);
  // The local snapshot must never include a setup password, a QR code or the scrolling setup hint.
  if (light <= 0 || screen || scene.noWifi) memset(shown_, 0, BYTES);
  else memcpy(shown_, out, BYTES);
  if (light <= 0) { if (!off) board::dark(); off = true; board::wait(30); return; }
  off = false; board::brightness(light); board::show(out);
  { const float seen = board::light(), had = glow_; glow_ = seen < 0 ? -1 : had < 0 ? seen : had + (seen - had) * .02f; }
  const uint32_t took = board::millis() - began; busy += took; if (took > longest) longest = took; frames++;
  if (began - told > 5000) { fps_ = frames * 1000.f / (began - told); work_ = frames ? (float) busy / frames : 0; most_ = (float) longest; told = began; frames = busy = longest = 0; }
  if (took < 16) board::wait(16 - took);  // about 60 pictures a second, and the rest of the time for the driver of the LEDs
}

}  // namespace artpanel
}  // namespace esphome
