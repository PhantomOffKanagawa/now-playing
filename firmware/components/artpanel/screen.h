// What the LEDs show, picture by picture: the cover with a crossfade to the next one, the clock faces, the title that passes once,
// the progress bar, the picture for when nothing plays, and dimming. The second core calls Screen::render about 60 times a second
// and sends the result to the LEDs; what it should show comes from the first core as a Scene. Nothing of Arduino, ESPHome or the
// board is included, so that a computer draws exactly the same pictures (tools/preview.cpp, test/core.cpp).
#pragma once
#include <cmath>
#include <initializer_list>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "color.h"
#include "font.h"

namespace esphome {
namespace artpanel {

/** The clock designs. */
enum class Face : uint8_t { LARGE, STACKED, RING, ANALOG, PLAIN, CORNER, BAR, PRISM, SUNSET, DISCO, CALENDAR, SPLIT, MIAMI, ARCADE, VINYL, SKYLINE, ORBIT, CASSETTE, EQUALIZER, LUNAR, DAYLIGHT, COUNT };
inline const char *faceName(Face f) { static const char *const N[] = {"large", "stacked", "ring", "analog", "plain analog", "corner", "bar", "prism", "sunset", "disco", "calendar", "split", "miami", "arcade", "vinyl", "skyline", "orbit", "cassette", "equalizer", "lunar", "daylight"}; return (int) f < (int) Face::COUNT ? N[(int) f] : "large"; }
/** The face a setting names; `usual` for a name that is none. */
inline Face faceOf(const char *name, Face usual) { for (int i = 0; i < (int) Face::COUNT; i++) if (!strcmp(name, faceName((Face) i))) return (Face) i; return usual; }
enum class ClockLayout : uint8_t { ORIGINAL, LARGE, STACKED, BAR, WITH_DATE };
inline ClockLayout layoutOf(const char *name) {
  if (!strcmp(name, "large")) return ClockLayout::LARGE;
  if (!strcmp(name, "stacked")) return ClockLayout::STACKED;
  if (!strcmp(name, "bar")) return ClockLayout::BAR;
  if (!strcmp(name, "with date")) return ClockLayout::WITH_DATE;
  return ClockLayout::ORIGINAL;
}
/** What makes the clock readable on top of a cover: a dark plate behind it (as light as today, or darker), a dark outline or shadow
 *  around its dots, or nothing. The analog faces take a plate or nothing: their soft lines have no outline. */
enum class Backdrop : uint8_t { PLATE, DARK_PLATE, OUTLINE, SHADOW, NONE, COUNT };
inline const char *backdropName(Backdrop b) { static const char *const N[] = {"plate", "dark plate", "outline", "shadow", "none"}; return (int) b < (int) Backdrop::COUNT ? N[(int) b] : "plate"; }
inline Backdrop backdropOf(const char *name) { for (int i = 0; i < (int) Backdrop::COUNT; i++) if (!strcmp(name, backdropName((Backdrop) i))) return (Backdrop) i; return Backdrop::PLATE; }

/** What fills the LEDs underneath everything else. */
enum class Base : uint8_t { COVER, IMAGE, CLOCK, DARK };

/** The time as the clock shows it, already in the panel's time zone. */
struct Time { bool valid = false; int hour = 0, minute = 0, second = 0, weekday = 0 /* 0 is Sunday */, day = 1, month = 1;
  int phase = -1;
  float elevation = NAN, azimuth = NAN;
};
inline int moonPhase(const char *name) {
  static const char *const phases[] = {"new_moon","waxing_crescent","first_quarter","waxing_gibbous","full_moon","waning_gibbous","last_quarter","waning_crescent"};
  for (int i=0;i<8;i++) if (!strcmp(name,phases[i])) return i;
  return -1;
}

/** Everything the second core needs to draw a picture, decided by the first one (see decide()). Copied whole between the cores. */
struct Scene {
  WhiteBalance balance;
  Base base = Base::CLOCK;
  /** A clock face over the cover or the image, or none. */
  bool clockOver = false;
  ClockLayout layout = ClockLayout::ORIGINAL;
  Face face = Face::LARGE, overFace = Face::CORNER;
  /** What is behind or around the clock when it is over a picture. */
  Backdrop backdrop = Backdrop::PLATE;
  bool hours24 = true;
  /** 0..1: how bright the picture is drawn, on top of the LEDs' own brightness (a paused cover is dimmer). */
  float level = 1;
  /** 0..1 of the track for the progress bar, negative for none. */
  float progress = -1;
  bool progressEnabled = false;  // reserve the row even while the player has no position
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
  bool clockArt = false;  // The image buffer holds a player picture for the idle clock.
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
      default:
        if (s.clockArt && !s.playing && !s.paused) { scene.base = Base::IMAGE; scene.clockOver = true; }
        else scene.base = Base::CLOCK;
    }
  }
  if (s.night && s.atNight != State::NIGHT_DIM && !s.pushed) { scene.base = s.atNight == State::NIGHT_DARK ? Base::DARK : Base::CLOCK; scene.clockOver = false; scene.level = 1; }
  if (scene.base != Base::COVER || s.pushed || !(s.playing || s.paused)) scene.progress = -1;
}

/** Draws pictures. All of it belongs to the second core; the first core hands over through Panel (panel.h). */
class Screen {
  // Faces use a 32-unit grid. Blend into each physical LED independently
  // so native-resolution artwork stays sharp under translucent overlays.
  static constexpr int W = DESIGN, H = DESIGN, SCALE = artpanel::W / DESIGN;
  template<class Paint> static void cell(uint8_t *out, int x, int y, Paint paint) {
    if (x < 0 || x >= W || y < 0 || y >= H) return;
    for (int j = 0; j < SCALE; j++) for (int i = 0; i < SCALE; i++)
      paint(out + ((y * SCALE + j) * artpanel::W + x * SCALE + i) * 3);
  }
 public:
  Screen() = default;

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
    else if (scene.clockOver && !(words_[0] && (scene.layout == ClockLayout::BAR || (scene.layout == ClockLayout::ORIGINAL && (scene.overFace == Face::CORNER || scene.overFace == Face::BAR))))) clock(out, scene.overFace, scene, true, now);  // the words take the bottom while they pass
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
  static void dot(uint8_t *rgb, int x, int y, const uint8_t c[3]) { if (c) cell(rgb,x,y,[&](uint8_t *p) { memcpy(p,c,3); }); }
  /** Darkens a rectangle to `keep` of its light, for a plate behind letters. */
  static void shade(uint8_t *rgb, int x, int y, int w, int h, float keep) {
    const Linear &L = Linear::get(); const int k = (int) (keep * 256);
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) cell(rgb,i,j,[&](uint8_t *p) {
      for (int c = 0; c < 3; c++) p[c] = L.to8[L.from8[p[c]] * k >> 8];
    });
  }
  static void dim(uint8_t *rgb, float level) { const Linear &L = Linear::get(); const int k = (int) (level * 256); for (int i = 0; i < BYTES; i++) rgb[i] = L.to8[L.from8[rgb[i]] * k >> 8]; }

  /** The hour and minute as text, "9:05" or "21:05". */
  static void hhmm(const Time &t, bool h24, char *out, size_t room) { const int h = h24 ? t.hour : (t.hour + 11) % 12 + 1; snprintf(out, room, "%d:%02d", h % 100, t.minute % 100); }

  /** A clock face. over: on top of a picture, so it gets the scene's backdrop. */
  static void clock(uint8_t *rgb, Face face, const Scene &s, bool over, uint32_t now = 0) {
    const Time &t = s.time; const uint8_t *c = s.clockColor; char hm[8];
    if (!t.valid) { if (!over) noTime(rgb, s.noWifi, now); return; }
    hhmm(t, s.hours24, hm, sizeof hm); const Backdrop b = over ? s.backdrop : Backdrop::NONE;
    const int lift = over && (s.progressEnabled || s.progress >= 0) ? 1 : 0;
    if (s.layout != ClockLayout::ORIGINAL || face >= Face::CALENDAR) {
      illustrated(rgb, face, s, b, lift);
      return;
    }
    switch (face) {
      case Face::CORNER: { const int w = Font::get().width(hm), x = W - w - 1, y = H - 6; plate(rgb, x - 1, y - 1, w + 2, 7, b, .25f); styled(rgb, c, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) { text(o, hm, x + dx, y + dy, k); }); break; }
      case Face::BAR: { plate(rgb, 0, H - 7 - lift, W, 7, b, .2f); styled(rgb, c, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) { centered(o, hm, H - 6 - lift + dy, k, dx); }); break; }
      case Face::PRISM:
      case Face::SUNSET:
      case Face::DISCO: retro(rgb, face, t, s.hours24, b); break;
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
  /** Two rows of 5x7 glyphs at double size, with room for an offset layer and a two-pixel gap. */
  static void retro(uint8_t *rgb, Face face, const Time &t, bool h24, Backdrop b) {
    static const uint8_t rows[10][7] = {
      {14,17,17,17,17,17,14}, {4,12,4,4,4,4,31}, {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
      {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30}, {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
      {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14}
    };
    static const uint8_t pink[] = {255, 18, 120}, aqua[] = {0, 247, 255}, violet[] = {128, 36, 255};
    static const uint8_t tiles[][3] = {{255,81,55}, {255,198,42}, {58,255,177}, {61,152,255}, {239,79,255}};
    const int hour = h24 ? t.hour : (t.hour + 11) % 12 + 1;
    const Linear &light = Linear::get();
    plate(rgb, 0, 0, W, H, b, .12f);
    // styled passes pink for the color pass and black for the outline or shadow.
    styled(rgb, pink, b, [&](uint8_t *out, int dx, int dy, const uint8_t *ink) {
      for (int row = 0; row < 2; row++) {
        const int value = (row ? t.minute : hour) % 100;
        const bool single = !row && !h24 && hour < 10;
        for (int n = single ? 1 : 0; n < 2; n++) {
          const auto &glyph = rows[n ? value % 10 : value / 10];
          const int left = single ? 10 : 3 + n * 14;
          for (int j = 0; j < 7; j++) for (int i = 0; i < 5; i++) {
            if (!(glyph[j] & (16 >> i))) continue;
            const int x = left + 2 * i + dx, y = row * 17 + 2 * j + dy;
            auto paint = [&](int u, int v, const uint8_t *color, int alpha) {
              if (ink != pink) { dot(out, u, v, ink); return; }
              // Only the unshifted color pass reaches here, wholly inside the panel.
              cell(out,u,v,[&](uint8_t *pixel) {
              for (int k = 0; k < 3; k++)
                pixel[k] = light.to8[(light.from8[pixel[k]] * (256 - alpha) + light.from8[color[k]] * alpha) >> 8];
              });
            };
            if (face == Face::DISCO) {
              const auto &tile = tiles[(i + j + 2 * n + row + t.second / 4) % 5];
              for (int v = 0; v < 2; v++) for (int u = 0; u < 2; u++)
                paint(x + 1 + u, y + v + row, tile, u + v == 0 ? 245 : 100);
              continue;
            }
            for (int v = 0; v < 2; v++) for (int u = 0; u < 2; u++) {
              if (face == Face::PRISM) {
                paint(x + u, y + v, pink, 165);
                paint(x + u + 1, y + v + 1, aqua, 180);
              } else {
                const int slant = (6 - j) / 2;
                const uint8_t sun[] = {255, (uint8_t) (214 - j * 32), (uint8_t) (44 + j * 20)};
                paint(x + u + slant - 1, y + v + 1, violet, 125);
                paint(x + u + slant, y + v, sun, v ? 160 : 250);
              }
            }
          }
        }
      }
    });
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
  // Half-width of the lit chord is set by the phase. Waxing illuminates the right side.
  static bool moonlit(int phase, int u, int v, int radius2) {
    if (phase < 0) phase = 7;  // decorative crescent before a Moon sensor is available
    if (phase == 0 || phase == 4) return phase == 4;
    if (phase > 4) { phase = 8-phase; u = -u; }
    if (phase == 2) return u >= 0;
    const bool edge = 2*u*u >= radius2-v*v;
    return phase == 1 ? u > 0 && edge : u >= 0 || !edge;
  }
  /** A miniature landscape. The moon uses the opposite arc of the sun, not a measured lunar position. */
  static void sky(uint8_t *rgb, const Time &t, int left, int top, int w, int h) {
    static const uint8_t palette[3][5][3] = {
      {{9,10,45},{82,52,136},{60,44,102},{31,26,72},{12,12,36}},
      {{78,47,151},{255,104,79},{157,57,116},{76,39,104},{27,18,58}},
      {{26,101,202},{143,221,255},{61,135,169},{24,80,114},{10,35,68}}
    };
    const int minutes = t.hour*60+t.minute;
    const float el = std::isfinite(t.elevation) ? t.elevation : 30.f-abs(minutes-720)/12.f;
    const bool night = el < -3;
    const int p = el < 0 ? 0 : 1;
    const int blend = (int) fminf(256, fmaxf(0, p ? el*11 : (el+12)*21.333f));
    uint8_t c[5][3];
    for (int i=0;i<5;i++) for (int k=0;k<3;k++)
      c[i][k]=(palette[p][i][k]*(256-blend)+palette[p+1][i][k]*blend)>>8;
    const int az = std::isfinite(t.azimuth) ? (int)t.azimuth : minutes/4;
    const int path = (az+(night?180:0))%360;
    const int r = h >= 19 ? 4 : h >= 12 ? 3 : 2;
    const int cx = r+(int)((w-2*r-1)*fmaxf(0,fminf(1,(path-65)/230.f)));
    const int cy = r+(int)((h*.62f-r)*(1-fminf(1,fabsf(el)/35)));
    static const uint8_t sun[]={255,227,113}, moon[]={255,240,191}, star[]={164,184,252};
    for (int y=0;y<h;y++) {
      uint8_t row[3];
      for (int k=0;k<3;k++) row[k]=c[0][k]+(c[1][k]-c[0][k])*y/h;
      for (int x=0;x<w;x++) {
        const int u=x-cx, v=y-cy, a=x*32/w, b=y*32/h;
        const uint8_t *ink = night && (x*43+y*23)%47==3 ? star : row;
        if (u*u+v*v<=r*r) ink = !night ? sun : moonlit(t.phase,u,v,r*r) ? moon : c[4];
        if (b >= 16+abs((a+3)%18-9)) ink=c[2];
        if (b >= 21+abs((a+10)%21-10)/2) ink=c[3];
        if (b >= 25+abs(a-15)/3) ink=c[4];
        dot(rgb,left+x,top+y,ink);
      }
    }
  }
  /** Sixteen-pixel badges leave space beside stacked digits or above a single line.
   *  The bar samples the same art into eight pixels at its left edge. */
  static void badge(uint8_t *rgb, Face face, const Time &t, int left, int top, bool small, const uint8_t *accent) {
    static const uint8_t cream[] = {255,230,171}, pink[] = {255,50,140}, mint[] = {37,255,185},
      blue[] = {69,148,255}, gold[] = {255,160,32}, violet[] = {128,59,246}, red[] = {255,55,39}, dark[] = {24,22,53};
    auto pixel = [&](int x, int y, const uint8_t *c) {
      dot(rgb,left+(small ? x/2 : x),top+(small ? y/2 : y),c);
    };
    auto rect = [&](int x, int y, int w, int h, const uint8_t *c) {
      for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pixel(x+i,y+j,c);
    };
    const int sec = t.second;
    switch (face) {
      case Face::RING:
      case Face::ANALOG:
      case Face::PLAIN: {
        const float tau = 6.2831853f;
        const int count = face == Face::RING ? 40 : face == Face::ANALOG ? 12 : 4;
        for (int i=0; i<count; i++) {
          const float angle = tau*i/count;
          pixel((int)(8+7.4f*sinf(angle)),(int)(8-7.4f*cosf(angle)),face == Face::RING ? blue : accent);
        }
        auto hand = [&](float angle, int length, const uint8_t *color) {
          const float dx=sinf(angle), dy=-cosf(angle);
          for (int i=0;i<=length;i++) pixel((int)(8+i*dx),(int)(8+i*dy),color);
        };
        hand(tau*t.minute/60,6,accent);
        hand(tau*(t.hour%12+t.minute/60.f)/12,4,gold);
        break;
      }
      case Face::LARGE:
      case Face::STACKED:
      case Face::CORNER:
      case Face::BAR: {
        // Seconds in a miniature version of the face's frame.
        if (face == Face::LARGE) {
          rect(0,2,16,12,accent); rect(1,3,14,10,dark);
        } else if (face == Face::STACKED) {
          rect(2,1,12,6,accent); rect(2,9,12,6,accent); rect(3,3,10,10,dark);
        } else if (face == Face::CORNER) {
          rect(1,1,6,2,accent); rect(1,1,2,6,accent);
          rect(9,13,6,2,accent); rect(13,9,2,6,accent);
        } else {
          rect(0,3,16,10,dark); rect(0,13,16,2,accent);
        }
        if (small) rect(4,6,8,4,accent);
        else {
          char seconds[5]; snprintf(seconds,sizeof seconds,"%02d",sec%100);
          text(rgb,seconds,left+8-(Font::get().width(seconds)+1)/2,top+5,accent);
        }
        break;
      }
      case Face::PRISM:
        for (int j=0;j<12;j++) {
          const int d=j/2;
          rect(6-d,2+j,2*d+1,1,pink); rect(9-d,2+j,2*d+1,1,mint);
          if (d>=2) rect(9-d,2+j,2*d-2,1,cream);
        }
        break;
      case Face::SUNSET:
        for (int i=0;i<6;i++) rect(6-i,2+2*i,9,1,i<2?gold:i<4?pink:violet);
        break;
      case Face::DISCO: {
        const uint8_t *tiles[]={pink,mint,blue,gold,violet};
        for (int j=0;j<4;j++) for (int i=0;i<4;i++) rect(4*i,4*j,3,3,tiles[(j+i+sec/4)%5]);
        break;
      }
      case Face::CALENDAR:
        rect(1,2,14,13,cream); rect(1,2,14,4,red);
        for (int x : {3,11}) rect(x,0,2,4,blue);
        if (small) rect(6,8,4,4,red);
        else {
          char day[5]; snprintf(day,sizeof day,"%d",t.day%100);
          text(rgb,day,left+8-(Font::get().width(day)+1)/2,top+8,dark);
        }
        break;
      case Face::SPLIT:
        for (int x : {0,9}) {
          rect(x,2,7,12,blue); rect(x,3,7,10,dark);
          rect(x+2,4,3,7,x ? gold : cream); rect(x,7,7,1,dark);
        }
        break;
      case Face::MIAMI:
      case Face::LUNAR:
      case Face::VINYL:
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
          const int u = 2*x-15, v = 2*y-15, r = u*u+v*v;
          if (r > 241) continue;
          if (face == Face::MIAMI) {
            if (y < 7 || y%3) pixel(x,y,y < 5 ? gold : y < 10 ? red : pink);
          } else if (face == Face::LUNAR) {
            pixel(x,y,moonlit(t.phase,u,v,241) ? cream : dark);
          } else pixel(x,y,r < 30 ? red : r < 45 || r > 195 ? violet : dark);
        }
        if (face == Face::VINYL) {
          const float a = sec * 6.2831853f / 60;
          rect(7+(int)lroundf(5*sinf(a)),7-(int)lroundf(5*cosf(a)),2,2,mint);
        }
        break;
      case Face::ARCADE: {
        static const uint16_t bits[] = {0x104,0x088,0x1fc,0x376,0x7ff,0x5fd,0x104,0x208};
        for (int j = 0; j < 8; j++) for (int i = 0; i < 11; i++)
          if (bits[j] & (1 << i)) pixel(i+2+sec%2,j+4,j < 5 ? mint : blue);
        break;
      }
      case Face::SKYLINE:
      case Face::EQUALIZER:
        for (int i = 0; i < 8; i++) {
          const int height = 2 + (i*5 + (face == Face::SKYLINE ? 0 : sec*(i+1)))%6;
          for (int j = 0; j < height; j++) {
            if (face == Face::SKYLINE) {
              rect(2*i,14-2*j,2,2,dark);
              if ((i+j+sec/5)%3 == 0) pixel(2*i,14-2*j,gold);
            } else rect(2*i,14-2*j,2,1,j < 3 ? mint : j < 5 ? gold : red);
          }
        }
        break;
      case Face::ORBIT:
        for (int i = 0; i < 12; i++) {
          const float a = i * 6.2831853f / 12;
          rect(7+(int)lroundf(7*sinf(a)),7-(int)lroundf(7*cosf(a)),2,2,i == sec/5 ? cream : violet);
        }
        rect(5,5,6,6,pink); rect(4,6,8,4,pink); rect(2,7,12,2,mint);
        break;
      case Face::CASSETTE:
        rect(0,2,16,12,pink); rect(1,4,14,6,dark);
        for (int x : {2,10}) { rect(x,5,4,4,cream); rect(x+sec%2,6,2,2,dark); }
        rect(4,11,8,3,blue);
        break;
      case Face::DAYLIGHT:
        sky(rgb,t,left,top,small?8:16,small?8:16);
        break;
      default: break;
    }
  }
  /** Illustrated faces use the panel's local time for both the date and the moving details. */
  static void illustrated(uint8_t *rgb, Face face, const Scene &s, Backdrop b, int lift) {
    static const char *const MONTH[] = {"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
    static const uint8_t cream[] = {255,222,158}, mint[] = {57,255,192}, ice[] = {112,213,255}, pink[] = {255,56,154},
      gold[] = {255,156,32}, red[] = {255,61,49}, purple[] = {169,89,255}, navy[] = {23,24,62}, black[] = {0,0,0};
    const Time &t = s.time;
    const int h = s.hours24 ? t.hour : (t.hour + 11) % 12 + 1;
    char hm[10], hh[4], mm[4], day[6], date[12];
    snprintf(hh, sizeof hh, s.hours24 ? "%02d" : "%d", h % 100);
    snprintf(mm, sizeof mm, "%02d", t.minute % 100);
    snprintf(hm, sizeof hm, "%s:%s", hh, mm);
    snprintf(day, sizeof day, "%d", t.day % 100);
    const char *month = MONTH[t.month >= 1 && t.month <= 12 ? t.month - 1 : 0];
    snprintf(date, sizeof date, "%s %s", month, day);
    const char *weekday = dayName(t.weekday);
    const bool strip = s.layout == ClockLayout::BAR;
    plate(rgb, 0, strip ? 23-lift : 0, W, strip ? 9 : H, b, .1f);
    auto box = [&](int x, int y, int w, int height, const uint8_t *c) {
      for (int j = 0; j < height; j++) for (int i = 0; i < w; i++) dot(rgb, x+i, y+j, c);
    };
    auto label = [&](const char *str, int cx, int y, const uint8_t *c, bool big = false) {
      const int x = cx - ((big ? digitsWidth(str) : Font::get().width(str)) + 1) / 2;
      styled(rgb, c, b, [&](uint8_t *o, int dx, int dy, const uint8_t *k) {
        if (big) digits(o, str, x+dx, y+dy, k);
        else text(o, str, x+dx, y+dy, k);
      });
    };
    // Accent follows the illustration in the four common layouts.
    const uint8_t *accent = face <= Face::BAR ? s.clockColor :
                            face == Face::SUNSET ? gold : face == Face::PRISM ? ice :
                            face == Face::MIAMI || face == Face::CASSETTE || face == Face::ORBIT ? pink :
                            face == Face::SPLIT ? gold :
                            face == Face::SKYLINE || face == Face::LUNAR ? ice :
                            face == Face::CALENDAR ? red : mint;
    if (face == Face::DAYLIGHT && s.layout == ClockLayout::LARGE) {
      sky(rgb,t,0,0,W,H);
      shade(rgb,0,18,W,14,.09f);
      label(hm,16,20,cream,true);
      return;
    }
    switch (s.layout) {
      case ClockLayout::LARGE:
        badge(rgb,face,t,8,1,false,accent); label(hm,16,20,accent,true);
        return;
      case ClockLayout::STACKED:
        badge(rgb,face,t,0,8,false,accent);
        label(hh,25,4,cream,true); label(mm,25,18,accent,true);
        return;
      case ClockLayout::BAR:
        badge(rgb,face,t,1,24-lift,true,accent); label(hm,20,26-lift,accent);
        return;
      case ClockLayout::WITH_DATE:
        label(hm,16,0,cream,true);
        badge(rgb,face,t,8,10,false,accent);
        label(date,16,27,accent);
        return;
      case ClockLayout::ORIGINAL: break;
    }
    if (face == Face::CALENDAR) {
      // Binding loops, a red header, and a page with the day in large type.
      box(2,2,28,21,navy); box(2,2,28,7,red);
      for (int x : {6,24}) { box(x,0,2,4,cream); box(x,4,2,1,black); }
      centered(rgb, month, 3, black);
      label(day,16,11,cream,true);
      box(3,22,26,1,pink);
      label(hm,16,26,mint);
    } else if (face == Face::SPLIT) {
      box(0,0,15,19,navy); box(17,0,15,19,navy);
      label(hh,8,5,cream,true); label(mm,25,5,gold,true);
      shade(rgb,0,0,32,9,.52f);
      for (int x : {0,13,17,30}) box(x,9,2,1,black);
      label(weekday,8,21,mint); label(month,8,27,ice);
      label(day,25,22,pink,true);
    } else if (face == Face::MIAMI) {
      // Striped sun above a perspective grid.
      for (int y = 0; y <= 14; y++) {
        if (y == 7 || y == 10 || y == 13) continue;
        const uint8_t sun[] = {255, (uint8_t)(202-13*y), (uint8_t)(33+10*y)};
        for (int x = 0; x < W; x++) if ((x-16)*(x-16)+(y-9)*(y-9) <= 81) dot(rgb,x,y,sun);
      }
      box(0,15,32,1,pink);
      for (int y : {17,21,28}) box(0,y,32,1,navy);
      for (int i = -4; i <= 4; i++) line(rgb,16+i*3,16,16+i*10,32,navy);
      label(hm,16,19,ice,true);
    } else if (face == Face::ARCADE) {
      static const uint16_t alien[] = {0x104,0x088,0x1fc,0x376,0x7ff,0x5fd,0x104,0x208};
      const int left = 5 + abs(t.second % 20 - 10);
      for (int y = 0; y < 8; y++) for (int x = 0; x < 11; x++)
        if (alien[y] & (1 << x)) dot(rgb,left+x,1+y,y < 5 ? mint : ice);
      for (int i = 0; i < 6; i++) box(2+5*i,11,3,1,i <= t.second/10 ? gold : navy);
      label(hm,16,14,pink,true); label(date,16,26,mint);
    } else if (face == Face::VINYL) {
      for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const int u = 2*x-31, v = 2*y-31, r = u*u+v*v;
        if (r <= 960) dot(rgb,x,y,r < 125 ? red : (r/105)%2 ? navy : black);
      }
      analog(rgb,t,cream,Backdrop::NONE,true);
      const float a = t.second * 6.2831853f / 60;
      box(15+(int)lroundf(13*sinf(a)),15-(int)lroundf(13*cosf(a)),2,2,mint);
      box(15,15,2,2,black);
    } else if (face == Face::SKYLINE) {
      label(date,16,0,ice); label(hm,16,7,cream,true);
      static const int heights[] = {8,12,6,10,7,14,9,6};
      for (int i = 0; i < 8; i++) {
        box(i*4,H-heights[i],4,heights[i],navy);
        for (int j = 2; j < heights[i]; j += 3) {
          const int phase = (i*7+j*3+t.second/5)%11;
          if (phase < 8) box(i*4+1,H-j,2,1,phase < 4 ? gold : pink);
        }
      }
      box(21,16,1,3,ice); dot(rgb,21,16,t.second%2 ? red : navy);
    } else if (face == Face::CASSETTE) {
      box(1,2,30,26,pink); box(2,3,28,13,navy);
      label(hm,16,5,cream,true);
      box(4,17,24,7,navy);
      for (int x : {6,21}) {
        box(x,18,5,5,ice);
        for (int j = -2; j <= 2; j++) dot(rgb,x+2+(t.second%2 ? j : 0),20+j,navy);
      }
      box(8,26,16,3,purple); box(11,27,10,2,navy);
    } else if (face == Face::EQUALIZER) {
      label(hm,16,1,mint,true);
      for (int i = 0; i < 10; i++) {
        const int level = 2 + abs((t.second*(1+i%3)+i*5)%14-7);
        for (int j = 0; j < level; j++) box(1+3*i,30-2*j,2,1,j < 4 ? mint : j < 7 ? gold : red);
        box(1+3*i,28-2*level,2,1,pink);
      }
    } else if (face == Face::LUNAR) {
      badge(rgb,face,t,1,0,false,accent);
      label(hh,25,1,ice,true); label(mm,25,13,cream,true);
      label(weekday,8,17,purple); label(date,16,26,ice);
    } else if (face == Face::DAYLIGHT) {
      sky(rgb,t,0,0,32,22);
      box(0,22,32,10,navy);
      label(hm,16,22,cream,true);
    } else {  // Orbit: 60 positions around a square, with a comet following the seconds.
      for (int i = 0; i < 60; i++) {
        const int p = 2*(i%15), age = (t.second-i+60)%60;
        const int x = i < 15 ? p : i < 30 ? 30 : i < 45 ? 30-p : 0;
        const int y = i < 15 ? 0 : i < 30 ? p : i < 45 ? 30 : 30-p;
        if (age < 8 || i%5 == 0) box(x,y,2,2,!age ? cream : age < 4 ? pink : age < 8 ? purple : navy);
      }
      label(weekday,16,4,purple); label(hm,16,11,mint,true); label(date,16,23,gold);
    }
  }
  static const char *dayName(int weekday) {
    static const char *const DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    return DAYS[(weekday % 7 + 7) % 7];
  }
  /** The day of the week and of the month, "SUN 20", in the small font, in a softer color. */
  static void dayLine(uint8_t *rgb, const Time &t, int y, const uint8_t c[3], Backdrop b) {
    char day[12]; snprintf(day, sizeof day, "%s %d", dayName(t.weekday), t.day % 100);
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
        const int px = ix + (k & 1), py = iy + (k >> 1); if (px < 0 || px >= W || py < 0 || py >= H) continue; cell(rgb,px,py,[&](uint8_t *p) {
        for (int ch = 0; ch < 3; ch++) { const int have = L.from8[p[ch]], want = L.from8[c[ch]], v = have + (int) ((want - have) * fminf(1, share[k] * 1.6f)); if (v > have) p[ch] = L.to8[v]; }
        });
      }
    }
  }
  /** A thin bar along the bottom: what has played in the color, the rest faint. */
  static void bar(uint8_t *rgb, float progress, const uint8_t c[3]) {
    const float done = progress * artpanel::W; const Linear &L = Linear::get();
    for (int x = 0; x < artpanel::W; x++) {
      const float part = fminf(1, fmaxf(0, done - x)); uint8_t *p = rgb + ((artpanel::H - 1) * artpanel::W + x) * 3;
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
  FramePixels cover_{}, image_{}, shown_{}, from_{}; char words_[160] = ""; uint32_t wordsAt_ = 0, fadeAt_ = 0; bool fading_ = false, started_ = false, over_ = false; Base base_ = Base::CLOCK;
};

}  // namespace artpanel
}  // namespace esphome
