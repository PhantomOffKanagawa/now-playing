// Letters for 32x32 LEDs: a small font five LEDs high for titles, artists and notices, and large digits nine LEDs high for the clock.
// The small font has capitals only; small letters are written as capitals, and letters with accents as the letter without, so that
// "Beyoncé" and "Sigur Rós" stay readable. Nothing of Arduino or ESPHome is included here (test/core.cpp).
#pragma once
#include <cstdint>
#include <cstring>

namespace esphome {
namespace artpanel {

/** One letter of the small font: how wide, and five rows with the left dot highest. */
struct Glyph {
  uint8_t w, row[5];
};

/** The small font from the space (32) to the tilde (126), written as dots so that it can be read and changed here. */
class Font {
 public:
  static const Font &get() {
    static const Font font;
    return font;
  }
  const Glyph &operator[](char c) const {
    const unsigned char u = (unsigned char) c;
    if (u >= 'a' && u <= 'z') return glyphs_[u - 'a' + 'A' - 32];
    return u >= 32 && u < 127 ? glyphs_[u - 32] : glyphs_['?' - 32];
  }
  /** The letters from the space on, indexed by their code minus 32: what the screens of hotspot.h take. */
  const Glyph *table() const { return glyphs_; }
  /** How wide a text is, with one LED between two letters. */
  int width(const char *text) const {
    int w = -1;
    for (const char *s = text; *s; s++) w += (*this)[*s].w + 1;
    return w < 0 ? 0 : w;
  }

 private:
  Font() {
    static const char *const DOTS[95] = {
        "00 00 00 00 00", "1 1 1 0 1", "101 101 000 000 000", "01010 11111 01010 11111 01010", "011 110 010 011 110", "101 001 010 100 101",
        "0100 1010 0101 1010 0101", "1 1 0 0 0", "01 10 10 10 01", "10 01 01 01 10", "000 101 010 101 000", "000 010 111 010 000",
        "00 00 00 01 10", "00 00 11 00 00", "0 0 0 0 1", "001 001 010 100 100", "111 101 101 101 111", "01 11 01 01 01",
        "110 001 010 100 111", "110 001 010 001 110", "101 101 111 001 001", "111 100 110 001 110", "011 100 111 101 111",
        "111 001 010 010 010", "111 101 111 101 111", "111 101 111 001 110", "0 1 0 1 0", "00 01 00 01 10", "001 010 100 010 001",
        "000 111 000 111 000", "100 010 001 010 100", "110 001 010 000 010", "01110 10001 10111 10000 01110", "010 101 111 101 101",
        "110 101 110 101 110", "011 100 100 100 011", "110 101 101 101 110", "111 100 110 100 111", "111 100 110 100 100",
        "011 100 101 101 011", "101 101 111 101 101", "1 1 1 1 1", "001 001 001 101 010", "101 101 110 101 101", "100 100 100 100 111",
        "10001 11011 10101 10001 10001", "1001 1101 1011 1001 1001", "010 101 101 101 010", "110 101 110 100 100", "0110 1001 1001 1011 0111",
        "110 101 110 101 101", "011 100 010 001 110", "111 010 010 010 010", "101 101 101 101 111", "101 101 101 101 010",
        "10001 10001 10101 10101 01010", "101 101 010 101 101", "101 101 010 010 010", "111 001 010 100 111", "11 10 10 10 11",
        "100 100 010 001 001", "11 01 01 01 11", "010 101 000 000 000", "000 000 000 000 111", "10 01 00 00 00",
        // a to z are never used (capitals instead), but keep their places
        "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0", "0",
        "011 010 110 010 011", "1 1 1 1 1", "110 010 011 010 110", "0000 0101 1010 0000 0000"};
    for (int i = 0; i < 95; i++) {
      Glyph &g = glyphs_[i]; g = Glyph{0, {0, 0, 0, 0, 0}};
      const char *s = DOTS[i]; int r = 0, w = 0;
      for (; *s && r < 5; s++) {
        if (*s == ' ') { r++; w = 0; continue; }
        g.row[r] = (uint8_t) (g.row[r] << 1 | (*s == '1')); w++; if (w > g.w) g.w = (uint8_t) w;
      }
    }
  }
  Glyph glyphs_[95];
};

/** The large digits of the clock: five LEDs wide and nine high, each row from the left. */
inline const uint8_t *bigDigit(int d) {
  static const uint8_t DIGITS[10][9] = {
      {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}, {0x04, 0x0c, 0x14, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1f},
      {0x0e, 0x11, 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f}, {0x0e, 0x11, 0x01, 0x01, 0x06, 0x01, 0x01, 0x11, 0x0e},
      {0x02, 0x06, 0x0a, 0x12, 0x12, 0x1f, 0x02, 0x02, 0x02}, {0x1f, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x01, 0x11, 0x0e},
      {0x0e, 0x10, 0x10, 0x1e, 0x11, 0x11, 0x11, 0x11, 0x0e}, {0x1f, 0x01, 0x02, 0x02, 0x04, 0x04, 0x08, 0x08, 0x08},
      {0x0e, 0x11, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x11, 0x0e}, {0x0e, 0x11, 0x11, 0x11, 0x0f, 0x01, 0x01, 0x01, 0x0e}};
  return DIGITS[d < 0 || d > 9 ? 0 : d];
}

/** A title or a name as the small font can write it: UTF-8 in, ASCII out. Letters with accents lose them, curly quotes and long
 *  dashes become plain ones, and everything else outside ASCII becomes a space, never two in a row. Returns the length. */
inline size_t plainText(const char *in, char *out, size_t room) {
  // From U+00C0 to U+00FF, the letter without its accent.
  static const char LATIN[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
  size_t n = 0; if (!room) return 0;
  const auto put = [&](char c) { if (c == ' ' && (n == 0 || out[n - 1] == ' ')) return; if (n + 1 < room) out[n++] = c; };
  for (const unsigned char *s = (const unsigned char *) in; *s;) {
    uint32_t cp = *s; int len = 1;
    if (cp >= 0xf0) { len = 4; cp &= 7; } else if (cp >= 0xe0) { len = 3; cp &= 15; } else if (cp >= 0xc0) { len = 2; cp &= 31; } else if (cp >= 0x80) { s++; continue; }
    bool whole = true; for (int i = 1; i < len; i++) { if ((s[i] & 0xc0) != 0x80) { whole = false; break; } cp = cp << 6 | (s[i] & 0x3f); }
    if (!whole) { s++; continue; }
    s += len;
    if (cp < 32) put(' ');
    else if (cp < 127) put((char) cp);
    else if (cp >= 0xc0 && cp <= 0xff) put(LATIN[cp - 0xc0]);
    else if (cp == 0x2018 || cp == 0x2019 || cp == 0x2032) put('\'');
    else if (cp == 0x201c || cp == 0x201d) put('"');
    else if (cp == 0x2010 || cp == 0x2013 || cp == 0x2014 || cp == 0x2212) put('-');
    else if (cp == 0x2026) { put('.'); put('.'); put('.'); }
    else if (cp == 0x00d7) put('x');
    else put(' ');
  }
  while (n && out[n - 1] == ' ') n--;
  out[n] = 0; return n;
}

}  // namespace artpanel
}  // namespace esphome
