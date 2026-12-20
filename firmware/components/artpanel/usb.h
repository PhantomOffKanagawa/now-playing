// Settings over the cable (native/USB.md): the lines of the protocol, apart from where the bytes come from and from what the settings are.
// The serial port carries the log, Improv and this, so the reader here takes its own lines out of what arrives and hands on every other byte in
// order. Nothing of Arduino or ESPHome is included, so that a computer can compile and test it (test/core.cpp); usb_port.cpp is the other half.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace esphome { namespace artpanel {

/** A text as a JSON string with its quotes, into `to`. Returns how many bytes it wrote, without the zero; what does not fit is cut at a whole
 * letter, and the closing quote is always there. */
inline size_t jsonText(char *to, size_t size, const char *text) {
  size_t n = 0; if (size < 3) { if (size) to[0] = 0; return 0; }
  to[n++] = '"';
  for (const unsigned char *s = (const unsigned char *) text; *s; s++) {
    char piece[8]; size_t len = 1; piece[0] = (char) *s;
    if (*s == '"' || *s == '\\') { piece[0] = '\\'; piece[1] = (char) *s; len = 2; } else if (*s < 32) len = (size_t) snprintf(piece, sizeof piece, "\\u%04x", *s);
    else if (*s >= 0xc0) { len = *s >= 0xf0 ? 4 : *s >= 0xe0 ? 3 : 2; bool whole = true; for (size_t i = 1; i < len; i++) whole = whole && (s[i] & 0xc0) == 0x80; if (!whole) continue; memcpy(piece, s, len); s += len - 1; }
    else if (*s >= 0x80) continue; // a byte that belongs to no letter
    if (n + len + 2 > size) break;
    memcpy(to + n, piece, len); n += len;
  }
  to[n++] = '"'; to[n] = 0; return n;
}

/** A number as `set` takes it: digits with a decimal point and a sign, nothing else, and between min and max. */
inline bool usbNumber(const char *text, float min, float max, float &to) {
  if (!*text || strlen(text) > 24) return false;
  for (const char *c = text; *c; c++) if (!(*c >= '0' && *c <= '9') && *c != '.' && !(c == text && (*c == '-' || *c == '+'))) return false;
  char *end; const double v = strtod(text, &end); if (*end || end == text || !(v >= min && v <= max)) return false;
  to = (float) v; return true;
}
/** on or off, as `set` takes it for a switch: 1, 0 or neither (-1). */
inline int usbSwitch(const char *text) { return !strcmp(text, "on") ? 1 : !strcmp(text, "off") ? 0 : -1; }
/** A number as JSON: without needless zeros, and null when there is none. */
inline size_t jsonNumber(char *to, size_t size, float v) {
  if (!(v == v) || v > 3e38f || v < -3e38f) return (size_t) snprintf(to, size, "null");
  int n = snprintf(to, size, "%.3f", (double) v); if (n >= (int) size) n = (int) size - 1;
  while (n > 1 && to[n - 1] == '0') n--;
  if (n > 1 && to[n - 1] == '.') n--;
  to[n] = 0; if (!strcmp(to, "-0")) { strcpy(to, "0"); n = 1; } return (size_t) n;
}

/** What the settings are made of, as the port needs them. `i` counts the things from 0 in an order that stays the same. */
struct UsbThings {
  virtual ~UsbThings() = default;
  virtual int count() = 0;
  /** The id of thing i, zero-ended, into `to`. */
  virtual void id(int i, char *to, size_t size) = 0;
  /** The JSON members that describe thing i, from `"id":` on, without braces: kind, name, value and what belongs to the kind. */
  virtual size_t thing(int i, char *to, size_t size) = 0;
  /** How many options thing i has to choose from (0 when it is no select), and option k as it is written. */
  virtual int options(int i) = 0;
  virtual const char *option(int i, int k) = 0;
  /** Changes thing i. Returns nullptr and its value now as JSON in `now`, or the error: "read only" or "bad value". */
  virtual const char *set(int i, const char *value, char *now, size_t size) = 0;
  /** Presses thing i. Returns nullptr, or "read only" when it is no button. */
  virtual const char *press(int i) = 0;
  /** The JSON members of the answer to hello: name, version, board. */
  virtual size_t hello(char *to, size_t size) = 0;
  /** What the panel wrote down about its own network (portal.h): how many notes, and the JSON members of note k, the oldest first. */
  virtual int notes() { return 0; }
  virtual size_t note(int k, char *to, size_t size) { (void) k; (void) size; to[0] = 0; return 0; }
  /** How many bytes can be written now without waiting, and the writing. */
  virtual size_t room() = 0;
  virtual void write(const char *bytes, size_t len) = 0;
};

class UsbPort {
 public:
  static constexpr int MOST = 240, LINE = 400; // the longest line to the panel, and from it
  static constexpr size_t READY = 200;         // a line is written when the port has so much room: a port's buffer is smaller than a line, and the rest waits for the reader
  static constexpr uint32_t QUIET = 50;        // after so many ms of silence a line begins, whatever came before
  /** One byte that arrived, at `now` ms. Returns how many bytes are not for this protocol and go on to whoever else reads the port: they are in
   *  `on`, which has room for five. */
  int take(uint8_t byte, uint32_t now, uint8_t *on) {
    static const char FIRST[] = "NP1 "; const bool begins = start_ || now - last_ >= QUIET; last_ = now;
    if (mine_) { // inside a line of ours
      if (byte == '\n') { mine_ = false; start_ = true; if (drop_) return 0; if (long_) { long_ = false; fail_ = "too long"; } if (len_ && line_[len_ - 1] == '\r') len_--; line_[len_] = 0; ready_ = true; return 0; }
      if (drop_) return 0; // the line before has not been answered: this one is lost, and its sender asks again
      if (len_ < MOST) line_[len_++] = (char) byte; else long_ = true;
      return 0;
    }
    if (held_ == 0 && !begins) { start_ = byte == '\n'; on[0] = byte; return 1; }
    if (byte == (uint8_t) FIRST[held_]) { if (++held_ == 4) { held_ = 0; start_ = false; mine_ = true; drop_ = ready_; if (!drop_) { len_ = 0; long_ = false; fail_ = nullptr; } } return 0; }
    int n = 0; for (int i = 0; i < held_; i++) on[n++] = (uint8_t) FIRST[i]; held_ = 0; on[n++] = byte; start_ = byte == '\n'; return n; // it only began like one of ours
  }
  /** Whether a line waits for its answer or a list is still being sent. */
  bool busy() const { return ready_ || listing_ >= 0; }
  /** Whether a whole line waits for its answer. Whoever feeds take() does well to keep the next bytes until it is answered: then lines that are
   *  sent one right after the other are all answered, in order. A line that is fed while one waits is dropped. */
  bool waiting() const { return ready_; }
  /** Answers the line that arrived, and sends on what is left of a list while there is room. Call it again and again. */
  void work(UsbThings &things) {
    if (listing_ >= 0) { list(things); return; }
    if (!ready_) return;
    if (things.room() < READY) return;
    char *p = line_; char *end; const long seq = strtol(p, &end, 10);
    if (fail_ && !strcmp(fail_, "too long")) { const bool numbered = end != p && seq >= 0 && seq <= 65535; error(things, numbered ? (int) seq : -1, fail_); done(); return; }
    if (end == p || seq < 0 || seq > 65535 || (*end && *end != ' ')) { error(things, -1, "bad line"); done(); return; }
    while (*end == ' ') end++;
    char *word = end; while (*end && *end != ' ') end++;
    char *rest = end; if (*rest) { *rest++ = 0; }
    seq_ = (int) seq;
    if (!*word) error(things, seq_, "bad line");
    else if (!strcmp(word, "hello")) { char out[LINE]; int n = snprintf(out, sizeof out, "NP1 {\"seq\":%d,\"ok\":true,\"np\":1,", seq_); n += (int) things.hello(out + n, sizeof out - n - 24); n += snprintf(out + n, sizeof out - n, ",\"count\":%d}\r\n", things.count()); things.write(out, (size_t) n); }
    else if (!strcmp(word, "list")) { listing_ = 0; until_ = things.count(); option_ = -1; sent_ = 0; notes_ = false; done(); list(things); return; }
    else if (!strcmp(word, "portal")) { listing_ = 0; until_ = things.notes(); option_ = -1; sent_ = 0; notes_ = true; done(); list(things); return; }
    else if (!strcmp(word, "get") || !strcmp(word, "set") || !strcmp(word, "press")) {
      char *id = rest; while (*rest && *rest != ' ') rest++;
      if (*rest) *rest++ = 0;
      const int i = find(things, id);
      if (i < 0) error(things, seq_, "unknown id");
      else if (word[0] == 'g') { listing_ = i; until_ = i + 1; option_ = -1; sent_ = 0; notes_ = false; done(); list(things); return; }
      else {
        char out[LINE], now[160] = ""; const char *no = word[0] == 's' ? things.set(i, rest, now, sizeof now) : things.press(i);
        if (no) error(things, seq_, no);
        else { int n = snprintf(out, sizeof out, "NP1 {\"seq\":%d,\"ok\":true,\"id\":", seq_); n += (int) jsonText(out + n, 80, id); if (word[0] == 's') n += snprintf(out + n, sizeof out - n, ",\"value\":%s", now); n += snprintf(out + n, sizeof out - n, "}\r\n"); things.write(out, (size_t) n); }
      }
    }
    else error(things, seq_, "unknown command");
    done();
  }

 private:
  char line_[MOST + 1]{}; int len_ = 0, held_ = 0, seq_ = 0, listing_ = -1, until_ = 0, option_ = -1, sent_ = 0; uint32_t last_ = 0; bool start_ = true, mine_ = false, ready_ = false, long_ = false, drop_ = false, notes_ = false; const char *fail_ = nullptr;
  void done() { ready_ = false; fail_ = nullptr; len_ = 0; }
  static int find(UsbThings &things, const char *id) { char is[80]; for (int i = 0, n = things.count(); i < n; i++) { things.id(i, is, sizeof is); if (!strcmp(is, id)) return i; } return -1; }
  static void error(UsbThings &things, int seq, const char *what) {
    char out[96]; const int n = seq < 0 ? snprintf(out, sizeof out, "NP1 {\"seq\":null,\"ok\":false,\"error\":\"%s\"}\r\n", what) : snprintf(out, sizeof out, "NP1 {\"seq\":%d,\"ok\":false,\"error\":\"%s\"}\r\n", seq, what);
    things.write(out, (size_t) n);
  }
  /** One line of a list for each call, when there is room: a thing, then its options in lines that stay under LINE, then the next; at the end the line with ok.
   *  One at a time, so that the pictures keep their rate while a list goes out. */
  void list(UsbThings &things) {
    char out[LINE + 8];
    if (ready_) { char *end; const long seq = strtol(line_, &end, 10); if (things.room() >= READY) { error(things, end != line_ && seq >= 0 && seq <= 65535 ? (int) seq : -1, "busy"); done(); } } // one command at a time
    if (things.room() < READY) return;
    {
      if (listing_ >= until_) { const int n = snprintf(out, sizeof out, "NP1 {\"seq\":%d,\"ok\":true,\"count\":%d}\r\n", seq_, sent_); things.write(out, (size_t) n); listing_ = -1; return; }
      if (notes_) { // a note may have come or gone since the list began: what is there now is sent
        const int all = things.notes(); if (listing_ >= all) { until_ = listing_; return; }
        int n = snprintf(out, sizeof out, "NP1 {\"seq\":%d,\"i\":%d,\"of\":%d,", seq_, listing_, all); n += (int) things.note(listing_, out + n, (size_t) (LINE - 4 - n)); n += snprintf(out + n, sizeof out - n, "}\r\n"); things.write(out, (size_t) n);
        sent_++; listing_++; return;
      }
      const int all = things.count();
      if (option_ < 0) {
        int n = snprintf(out, sizeof out, "NP1 {\"seq\":%d,\"i\":%d,\"of\":%d,", seq_, listing_, all); n += (int) things.thing(listing_, out + n, (size_t) (LINE - 4 - n)); n += snprintf(out + n, sizeof out - n, "}\r\n"); things.write(out, (size_t) n);
        sent_++; if (things.options(listing_) > 0) option_ = 0; else listing_++;
        return;
      }
      char id[80]; things.id(listing_, id, sizeof id); const int most = things.options(listing_);
      int n = snprintf(out, sizeof out, "NP1 {\"seq\":%d,\"id\":", seq_); n += (int) jsonText(out + n, 80, id); n += snprintf(out + n, sizeof out - n, ",\"from\":%d,\"options\":[", option_);
      for (int k = 0; option_ < most; k++) { char one[100]; const size_t len = jsonText(one, sizeof one, things.option(listing_, option_)); if (n + (int) len + 8 > LINE) { if (k) break; } if (k) out[n++] = ','; memcpy(out + n, one, len); n += (int) len; option_++; }
      n += snprintf(out + n, sizeof out - n, "]}\r\n"); things.write(out, (size_t) n);
      if (option_ >= most) { option_ = -1; listing_++; }
    }
  }
};
} }
