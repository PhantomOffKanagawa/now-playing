// Spotify on the panel itself: signing in, asking what plays, and the keys. One encrypted connection at a time, never while a cover is
// fetched; each connection is made, used once and closed again, so that its 27 KB are free in between. The parts that need no chip are in
// spotify.h. docs/SPOTIFY.md says how it fits together and what the owner does on Spotify's side.
#pragma once
#include <string>
#include "media.h"
#include "spotify.h"
#include "stream.h"

namespace BearSSL { class WiFiClientSecure; class X509List; }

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
  /** Starts a sign-in: the address of Spotify's page for it, or empty with the reason in status(). `host`: how the browser reached the panel. */
  std::string sign_in(const std::string &host);
  /** The address Spotify sent the browser back to, or its query: the code is exchanged for a token on one of the next steps. */
  void answer(const std::string &query);
  /** Forgets the sign-in: the token is gone from the settings, and Spotify shows nothing any more. */
  void forget();
  void command(uint8_t bits) { if (signed_in()) commands_ |= bits; }
  bool signed_in() const;
  const Media &media() const { return media_; }
  const std::string &status() const { return status_; }
  /** The redirect address in use: the setting, or the loopback one. */
  std::string redirect() const;
  /** The address of the last sign-in that was started, for two minutes, for the panel's page to open. */
  std::string fresh_sign_in() const;

 private:
  enum Job : uint8_t { NO_JOB, CODE, REFRESH, PLAYER, COMMAND };
  enum Phase : uint8_t { IDLE, HEAD, BODY };
  bool start(Job job);
  void head(); void body(); void finish(bool complete); void close();
  void said(const std::string &text, bool warn = false);
  ArtPanel *panel_; BearSSL::WiFiClientSecure *client_ = nullptr; BearSSL::X509List *roots_ = nullptr;
  Phase phase_ = IDLE; Job job_ = NO_JOB; uint8_t commands_ = 0, sent_ = 0; Head head_; Dechunk dechunk_; std::string line_;
  Playback *playback_ = nullptr; TokenAnswer *token_ = nullptr; long left_ = -1;
  uint32_t began_ = 0, nextPoll_ = 0, nextTry_ = 0, accessUntil_ = 0, nothingSince_ = 0, signInAt_ = 0; int before_ = 0, least_ = 0;
  std::string access_, code_, verifier_, nonce_, signInUrl_, usedRedirect_, status_ = "not signed in";
  Media media_; Schedule schedule_; int volume_ = -1; bool told_ = false;
};

}  // namespace artpanel
}  // namespace esphome
