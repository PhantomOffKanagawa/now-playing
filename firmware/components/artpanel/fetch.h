// Fetching a picture without stopping the picture on the LEDs. The second core draws whatever happens here; on this core the fetch goes in
// steps between ESPHome's other work: connect, wait for the head of the answer, and fill a window of 12 KB while the rest of the answer
// arrives. Only then is it decoded, in one go, reading what did not fit into the window as the decoder needs it. A cover from Music
// Assistant (a few KB) is decoded without any waiting; a 640 pixel cover through Home Assistant (50 to 150 KB) waits for the network
// for what is beyond the window, which on the home's Wi-Fi is a few hundred milliseconds of ESPHome's loop, and none of the LEDs'.
#pragma once
#include <string>
#include "artpanel.h"

class WiFiClient;
namespace BearSSL { class X509List; class Session; }

namespace esphome {
namespace artpanel {

class Fetch : public Feed {
 public:
  static constexpr int WINDOW = 8 * 1024;
  explicit Fetch(ArtPanel *panel) : panel_(panel) {}
  /** Fetches `address` for `target`, in place of whatever is being fetched now. */
  void start(const std::string &address, ArtPanel::Target target, uint32_t seconds);
  /** One step; called for every pass of ESPHome's loop. */
  void step();
  bool busy() const { return state_ != IDLE; }
  /** Where a picture to show now is kept while it shows. */
  uint8_t *pushed() { return pushed_; }
  /** A picture that came to the local API whole (api.cpp): decoded at once. */
  void take(const uint8_t *file, int size, ArtPanel::Target target);

  int pull(uint8_t *to, int most) override;

 private:
  enum State : uint8_t { IDLE, CONNECT, HEAD, BODY } state_ = IDLE;
  void fail(const char *why); void finish(); void close(); void drop();
  bool ended() const;
  ArtPanel *panel_;
#ifdef USE_ESP32
  class Transport *client_ = nullptr;
#else
  WiFiClient *client_ = nullptr; BearSSL::X509List *roots_ = nullptr; BearSSL::Session *session_ = nullptr;
#endif
  Window *window_ = nullptr; uint8_t *memory_ = nullptr; Head head_; Dechunk dechunk_;
  std::string address_, line_; ArtPanel::Target target_ = ArtPanel::COVER; uint32_t began_ = 0, seconds_ = 0; long left_ = -1, bytes_ = 0;
  int redirects_ = 0, before_ = 0, least_ = 0; bool waiting_ = false, over_ = false, secure_ = false;
  FramePixels pushed_{};
  /** The next address, when the current one is still being fetched. */
  std::string nextAddress_; ArtPanel::Target nextTarget_ = ArtPanel::COVER; uint32_t nextSeconds_ = 0; bool next_ = false;
};

}  // namespace artpanel
}  // namespace esphome
