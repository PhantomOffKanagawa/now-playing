// Spotify on the panel itself: asking what plays, and the keys, with the sign-in the setup site made (docs/SPOTIFY.md). One encrypted
// connection at a time, never while a cover is fetched; each connection is made, used once and closed again, so that its 27 KB are free in
// between. The parts that need no chip are in spotify.h.
#pragma once
#include <string>
#include "media.h"
#include "spotify.h"
#include "stream.h"

namespace BearSSL { class WiFiClientSecure; class X509List; class Session; }

namespace esphome {
namespace artpanel {

class ArtPanel;

class SpotifyLink {
 public:
  /** What the keys ask of Spotify, one bit each. */
  enum : uint8_t { PLAY_PAUSE = 1, NEXT = 2, PREVIOUS = 4, LOUDER = 8, QUIETER = 16 };
  explicit SpotifyLink(ArtPanel *panel) : panel_(panel) {}
  /** One step; called on every pass of ESPHome's loop. `asking`: whether to ask what plays (the source is Spotify, or both). */
  void step(bool asking);
  bool busy() const { return phase_ != IDLE; }
  /** Lets go of the connection kept open between polls, for its memory: before a cover is fetched (fetch.cpp). */
  void release() { if (phase_ == IDLE) close(); }
  /** A new sign-in arrived (the settings spotify-client and spotify-token were just kept): it is tried at once, and the LEDs say how it went. */
  void signed_in_anew();
  /** A word about the sign-in from outside (artpanel.cpp), into the status. */
  void said_outside(const char *text) { said(text, true); }
  /** Forgets the sign-in: the token is gone from the settings, and Spotify shows nothing any more. */
  void forget();
  void command(uint8_t bits) { if (signed_in()) commands_ |= bits; }
  bool signed_in() const;
  const Media &media() const { return media_; }
  const std::string &status() const { return status_; }

 private:
  enum Job : uint8_t { NO_JOB, REFRESH, PLAYER, COMMAND };
  enum Phase : uint8_t { IDLE, HEAD, BODY };
  bool start(Job job);
  void head(); void body(); void finish(bool complete); void close();
  void said(const std::string &text, bool warn = false);
  ArtPanel *panel_;
#ifdef USE_ESP32
  class Transport *client_ = nullptr;
#else
  BearSSL::WiFiClientSecure *client_ = nullptr; BearSSL::X509List *roots_ = nullptr; BearSSL::Session *apiSession_ = nullptr, *accountSession_ = nullptr;
#endif
  bool keptApi_ = false, reused_ = false;
  Phase phase_ = IDLE; Job job_ = NO_JOB; uint8_t commands_ = 0, sent_ = 0; Head head_; Dechunk dechunk_; std::string line_;
  Playback *playback_ = nullptr; TokenAnswer *token_ = nullptr; long left_ = -1;
  uint32_t began_ = 0, nextPoll_ = 0, nextTry_ = 0, accessUntil_ = 0, nothingSince_ = 0; int before_ = 0, least_ = 0;
  std::string access_, status_ = "not signed in";
  Media media_; Schedule schedule_; int volume_ = -1; bool told_ = false, fresh_ = false;
};

}  // namespace artpanel
}  // namespace esphome
