// The panel's own network, which it opens while it has no Wi-Fi: the password that every panel makes for itself, the QR code that joins a
// phone to it, what the LEDs show meanwhile, and what the two volume keys do about it. Nothing of Arduino, ESPHome or the engine is included
// here, so that a computer can compile and test it (test/core.cpp).
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace esphome { namespace artpanel {

/** The letters of a password that a panel makes, chosen by measuring the font of the names (font.h): each is three LEDs wide,
 * and every two of them differ in at least three LEDs that are in more than one row and more than one column, most in four or more. U and V
 * differ in two, H and K in one, 0 and 8 in one, so of each such group at most one is here. Left out as well is what people mix up when they
 * type: 0 and O, 1, I and L, 5 and S, 2 and Z, 8 and B, and the wider M, N, Q and W. Fourteen is the most that the font allows under this rule
 * (test/panel-core.test.mjs holds the alphabet against it): 3.8 bits a letter, and twelve of them are 45.7 bits. Whoever records a phone
 * joining and then tries passwords on a fast computer needs months for those, and minutes for eight (30 bits). */
inline constexpr char PASS_LETTERS[] = "ACDEJPTUXY3469";
constexpr int PASS_LETTER_COUNT = sizeof PASS_LETTERS - 1, PASS_LENGTH = 12;
/** A new password into `to`, which has room for PASS_LENGTH letters and a zero. dice: 32 random bits a call. A number from the uneven rest
 * at the top is thrown again, so that every letter is as likely as the others. */
template <class Dice> void makePassword(char *to, Dice dice) {
  const uint32_t fair = 0xffffffffu - 0xffffffffu % PASS_LETTER_COUNT;
  for (int i = 0, thrown = 0; i < PASS_LENGTH;) { const uint32_t r = dice(); if (r < fair || ++thrown > 64) to[i++] = PASS_LETTERS[r % PASS_LETTER_COUNT]; }
  to[PASS_LENGTH] = 0;
}
/** True for a password as makePassword() writes it. What was kept is only believed when it is one. */
inline bool ownPassword(const char *p) { if (strlen(p) != PASS_LENGTH) return false; for (; *p; p++) if (!strchr(PASS_LETTERS, *p)) return false; return true; }

/** What a phone's camera reads to join a network with a password: WIFI:T:WPA;S:<name>;P:<password>;; with a \ before the five signs that mean
 * something there. Returns the length, or -1 when `room` is too small. */
inline int joinText(char *to, int room, const char *name, const char *password) {
  int n = 0; const auto put = [&](const char *s, bool plain) { for (; *s; s++) { if (!plain && strchr("\\;,:\"", *s) && n < room) to[n++] = '\\'; if (n < room) to[n++] = *s; } };
  put("WIFI:T:WPA;S:", true); put(name, false); put(";P:", true); put(password, false); put(";;", true); if (n >= room) return -1; to[n] = 0; return n;
}

/** A QR code of version 3: 29 dots a side, the largest that 32 LEDs hold with an edge of light around it, one LED a dot. It holds 42 bytes at
 * level M, where 15 % of it may be misread, and 53 at level L (7 %); the next version is 33 dots and does not fit. One block of data, bytes
 * as they are, and the mask that the standard's count of bad patterns likes best. */
class Qr {
 public:
  static constexpr int DOTS = 29, MOST = 53, ALL = 70;
  /** mask: 0 to 7 for that one, as a test wants it; otherwise the best. False when the text is longer than MOST bytes: then there is no code. */
  bool make(const char *text, int mask = -1) {
    const int n = (int) strlen(text); if (n > MOST) return false; low_ = n > 42; const int room = low_ ? 55 : 44, spare = ALL - room;
    uint8_t all[ALL] = {}; int bit = 0; const auto put = [&](uint32_t v, int count) { for (int i = count - 1; i >= 0; i--, bit++) all[bit >> 3] |= (v >> i & 1) << (7 - (bit & 7)); };
    put(4, 4); put(n, 8); for (int i = 0; i < n; i++) put((uint8_t) text[i], 8); put(0, room * 8 - bit < 4 ? room * 8 - bit : 4); bit = (bit + 7) & ~7; for (uint8_t pad = 0xec; bit < room * 8; pad ^= 0xec ^ 0x11) put(pad, 8);
    // The bytes that mend a misread code: what is left when the data is divided by a fixed row of numbers (Reed and Solomon).
    uint8_t by[26] = {}, *rest = all + room, root = 1; by[spare - 1] = 1;
    for (int i = 0; i < spare; i++, root = times(root, 2)) for (int j = 0; j < spare; j++) { by[j] = times(by[j], root); if (j + 1 < spare) by[j] ^= by[j + 1]; }
    for (int i = 0; i < room; i++) { const uint8_t f = all[i] ^ rest[0]; memmove(rest, rest + 1, spare - 1); rest[spare - 1] = 0; for (int j = 0; j < spare; j++) rest[j] ^= times(by[j], f); }
    // What is the same in every code: the two dotted lines, the three large squares with their light edge, the small square, and the places of the format.
    memset(dark_, 0, sizeof dark_); memset(fixed_, 0, sizeof fixed_); for (int i = 0; i < DOTS; i++) { fix(6, i, i % 2 == 0); fix(i, 6, i % 2 == 0); }
    static const int8_t SQUARES[3][2] = {{3, 3}, {DOTS - 4, 3}, {3, DOTS - 4}};
    for (const auto &q : SQUARES) for (int dy = -4; dy <= 4; dy++) for (int dx = -4; dx <= 4; dx++) { const int x = q[0] + dx, y = q[1] + dy, far = abs(dx) > abs(dy) ? abs(dx) : abs(dy); if (x >= 0 && x < DOTS && y >= 0 && y < DOTS) fix(x, y, far != 2 && far != 4); }
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) fix(DOTS - 7 + dx, DOTS - 7 + dy, (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) != 1);
    format(0);
    // The data, in a path two dots wide that goes up and down from the bottom right and steps over the dotted line.
    int at = 0; for (int right = DOTS - 1; right >= 1; right -= 2) { if (right == 6) right = 5; for (int v = 0; v < DOTS; v++) for (int j = 0; j < 2; j++) { const int x = right - j, y = (right + 1) & 2 ? v : DOTS - 1 - v; if (!fixed(x, y) && at < ALL * 8) { if (all[at >> 3] >> (7 - (at & 7)) & 1) dark_[y] |= 1u << x; at++; } } }
    int best = mask & 7; if (mask < 0) { long least = -1; for (int m = 0; m < 8; m++) { flip(m); format(m); const long p = bad(); if (least < 0 || p < least) { least = p; best = m; } flip(m); } }
    flip(best); format(best); mask_ = best; return true;
  }
  bool dark(int x, int y) const { return dark_[y] >> x & 1; }
  int mask() const { return mask_; } bool low() const { return low_; }
 private:
  static uint8_t times(uint8_t a, uint8_t b) { int z = 0; for (int i = 7; i >= 0; i--) { z = (z << 1) ^ ((z >> 7) * 0x11d); z ^= ((b >> i) & 1) * a; } return (uint8_t) z; }
  bool fixed(int x, int y) const { return fixed_[y] >> x & 1; }
  void fix(int x, int y, bool on) { fixed_[y] |= 1u << x; if (on) dark_[y] |= 1u << x; else dark_[y] &= ~(1u << x); }
  /** The level and the mask, twice, in fifteen bits of which ten mend the other five. */
  void format(int mask) {
    const int data = (low_ ? 1 : 0) << 3 | mask; int rest = data; for (int i = 0; i < 10; i++) rest = (rest << 1) ^ ((rest >> 9) * 0x537); const int bits = (data << 10 | rest) ^ 0x5412; const auto b = [bits](int i) { return (bits >> i & 1) != 0; };
    for (int i = 0; i <= 5; i++) { fix(8, i, b(i)); } fix(8, 7, b(6)); fix(8, 8, b(7)); fix(7, 8, b(8));
    for (int i = 9; i < 15; i++) fix(14 - i, 8, b(i));
    for (int i = 0; i < 8; i++) { fix(DOTS - 1 - i, 8, b(i)); } for (int i = 8; i < 15; i++) { fix(8, DOTS - 15 + i, b(i)); } fix(8, DOTS - 8, true);
  }
  /** Turns the dots of the data round by one of the eight patterns; twice is as before. */
  void flip(int mask) {
    for (int y = 0; y < DOTS; y++) for (int x = 0; x < DOTS; x++) {
      bool turn = false;
      switch (mask) { case 0: turn = (x + y) % 2 == 0; break; case 1: turn = y % 2 == 0; break; case 2: turn = x % 3 == 0; break; case 3: turn = (x + y) % 3 == 0; break; case 4: turn = (x / 3 + y / 2) % 2 == 0; break;
        case 5: turn = x * y % 2 + x * y % 3 == 0; break; case 6: turn = (x * y % 2 + x * y % 3) % 2 == 0; break; default: turn = ((x + y) % 2 + x * y % 3) % 2 == 0; }
      if (turn && !fixed(x, y)) dark_[y] ^= 1u << x;
    }
  }
  /** How hard a code is to read, as the standard counts it: long runs of one color, blocks of four, what looks like a large square, and more dark than light or the other way. */
  long bad() const {
    long sum = 0; int darks = 0;
    for (int way = 0; way < 2; way++) for (int a = 0; a < DOTS; a++) {
      bool color = false; int run = 0, past[7] = {}; const auto note = [&](int length) { if (!past[0]) length += DOTS; memmove(past + 1, past, 6 * sizeof *past); past[0] = length; };
      const auto squares = [&]() { const int n = past[1]; const bool core = n > 0 && past[2] == n && past[3] == n * 3 && past[4] == n && past[5] == n; return (core && past[0] >= n * 4 && past[6] >= n ? 1 : 0) + (core && past[6] >= n * 4 && past[0] >= n ? 1 : 0); };
      for (int b = 0; b < DOTS; b++) { const bool d = way ? dark(a, b) : dark(b, a); if (d == color) { run++; if (run == 5) sum += 3; else if (run > 5) sum++; } else { note(run); if (!color) sum += squares() * 40; color = d; run = 1; } }
      if (color) { note(run); run = 0; } note(run + DOTS); sum += squares() * 40;
    }
    for (int y = 0; y < DOTS; y++) for (int x = 0; x < DOTS; x++) { const bool d = dark(x, y); darks += d; if (x + 1 < DOTS && y + 1 < DOTS && d == dark(x + 1, y) && d == dark(x, y + 1) && d == dark(x + 1, y + 1)) sum += 3; }
    const int total = DOTS * DOTS; return sum + ((abs(darks * 20 - total * 10) + total - 1) / total - 1) * 10;
  }
  uint32_t dark_[DOTS]{}, fixed_[DOTS]{}; int mask_ = 0; bool low_ = false;
};

/** How wide words are in the letters of the names, with one LED between two letters. font: from the space to Z (Glyph in types.h); what it
 * does not have is a space. */
template <class G> int wideOf(const G *font, const char *text) { int wide = -1; for (const char *s = text; *s; s++) wide += font[*s >= 32 && *s < 91 ? *s - 32 : 0].w + 1; return wide; }
/** Words in the middle of a line whose top is `top`, each dot `size` LEDs a side. */
template <class G> void write(uint8_t *rgb, int cols, int rows, const G *font, const char *text, int top, int size, uint8_t r, uint8_t g, uint8_t b) {
  int x = (cols - wideOf(font, text) * size) / 2;
  for (const char *s = text; *s; s++) {
    const G &l = font[*s >= 32 && *s < 91 ? *s - 32 : 0];
    for (int j = 0; j < 5 * size; j++) for (int i = 0; i < l.w * size; i++) if (l.row[j / size] >> (l.w - 1 - i / size) & 1 && x + i >= 0 && x + i < cols && top + j >= 0 && top + j < rows) { uint8_t *p = rgb + ((top + j) * cols + x + i) * 3; p[0] = r; p[1] = g; p[2] = b; }
    x += (l.w + 1) * size;
  }
}
/** The password as the LEDs show it, in one or two lines of at most 31 letters. One that the panel made is two lines of six, without a gap
 * that could be taken for a space. One
 * that was given to the build is shown when the font has all its letters (capitals, digits, - ' and .) and two lines of `cols` LEDs hold it.
 * Otherwise the lines say ON THE CARD, and the answer is false: the LEDs cannot say it. */
template <class G> bool passLines(const G *font, int cols, const char *password, char *one, char *two) {
  one[0] = two[0] = 0; const int n = (int) strlen(password);
  if (ownPassword(password)) { snprintf(one, 32, "%.6s", password); snprintf(two, 32, "%.6s", password + 6); return true; }
  bool fits = n > 0 && n < 32; for (const char *s = password; *s && fits; s++) fits = (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '-' || *s == '\'' || *s == '.';
  if (fits) { int k = 0; for (; k < n; k++) { one[k] = password[k]; one[k + 1] = 0; if (wideOf(font, one) > cols) break; } one[k] = 0; strcpy(two, password + k); fits = wideOf(font, two) <= cols; }
  if (!fits) { strcpy(one, "ON THE"); strcpy(two, "CARD"); } return fits;
}
/** The still screen while the panel's own network is open: WI-FI, the name of the network (or a long name on two lines), and the password,
 * on LEDs that are otherwise off.
 * Made for 32 LEDs a side and drawn larger on a panel that has a multiple of that. False when the LEDs are too few: nothing was drawn.
 * aside: the whole screen one LED to the right, when there is room, so that a screen that stays for hours does not wear the same LEDs. */
template <class G> bool passwordScreen(uint8_t *rgb, int cols, int rows, const G *font, const char *name, const char *one, const char *two, bool aside = false) {
  const int size = (cols < rows ? cols : rows) / 32, top = (rows - 32 * size) / 2;
  if (size < 1) return false;
  // A name too wide for one line, such as NOW PLAYING, takes two lines in place of the word WI-FI, split at its last space that fits.
  char first[33] = "WI-FI", second[33]; snprintf(second, sizeof second, "%s", name); bool split = false;
  if (wideOf(font, name) * size > cols)
    for (int k = (int) strlen(second) - 1; k > 0; k--)
      if (second[k] == ' ') { char a[33]; snprintf(a, sizeof a, "%.*s", k, name); if (wideOf(font, a) * size <= cols && wideOf(font, name + k + 1) * size <= cols) { snprintf(first, sizeof first, "%s", a); snprintf(second, sizeof second, "%s", name + k + 1); split = true; break; } }
  const int wide[4] = {wideOf(font, first), wideOf(font, second), wideOf(font, one), wideOf(font, two)}; int most = 0; for (int w : wide) most = w > most ? w : most;
  if (most * size > cols) return false;
  memset(rgb, 0, (size_t) cols * rows * 3);
  if (split) write(rgb, cols, rows, font, first, top + 2 * size, size, 70, 200, 255); else write(rgb, cols, rows, font, first, top + 2 * size, size, 70, 95, 130);
  write(rgb, cols, rows, font, second, top + 9 * size, size, 70, 200, 255);
  if (two[0]) { write(rgb, cols, rows, font, one, top + 18 * size, size, 255, 255, 255); write(rgb, cols, rows, font, two, top + 25 * size, size, 255, 255, 255); } else write(rgb, cols, rows, font, one, top + 21 * size, size, 255, 255, 255);
  if (aside && (most + 3) * size <= cols) for (int y = 0; y < rows; y++) { uint8_t *row = rgb + (size_t) y * cols * 3; memmove(row + size * 3, row, (size_t) (cols - size) * 3); memset(row, 0, (size_t) size * 3); }
  return true;
}
/** The QR code: every LED white, and off where the code has a dark dot. The code needs 29 LEDs and the standard asks for four light ones around
 * it; 32 LEDs leave one at the top and the left and two at the bottom and the right. False when the LEDs are too few: nothing was drawn. */
inline bool codeScreen(uint8_t *rgb, int cols, int rows, const Qr &qr) {
  const int size = (cols < rows ? cols : rows) / (Qr::DOTS + 2), left = (cols - Qr::DOTS * size) / 2, top = (rows - Qr::DOTS * size) / 2; if (size < 1) return false;
  memset(rgb, 255, (size_t) cols * rows * 3); for (int y = 0; y < Qr::DOTS * size; y++) for (int x = 0; x < Qr::DOTS * size; x++) if (qr.dark(x / size, y / size)) memset(rgb + ((top + y) * cols + left + x) * 3, 0, 3);
  return true;
}
/** A few short lines in white on LEDs that are otherwise off, for a moment: what a key has just done. */
template <class G> void notice(uint8_t *rgb, int cols, int rows, const G *font, const char *const *lines, int count) {
  memset(rgb, 0, (size_t) cols * rows * 3); for (int i = 0; i < count; i++) write(rgb, cols, rows, font, lines[i], (rows - count * 7 + 2) / 2 + i * 7, 1, 255, 255, 255);
}
/** The small sign in the top right corner of the picture while the panel's own network is open: a dot with a quarter of a ring around it. */
inline void openSign(uint8_t *rgb, int cols, int rows) {
  static const int8_t SPOTS[5][2] = {{0, 2}, {0, 0}, {1, 0}, {2, 1}, {2, 2}}; if (cols < 8 || rows < 8) return;
  for (const auto &d : SPOTS) { uint8_t *p = rgb + ((1 + d[1]) * cols + cols - 4 + d[0]) * 3; p[0] = 190; p[1] = 225; p[2] = 255; }
}

/** Beside the two brightness keys an LED glows and fades, the upper one brighter: they change how bright the password and the code are while
 * those show. up, down: the LED nearest each key, counted row by row from the top left, or negative when the board does not say. On the code
 * they are in the outermost light column, which the code does not need. */
inline void keyHint(uint8_t *rgb, int cols, int rows, int up, int down, uint32_t now) {
  const uint32_t at = now % 1600; const int wave = at < 800 ? (int) at : 1600 - (int) at; const int spots[2] = {up, down}, least[2] = {120, 30}, most[2] = {255, 110};
  for (int i = 0; i < 2; i++) if (spots[i] >= 0 && spots[i] < cols * rows) { const int level = least[i] + (most[i] - least[i]) * wave / 800; uint8_t *p = rgb + spots[i] * 3; p[0] = (uint8_t) level; p[1] = (uint8_t) (level * 5 / 8); p[2] = 0; }
}

/** While the panel's own network is open the words come by once a minute, the first time after five seconds. since: milliseconds since it
 *  opened. Returns how far they have moved, at 14 LEDs a second, or -1 between two passes. */
inline int hintShift(uint32_t since) { const uint32_t at = (since + 55000) % 60000; return at < 30000 ? (int) (at * 14 / 1000) : -1; }

/** The words that pass over the picture of a panel that lost its Wi-Fi. They are made from the name alone: the password is never in words that pass. */
inline void lostWords(char *to, size_t size, const char *name) { snprintf(to, size, "NO WI-FI - VOLUME UP SHOWS THE PASSWORD OF %s", name); }

/** The two volume keys. One of them alone, when it is let go: plus shows the name and the password, minus the QR code. Both held for HOLD:
 * the panel's own network is turned off, once for each time they are held. Pressed together for less, as a hand brushing over them does,
 * they do nothing, and neither does letting go of them one after the other. Two seconds without a countdown: it loses nothing, and either
 * key brings the network back. Erasing everything is on the other pair of keys, for a second and a half and then ten more. */
struct HotspotKeys {
  static constexpr uint32_t HOLD = 2000; enum : uint8_t { NONE, TEXT, CODE, OFF };
  bool plus = false, minus = false, two = false, spent = false; uint32_t since = 0;
  /** Called for every picture. busy: something else has the keys, such as the countdown before everything is erased; then they do nothing until all are let go. */
  int step(bool up, bool down, bool busy, uint32_t now) {
    int does = NONE; if (busy) spent = true;
    if (!up && !down) { if (!spent && plus != minus) does = plus ? TEXT : CODE; plus = minus = two = spent = false; return does; }
    plus |= up; minus |= down; if (!up || !down) { two = false; return NONE; }
    if (!two) { two = true; since = now; } else if (!spent && now - since >= HOLD) { spent = true; does = OFF; }
    return does;
  }
};

/** How the panel stands with Wi-Fi: on none with its own network closed, its own network open on a panel that knows no Wi-Fi, the same on a
 * panel that knows one and cannot find it, or on Wi-Fi. */
enum Net : uint8_t { ALONE, OPEN_NEW, OPEN_LOST, JOINED };

/** What the LEDs show about the panel's own network, and what the keys ask of the firmware's Wi-Fi.
 * - A panel that knows no Wi-Fi shows the name and the password as soon as its network is open, or the code if that was asked for last, and
 *   keeps showing it until it is on Wi-Fi or its network is turned off: nothing passes over the picture that says the password.
 * - One that lost its Wi-Fi keeps its picture, with the small sign and words that say which key shows the password: a router that restarts is
 *   no reason to cover the picture. There a volume key shows the password or the code for STAY.
 * - A volume key opens the network if it was turned off.
 * - A screen that stays for hours: after REST without a key it is no brighter than RESTING, and the password moves one LED aside and back
 *   every MOVE, so that the same LEDs are not lit all the time.
 * - The password and the code are as bright as `level`, whatever the panel is set to: half when they come, and the brightness keys change it
 *   by a tenth while they show. The code is never brighter than half: bare LEDs flare in a camera, and the dots run together.
 * - Both volume keys held close the network for good, with a notice for SIGN. On a panel that is on Wi-Fi the connection stays, and its
 *   own network will not open when the Wi-Fi is lost; a volume key there allows it again. */
struct HotspotShow {
  static constexpr uint32_t STAY = 120000, SIGN = 3000, REST = 600000, MOVE = 300000;
  enum Screen : uint8_t { PICTURE, TEXT, CODE, OFF, STAYS, SET }; enum Ask : uint8_t { NOTHING, OPEN, ALLOW, CLOSE };
  static constexpr float USUAL = .5f, CODE_MOST = .5f, RESTING = .25f;
  Screen screen = PICTURE, chosen = TEXT; bool byKey = false; uint32_t since = 0, touched = 0; Net was = ALONE; float level = USUAL;
  /** Called for every picture. key: what HotspotKeys said. code: there is a QR code to show. brighter: 1 or -1 for a press of a brightness key. Returns what the firmware is to do, once. */
  Ask step(Net net, int key, bool code, uint32_t now, int brighter = 0) {
    Ask ask = NOTHING; const bool words = screen == TEXT || screen == CODE; const auto show = [&](Screen s, bool by) { if (!words) level = USUAL; screen = s; byKey = by; since = touched = now; };
    if (words && brighter) touched = now;
    if (words && brighter) level = level + brighter * .1f < .1f ? .1f : level + brighter * .1f > 1 ? 1 : level + brighter * .1f;
    if (key == HotspotKeys::OFF) { show(net == JOINED ? STAYS : OFF, true); ask = CLOSE; }
    else if (key != HotspotKeys::NONE) { if (net == JOINED) { show(SET, true); ask = ALLOW; } else { chosen = key == HotspotKeys::CODE && code ? CODE : TEXT; show(chosen, true); ask = OPEN; } }
    else if (net == OPEN_NEW && screen == PICTURE) show(chosen == CODE && code ? CODE : TEXT, false);
    else if (words && net == JOINED) screen = PICTURE;
    else if (screen != PICTURE && !(words && net == OPEN_NEW) && now - since >= (words ? STAY : SIGN)) screen = PICTURE;
    if (screen == CODE && level > CODE_MOST) level = CODE_MOST;
    was = net; return ask;
  }
  bool words() const { return screen == TEXT || screen == CODE; }
  /** How bright the password or the code is now. */
  float light(uint32_t now) const { return now - touched >= REST && level > RESTING ? RESTING : level; }
  /** Whether the password stands one LED aside now. */
  bool aside(uint32_t now) const { return (now - since) / MOVE & 1; }
  /** The small sign and the passing words belong to the picture while the network is open. */
  bool sign(Net net) const { return screen == PICTURE && (net == OPEN_NEW || net == OPEN_LOST); }
};
} }
