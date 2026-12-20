// What the LEDs show, picture by picture: the cover with a crossfade to the next one, the clock faces, the title that passes once,
// the progress bar, the picture for when nothing plays, and dimming. The second core calls Screen::render about 60 times a second
// and sends the result to the LEDs; what it should show comes from the first core as a Scene. Nothing of Arduino, ESPHome or the
// board is included, so that a computer draws exactly the same pictures (tools/preview.cpp, test/core.cpp).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "color.h"
#include "font.h"

namespace esphome {
namespace artpanel {

/** The clock designs. */
enum class Face : uint8_t { LARGE, STACKED, RING, ANALOG, PLAIN, CORNER, BAR, COUNT };
inline const char *faceName(Face f) { static const char *const N[] = {"large", "stacked", "ring", "analog", "plain analog", "corner", "bar"}; return (int) f < (int) Face::COUNT ? N[(int) f] : "large"; }
/** The face a setting names; `usual` for a name that is none. */
inline Face faceOf(const char *name, Face usual) { for (int i = 0; i < (int) Face::COUNT; i++) if (!strcmp(name, faceName((Face) i))) return (Face) i; return usual; }
/** What makes the clock readable on top of a cover: a dark plate behind it (as light as today, or darker), a dark outline or shadow
 *  around its dots, or nothing. The analog faces take a plate or nothing: their soft lines have no outline. */
enum class Backdrop : uint8_t { PLATE, DARK_PLATE, OUTLINE, SHADOW, NONE, COUNT };
inline const char *backdropName(Backdrop b) { static const char *const N[] = {"plate", "dark plate", "outline", "shadow", "none"}; return (int) b < (int) Backdrop::COUNT ? N[(int) b] : "plate"; }
inline Backdrop backdropOf(const char *name) { for (int i = 0; i < (int) Backdrop::COUNT; i++) if (!strcmp(name, backdropName((Backdrop) i))) return (Backdrop) i; return Backdrop::PLATE; }

/** What fills the LEDs underneath everything else. */
enum class Base : uint8_t { COVER, IMAGE, CLOCK, DARK };

/** The time as the clock shows it, already in the panel's time zone. */
struct Time { bool valid = false; int hour = 0, minute = 0, second = 0, weekday = 0 /* 0 is Sunday */, day = 1, month = 1; };

/** Everything the second core needs to draw a picture, decided by the first one (see decide()). Copied whole between the cores. */
struct Scene {
  Base base = Base::CLOCK;
  /** A clock face over the cover or the image, or none. */
  bool clockOver = false;
  Face face = Face::LARGE, overFace = Face::CORNER;
  /** What is behind or around the clock when it is over a picture. */
  Backdrop backdrop = Backdrop::PLATE;
  bool hours24 = true;
  /** 0..1: how bright the picture is drawn, on top of the LEDs' own brightness (a paused cover is dimmer). */
  float level = 1;
  /** 0..1 of the track for the progress bar, negative for none. */
  float progress = -1;
  uint8_t clockColor[3] = {255, 255, 255}, barColor[3] = {255, 255, 255};
  Time time;
  /** The panel is not on Wi-Fi and has opened its own network: a clock without time says so instead of showing dashes. Set by the
   *  second core from what the first one says about the network (panel.cpp), not by decide(). */
  bool noWifi = false;
  /** How long a crossfade takes, in ms; 0: none. */
  uint16_t fade = 800;
};

/** What the first core knows, to decide the Scene. */
struct State {
  bool playing = false, paused = false, haveCover = false, haveImage = false, pushed = false, night = false;
  enum Idle : uint8_t { IDLE_CLOCK, IDLE_IMAGE, IDLE_COVER, IDLE_DARK } idle = IDLE_CLOCK;
  enum Paused : uint8_t { PAUSED_COVER, PAUSED_COVER_CLOCK, PAUSED_DIM, PAUSED_CLOCK } whenPaused = PAUSED_COVER_CLOCK;
  enum Night : uint8_t { NIGHT_DIM, NIGHT_CLOCK, NIGHT_DARK } atNight = NIGHT_DIM;
  /** A small clock over the cover while it plays. */
  bool clockAlways = false;
};

/** The base and the overlays for a state. Pure, so that a test can go through every case. */
inline void decide(const State &s, Scene &scene) {
  scene.clockOver = false; scene.level = 1;
  if (s.pushed && s.haveCover) scene.base = Base::COVER;
  else if (s.playing && s.haveCover) { scene.base = Base::COVER; scene.clockOver = s.clockAlways; }
  else if (s.paused && s.haveCover) {
    switch (s.whenPaused) {
      case State::PAUSED_COVER: scene.base = Base::COVER; scene.clockOver = s.clockAlways; break;
      case State::PAUSED_COVER_CLOCK: scene.base = Base::COVER; scene.clockOver = true; break;
      case State::PAUSED_DIM: scene.base = Base::COVER; scene.level = .35f; scene.clockOver = s.clockAlways; break;
      default: scene.base = Base::CLOCK;
    }
  } else {
    switch (s.idle) {
      case State::IDLE_IMAGE: scene.base = s.haveImage ? Base::IMAGE : Base::CLOCK; break;
      case State::IDLE_COVER: scene.base = s.haveCover ? Base::COVER : Base::CLOCK; scene.level = .35f; break;
      case State::IDLE_DARK: scene.base = Base::DARK; break;
      default: scene.base = Base::CLOCK;
    }
  }
  if (s.night && s.atNight != State::NIGHT_DIM && !s.pushed) { scene.base = s.atNight == State::NIGHT_DARK ? Base::DARK : Base::CLOCK; scene.clockOver = false; scene.level = 1; }
  if (scene.base != Base::COVER || s.pushed || !(s.playing || s.paused)) scene.progress = -1;
}

/** Draws pictures. All of it belongs to the second core; the first core hands over through Panel (panel.h). */
class Screen {
 public:
  Screen() { memset(cover_, 0, sizeof cover_); memset(image_, 0, sizeof image_); memset(shown_, 0, sizeof shown_); memset(from_, 0, sizeof from_); }

  /** A new cover: the picture fades over to it. */
  void cover(const uint8_t *rgb, uint32_t now) { memcpy(cover_, rgb, BYTES); change(now); }
  /** The next frame of the idle picture: no fade between frames of an animation, but `fade` for a new picture. */
  void image(const uint8_t *rgb, uint32_t now, bool fade) { memcpy(image_, rgb, BYTES); if (fade) change(now); }
  /** Words that pass once along the bottom, such as "TITLE - ARTIST". */
  void words(const char *text, uint32_t now) { plainText(text, words_, sizeof words_); wordsAt_ = now; }
  void stopWords() { words_[0] = 0; }
  bool wordsPassing() const { return words_[0] != 0; }
  /** The last picture that was drawn. */
  const uint8_t *shown() const { return shown_; }

  /** One picture for the LEDs into `out` (BYTES). */
  void render(const Scene &scene, uint32_t now, uint8_t *out) {
    // Another base than before fades over, as a new cover does.
    if (scene.base != base_ || scene.clockOver != over_) { if (started_) change(now); base_ = scene.base; over_ = scene.clockOver; }
    started_ = true;
    switch (scene.base) {
      case Base::COVER: memcpy(out, cover_, BYTES); break;
      case Base::IMAGE: memcpy(out, image_, BYTES); break;
      default: memset(out, 0, BYTES);
    }
    if (scene.level < 1) dim(out, scene.level);
    if (scene.base == Base::CLOCK) clock(out, scene.face, scene, false, now);
    else if (scene.clockOver && !(words_[0] && (scene.overFace == Face::CORNER || scene.overFace == Face::BAR))) clock(out, scene.overFace, scene, true, now);  // the words take the bottom while they pass
    if (scene.progress >= 0) bar(out, scene.progress, scene.barColor);
    // The crossfade, in linear light: from what was shown when the change came to what is drawn now.
    if (fading_ && scene.fade && now - fadeAt_ < scene.fade) {
      const float t = ease((float) (now - fadeAt_) / scene.fade); const Linear &L = Linear::get();
      for (int i = 0; i < BYTES; i++) out[i] = L.to8[(int) (L.from8[from_[i]] + (L.from8[out[i]] - L.from8[from_[i]]) * t)];
    } else fading_ = false;
    passWords(out, now);
    memcpy(shown_, out, BYTES);
  }

  // ---- drawing, also for the notices of the panel (panel.cpp) ----
  /** Text in the small font with its top left at x, y. */
  static void text(uint8_t *rgb, const char *s, int x, int y, const uint8_t c[3]) {
    const Font &f = Font::get();
    for (; *s; x += f[*s].w + 1, s++) { const Glyph &g = f[*s]; for (int j = 0; j < 5; j++) for (int i = 0; i < g.w; i++) if (g.row[j] >> (g.w - 1 - i) & 1) dot(rgb, x + i, y + j, c); }
  }
  /** Text in the middle of a line, shifted by dx. */
  static void centered(uint8_t *rgb, const char *s, int y, const uint8_t c[3], int dx = 0) { text(rgb, s, (W - Font::get().width(s)) / 2 + dx, y, c); }
  static void dot(uint8_t *rgb, int x, int y, const uint8_t c[3]) { if (c && x >= 0 && x < W && y >= 0 && y < H) memcpy(rgb + (y * W + x) * 3, c, 3); }
  /** Darkens a rectangle to `keep` of its light, for a plate behind letters. */
  static void shade(uint8_t *rgb, int x, int y, int w, int h, float keep) {
    const Linear &L = Linear::get(); const int k = (int) (keep * 256);
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (i >= 0 && i < W && j >= 0 && j < H) for (int c = 0; c < 3; c++) { uint8_t &v = rgb[(j * W + i) * 3 + c]; v = L.to8[L.from8[v] * k >> 8]; }
  }
  static void dim(uint8_t *rgb, float level) { const Linear &L = Linear::get(); const int k = (int) (level * 256); for (int i = 0; i < BYTES; i++) rgb[i] = L.to8[L.from8[rgb[i]] * k >> 8]; }

  /** The hour and minute as text, "9:05" or "21:05". */
  static void hhmm(const Time &t, bool h24, char *out, size_t room) { const int h = h24 ? t.hour : (t.hour + 11) % 12 + 1; snprintf(out, room, "%d:%02d", h % 100, t.minute % 100); }

  /** A clock face. over: on top of a picture, so it gets the scene's backdrop. */
  static void clock(uint8_t *rgb, Face face, const Scene &s, bool over, uint32_t now = 0) {
    const Time &t = s.time; const uint8_t *c = s.clockColor; char hm[8];
    if (!t.valid) { if (!over) noTime(rgb, s.noWifi, now); return; }
    hhmm(t, s.hours24, hm, sizeof hm); const Backdrop b = over ? s.backdrop : Backdrop::NONE;
    switch (face) {
      case Face::CORNER: { const int w = Font::get().width(hm), x = W - w - 1, y = H - 6; plate(rgb, x - 1, y - 1, w + 2, 7, b, .25f); styled(rgb, c, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) { text(o, hm, x + dx, y + dy, k); }); break; }
      case Face::BAR: { plate(rgb, 0, H - 7, W, 7, b, .2f); styled(rgb, c, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) { centered(o, hm, H - 6 + dy, k, dx); }); break; }
      case Face::STACKED: stacked(rgb, t, s.hours24, c, b); break;
      case Face::RING: ring(rgb, t, hm, c, b); break;
      case Face::ANALOG: analog(rgb, t, c, b, true); break;
      case Face::PLAIN: analog(rgb, t, c, b, false); break;
      default: large(rgb, t, s.hours24, c, b);
    }
  }
  /** The plate behind a clock, as the backdrop wants it: `keep` of the light, a third of that for the dark plate, or none. */
  static void plate(uint8_t *rgb, int x, int y, int w, int h, Backdrop b, float keep) { if (b == Backdrop::PLATE) shade(rgb, x, y, w, h, keep); else if (b == Backdrop::DARK_PLATE) shade(rgb, x, y, w, h, keep * .3f); }
  /** Draws the dots of a clock as `draw(rgb, dx, dy, color)` draws them shifted by dx, dy: first in black around them for an outline (the eight
   *  neighbors) or a shadow (down and to the right), then in the color. */
  template <class F> static void styled(uint8_t *rgb, const uint8_t c[3], Backdrop b, F draw) {
    static const uint8_t BLACK[3] = {0, 0, 0};
    if (b == Backdrop::OUTLINE) { for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (dx || dy) draw(rgb, dx, dy, BLACK); }
    else if (b == Backdrop::SHADOW) draw(rgb, 1, 1, BLACK);
    draw(rgb, 0, 0, c);
  }
  /** The clock before it knows the time. Off Wi-Fi it says so, and which key shows how to set it up (the words at the bottom, panel.cpp,
   *  say the rest). On Wi-Fi it is waiting for the time from the internet or from Home Assistant: dashes, and three dots that walk. */
  static void noTime(uint8_t *rgb, bool noWifi, uint32_t now) {
    if (noWifi) {
      static const uint8_t SOFT[3] = {210, 210, 210}, KEY[3] = {120, 180, 255};
      centered(rgb, "NO WI-FI", 5, SOFT); centered(rgb, "PRESS", 12, KEY); centered(rgb, "VOL +", 19, KEY);
      return;
    }
    static const uint8_t GREY[3] = {70, 70, 70}, LIT[3] = {160, 160, 160};
    centered(rgb, "--:--", 11, GREY);
    const int lit = (int) (now / 400 % 3); for (int i = 0; i < 3; i++) dot(rgb, 13 + i * 3, 19, i == lit ? LIT : GREY);
  }
  /** Big digits (bigDigit, 5 by 9) with their top left at x, y; a colon is two dots. */
  static void digits(uint8_t *rgb, const char *s, int x, int y, const uint8_t c[3]) {
    for (; *s; s++) {
      if (*s == ':') { dot(rgb, x, y + 2, c); dot(rgb, x, y + 6, c); x += 2; continue; }
      if (*s < '0' || *s > '9') continue;
      const uint8_t *rows = bigDigit(*s - '0'); for (int j = 0; j < 9; j++) for (int i = 0; i < 5; i++) if (rows[j] >> (4 - i) & 1) dot(rgb, x + i, y + j, c); x += 6;
    }
  }
  /** How wide big digits are, with one LED between two of them. */
  static int digitsWidth(const char *s) { int w = 0; for (; *s; s++) w += *s == ':' ? 2 : 6; return w ? w - 1 : 0; }
  /** The day of the week and of the month, "SUN 20", in the small font, in a softer color. */
  static void dayLine(uint8_t *rgb, const Time &t, int y, const uint8_t c[3], Backdrop b) {
    static const char *const DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"}; char day[12]; snprintf(day, sizeof day, "%s %d", DAYS[(t.weekday % 7 + 7) % 7], t.day % 100);
    uint8_t soft[3]; for (int k = 0; k < 3; k++) soft[k] = (uint8_t) (c[k] * 6 / 10);
    styled(rgb, soft, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) { centered(o, day, y + dy, k, dx); });
  }
  /** Large digits, and the day under them. */
  static void large(uint8_t *rgb, const Time &t, bool h24, const uint8_t c[3], Backdrop b) {
    const int h = h24 ? t.hour : (t.hour + 11) % 12 + 1; char hm[8]; snprintf(hm, sizeof hm, h24 ? "%02d:%02d" : "%d:%02d", h % 100, t.minute % 100);
    const int x = (W - digitsWidth(hm)) / 2, y = 7;
    plate(rgb, 0, y - 2, W, 21, b, .2f);
    styled(rgb, c, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) { digits(o, hm, x + dx, y + dy, k); });
    dayLine(rgb, t, y + 12, c, b);
  }
  /** The hour over the minutes, each in big digits, and the day along the bottom. */
  static void stacked(uint8_t *rgb, const Time &t, bool h24, const uint8_t c[3], Backdrop b) {
    const int h = h24 ? t.hour : (t.hour + 11) % 12 + 1; char hh[4], mm[4]; snprintf(hh, sizeof hh, h24 ? "%02d" : "%d", h % 100); snprintf(mm, sizeof mm, "%02d", t.minute % 100);
    plate(rgb, 0, 1, W, 30, b, .2f);
    styled(rgb, c, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) { digits(o, hh, (W - digitsWidth(hh)) / 2 + dx, 3 + dy, k); digits(o, mm, (W - digitsWidth(mm)) / 2 + dx, 14 + dy, k); });
    dayLine(rgb, t, 26, c, b);
  }
  /** Sixty dots around the edge: the hour marks half lit, the minutes of this hour that have passed faintly lit, the minute itself and the
   *  hour (three dots wide) in the color, and the time in small letters in the middle. */
  static void ring(uint8_t *rgb, const Time &t, const char *hm, const uint8_t c[3], Backdrop b) {
    const float cx = 15.5f, cy = 15.5f, TURN = 6.2831853f;
    uint8_t mark[3], faint[3]; for (int k = 0; k < 3; k++) { mark[k] = (uint8_t) (c[k] * 5 / 10); faint[k] = (uint8_t) (c[k] * 15 / 100); }
    const int hour = (t.hour % 12) * 5 + t.minute / 12;
    for (int i = 0; i < 60; i++) {
      const float a = i * TURN / 60; const int x = (int) floorf(cx + sinf(a) * 14.6f), y = (int) floorf(cy - cosf(a) * 14.6f);
      const int fromHour = (i - hour + 60) % 60; const bool atHour = fromHour <= 1 || fromHour == 59;
      dot(rgb, x, y, i == t.minute || atHour ? c : i % 5 == 0 ? mark : i < t.minute ? faint : nullptr);
    }
    const int w = Font::get().width(hm); plate(rgb, (W - w) / 2 - 2, 11, w + 4, 9, b, .25f);
    styled(rgb, c, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) { centered(o, hm, 13 + dy, k, dx); });
  }
  /** A round face with two hands, drawn with soft edges: with twelve marks, or plain with four faint ones. */
  static void analog(uint8_t *rgb, const Time &t, const uint8_t c[3], Backdrop b, bool marks) {
    const float cx = 15.5f, cy = 15.5f, TURN = 6.2831853f; plate(rgb, 0, 0, W, H, b, .3f);
    uint8_t mark[3]; for (int k = 0; k < 3; k++) mark[k] = (uint8_t) (c[k] * (marks ? 5 : 3) / 10);
    for (int i = 0; i < 12; i++) {
      if (!marks && i % 3) continue;
      const float a = i * TURN / 12, r = i % 3 ? 14 : 12.5f; line(rgb, cx + sinf(a) * r, cy - cosf(a) * r, cx + sinf(a) * 15, cy - cosf(a) * 15, i % 3 || !marks ? mark : c);
    }
    const float m = (t.minute + t.second / 60.f) * TURN / 60, h = ((t.hour % 12) + t.minute / 60.f) * TURN / 12;
    line(rgb, cx, cy, cx + sinf(h) * 7.5f, cy - cosf(h) * 7.5f, c); line(rgb, cx, cy, cx + sinf(m) * 11.5f, cy - cosf(m) * 11.5f, c);
  }
  /** A line with soft edges, in linear light: every LED it touches gets its share of the color. */
  static void line(uint8_t *rgb, float x0, float y0, float x1, float y1, const uint8_t c[3]) {
    const Linear &L = Linear::get(); const float dx = x1 - x0, dy = y1 - y0; const int steps = (int) ceilf(fmaxf(fabsf(dx), fabsf(dy)) * 2) + 1;
    for (int s = 0; s <= steps; s++) {
      // A point of the line lights the four LEDs around it, as much as it is near each (their centers are at .5).
      const float x = x0 + dx * s / steps - .5f, y = y0 + dy * s / steps - .5f; const int ix = (int) floorf(x), iy = (int) floorf(y); const float fx = x - ix, fy = y - iy;
      const float share[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
      for (int k = 0; k < 4; k++) {
        const int px = ix + (k & 1), py = iy + (k >> 1); if (px < 0 || px >= W || py < 0 || py >= H) continue; uint8_t *p = rgb + (py * W + px) * 3;
        for (int ch = 0; ch < 3; ch++) { const int have = L.from8[p[ch]], want = L.from8[c[ch]], v = have + (int) ((want - have) * fminf(1, share[k] * 1.6f)); if (v > have) p[ch] = L.to8[v]; }
      }
    }
  }
  /** A thin bar along the bottom: what has played in the color, the rest faint. */
  static void bar(uint8_t *rgb, float progress, const uint8_t c[3]) {
    const float done = progress * W; const Linear &L = Linear::get();
    for (int x = 0; x < W; x++) {
      const float part = fminf(1, fmaxf(0, done - x)); uint8_t *p = rgb + ((H - 1) * W + x) * 3;
      for (int k = 0; k < 3; k++) { const int faint = L.from8[c[k]] / 12; p[k] = L.to8[(int) (faint + (L.from8[c[k]] - faint) * part)]; }
    }
  }

 private:
  void change(uint32_t now) { memcpy(from_, shown_, BYTES); fadeAt_ = now; fading_ = true; }
  static float ease(float t) { return t * t * (3 - 2 * t); }
  /** The words pass once, at 18 LEDs a second, on a dark strip along the bottom, and are gone when they have left on the left. */
  void passWords(uint8_t *rgb, uint32_t now) {
    if (!words_[0]) return;
    const int wide = Font::get().width(words_), shift = (int) ((now - wordsAt_) * 18 / 1000), x = W - shift;
    if (x + wide < 0) { words_[0] = 0; return; }
    shade(rgb, 0, H - 8, W, 8, .15f); static const uint8_t WHITE[3] = {255, 255, 255}; text(rgb, words_, x, H - 7, WHITE);
  }
  uint8_t cover_[BYTES], image_[BYTES], shown_[BYTES], from_[BYTES]; char words_[160] = ""; uint32_t wordsAt_ = 0, fadeAt_ = 0; bool fading_ = false, started_ = false, over_ = false; Base base_ = Base::CLOCK;
};

}  // namespace artpanel
}  // namespace esphome
