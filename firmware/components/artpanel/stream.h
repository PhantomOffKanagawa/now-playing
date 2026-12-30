// A picture as it arrives over the network, read by decoders that want a file: the head of an HTTP answer, a body sent in chunks, and
// a window of bounded size that slides over the body as the decoder reads it. The decoders (decode.cpp) read forward and step back
// only a little (PNGdec reads the first bytes twice; JPEGDEC skips over parts it does not need), so a window of a few KB serves a file
// of any size, and a small cover never has to wait for the network once it is in. Nothing of Arduino or ESPHome is included here.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <string>

namespace esphome {
namespace artpanel {

/** Where bytes come from: the network on the panel, a file on a computer. */
class Feed {
 public:
  virtual ~Feed() = default;
  /** Up to `most` bytes into `to`: how many came, 0 at the end, negative when it failed. May wait for them, or answer LATER when told not to. */
  virtual int pull(uint8_t *to, int most) = 0;
  static constexpr int LATER = -100;
};

/** Bytes [base, base + length) of a file, in `room` bytes of memory. A read before base fails: the window has slid past it. */
class Window {
 public:
  /** How far back from where it reads the window keeps bytes, for a decoder that steps back. */
  static constexpr int KEEP = 2048;
  Window(uint8_t *memory, int room, Feed *feed, long total) : buf_(memory), room_(room), feed_(feed), total_(total) {}
  /** A file that is all in memory already. */
  Window(const uint8_t *file, int size) : buf_(const_cast<uint8_t *>(file)), room_(size), length_(size), total_(size), ended_(true) {}
  /** Fills what room there is without reading anything: called while the panel waits, so that the decoder later waits less. */
  int prefill(int most) {
    if (ended_ || !feed_ || length_ >= room_) return 0;
    int want = room_ - length_; if (want > most) want = most;
    const int got = feed_->pull(buf_ + length_, want);
    if (got == Feed::LATER) return 0;
    if (got <= 0) { ended_ = true; failed_ = got < 0; return got; }
    length_ += got; return got;
  }
  /** Up to n bytes from `at`; fewer at the end of the file, -1 when `at` is before the window or the feed failed. */
  int read(long at, uint8_t *to, int n) {
    if (at < base_) return -1;
    while (at + n > base_ + length_ && !ended_) {
      if (length_ >= room_) {  // full: let go of what lies far enough behind (all of it, when the decoder jumps far ahead)
        long drop = at - base_ - KEEP; if (drop <= 0) break; if (drop > length_) drop = length_;
        memmove(buf_, buf_ + drop, length_ - drop); length_ -= (int) drop; base_ += drop;
        continue;
      }
      const int got = feed_ ? feed_->pull(buf_ + length_, room_ - length_) : 0;
      if (got <= 0) { ended_ = true; failed_ = got < 0; break; }
      length_ += got; pulled_ += got;
    }
    if (failed_ && at + n > base_ + length_) return -1;
    long have = base_ + length_ - at; if (have <= 0) return 0; if (have > n) have = n;
    memcpy(to, buf_ + (at - base_), (size_t) have); return (int) have;
  }
  /** How long the file is, as the server said; a large number when it did not. */
  long size() const { return total_ > 0 ? total_ : 1L << 26; }
  bool failed() const { return failed_; }
  int bufferCapacity() const { return room_; }
  bool full() const { return length_ >= room_; }
  bool ended() const { return ended_; }
  /** How many bytes came from the feed while a decoder waited (not by prefill): what the panel waited for. */
  long waited() const { return pulled_; }

 private:
  uint8_t *buf_; int room_; Feed *feed_ = nullptr; int length_ = 0; long total_ = -1, base_ = 0, pulled_ = 0; bool ended_ = false, failed_ = false;
};

/** The head of an HTTP answer, line by line. */
struct Head {
  int status = 0; long length = -1, retryAfter = 0; bool chunked = false, done = false, closing = false; std::string location, type;
  /** One line without its line end. False when the head is over (an empty line) or broken. */
  bool line(const char *text) {
    if (!status) { if (strncmp(text, "HTTP/1.", 7) || !strchr(text, ' ')) { done = true; status = -1; return false; } status = atoi(strchr(text, ' ') + 1); return true; }
    if (!*text) { done = true; return false; }
    const char *colon = strchr(text, ':'); if (!colon) return true;
    std::string name(text, colon - text); for (char &c : name) c = (char) tolower((unsigned char) c);
    const char *v = colon + 1; while (*v == ' ' || *v == '\t') v++;
    if (name == "content-length") length = atol(v);
    else if (name == "transfer-encoding") chunked = strstr(v, "chunked") != nullptr || strstr(v, "Chunked") != nullptr;
    else if (name == "location") location = v;
    else if (name == "content-type") type = v;
    else if (name == "retry-after") retryAfter = atol(v);
    else if (name == "connection") closing = strstr(v, "close") != nullptr || strstr(v, "Close") != nullptr;
    return true;
  }
};

/** A body sent in chunks, made whole again in place: hand it what arrived, it keeps only the bytes of the file. */
class Dechunk {
 public:
  /** Turns n bytes of what arrived into the bytes of the file, in the same place; returns how many. Sets ended() after the last chunk. */
  int take(uint8_t *data, int n) {
    int out = 0;
    for (int i = 0; i < n; i++) {
      const uint8_t c = data[i];
      switch (state_) {
        case SIZE:
          if (isxdigit(c)) { left_ = left_ * 16 + (c <= '9' ? c - '0' : (c | 32) - 'a' + 10); if (left_ > (1L << 26)) state_ = BROKEN; }
          else if (c == '\n') state_ = left_ ? DATA : TRAILER;
          else if (c == ';') state_ = EXTENSION;
          else if (c != '\r' && c != ' ') state_ = BROKEN;
          break;
        case EXTENSION: if (c == '\n') state_ = left_ ? DATA : TRAILER; break;
        case DATA: data[out++] = c; if (--left_ == 0) state_ = AFTER; break;
        case AFTER: if (c == '\n') { state_ = SIZE; left_ = 0; } break;
        case TRAILER: if (c == '\n') state_ = END; break;
        default: break;
      }
    }
    return out;
  }
  bool ended() const { return state_ == END; }
  bool broken() const { return state_ == BROKEN; }

 private:
  enum : uint8_t { SIZE, EXTENSION, DATA, AFTER, TRAILER, END, BROKEN } state_ = SIZE; long left_ = 0;
};

}  // namespace artpanel
}  // namespace esphome
