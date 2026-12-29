// SpotifyLink on the chip (spotify_link.h): the Arduino core's BearSSL client, checked against the roots in roots.h when "Check certificates"
// is on and the clock is known. Connecting and the handshake take the first core for a moment (the LEDs go on, they are the second core's);
// the answer is read in steps, as it arrives, into the JSON readers of spotify.h. No token is ever written to the log.
#ifdef USE_ESP32
#include "transport.h"
#else
#include <StackThunk.h>
#include "tls_stack.h"
#endif
#include "spotify_link.h"
#include "artpanel.h"
#include "board.h"
#include "roots.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/core/version.h"
#include "esphome/components/network/util.h"
#ifndef USE_ESP32
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#endif

namespace esphome {
namespace artpanel {
static const char *const TAG = "spotify";
/** Memory a connection takes (measured in the sister project Tidepool: 27.5 KB), and what has to stay free beside it. */
static constexpr int TLS_NEEDS = 25 * 1024, MARGIN = 12 * 1024;  // BearSSL's stack is static (stack_thunk.cpp)

bool SpotifyLink::signed_in() const { return !panel_->kept_text("spotify-token").empty() && !panel_->kept_text("spotify-client").empty(); }
void SpotifyLink::said(const std::string &text, bool warn) { status_ = text; if (warn) ESP_LOGW(TAG, "%s", text.c_str()); else ESP_LOGI(TAG, "%s", text.c_str()); }

void SpotifyLink::signed_in_anew() { close(); access_.clear(); commands_ = 0; fresh_ = true; nextTry_ = nextPoll_ = millis(); said("Signing in"); }

void SpotifyLink::forget() {
  close(); panel_->keep("spotify-token", std::string()); access_.clear(); commands_ = 0; fresh_ = false; media_.clear();
  said("not signed in"); ESP_LOGI(TAG, "The sign-in to Spotify was forgotten");
}

void SpotifyLink::close() {
  if (client_) { client_->stop(); delete client_; client_ = nullptr; }
#ifndef USE_ESP32
  delete roots_; roots_ = nullptr;
#endif
  delete playback_; playback_ = nullptr; delete token_; token_ = nullptr; phase_ = IDLE;
}

bool SpotifyLink::start(Job job) {
  const bool account = job == REFRESH; const char *host = account ? "accounts.spotify.com" : "api.spotify.com";
  // The connection to the API is kept open from one poll to the next (HTTP keep-alive): its 25 KB stay in place instead of being taken and
  // given back every 3 s, which left the heap in pieces, and the handshake is spared. The connection to the account server is closed after
  // its answer, as the token is refreshed once an hour.
  reused_ = !account && keptApi_ && client_ && client_->connected();
  if (reused_) { before_ = least_ = (int) panel_->free_memory(); began_ = millis(); }
  else {
  close();
  before_ = least_ = (int) panel_->free_memory();
  if (before_ < TLS_NEEDS + MARGIN) { char why[96]; snprintf(why, sizeof why, "Waiting for memory: %d KB free, a connection needs %d KB", before_ / 1024, (TLS_NEEDS + MARGIN) / 1024); said(why); nextTry_ = millis() + 10000; return false; }
  const bool check = panel_->kept("check-certificates") > 0; const time_t now = (time_t) panel_->epoch();
  if (check && now < 1767225600) { said("Waiting for the clock, to check Spotify's certificates"); nextTry_ = millis() + 5000; return false; }
#ifdef USE_ESP32
  client_ = new Transport(true);
#else
  // BearSSL reports error zero for DNS and TCP failures alike. Resolve first,
  // but still connect by name so TLS checks the hostname and sends SNI.
  IPAddress address;
  App.feed_wdt();
  if (!WiFi.hostByName(host, address, 5000) || !address.isSet() || address[0] == 127) {
    said(std::string("DNS failed for ") + host + ". Check the panel's DNS and network filters.", true);
    nextTry_ = nextPoll_ = millis() + schedule_.after(Schedule::ERROR); return false;
  }
  client_ = new BearSSL::WiFiClientSecure; client_->setBufferSizes(16384, 1024);  // Spotify's servers do not shorten their records
  BearSSL::Session *&session = account ? accountSession_ : apiSession_; if (!session) session = new BearSSL::Session;
  client_->setSession(session);  // the last session with that host is taken up again: a shorter handshake
  if (check) { roots_ = new BearSSL::X509List(SPOTIFY_ROOTS); client_->setTrustAnchors(roots_); client_->setX509Time(now); } else client_->setInsecure();
#endif
  client_->setTimeout(8000); App.feed_wdt();
  began_ = millis();
  if (!client_->connect(host, 443)) {
#ifdef USE_ESP32
    const auto reason = client_->error();
    close();
    said(std::string(host) + ": " + reason, true);
#else
    char err[100] = "";
    const int code = client_->getLastSSLError(err, sizeof err);
    close();
    // Do not keep trying a failed session on subsequent attempts.
    delete session; session = nullptr;
    if (code == 0) {
      said(std::string("Could not reach ") + host + ":443. Check the panel's internet access. Retrying automatically.", true);
    } else {
      said(std::string("TLS error ") + std::to_string(code) + " on " + host + ": " + err, true);
    }
#endif
    nextTry_ = nextPoll_ = millis() + schedule_.after(Schedule::ERROR); return false;
  }
  const int heap = (int) panel_->free_memory(); if (heap < least_) least_ = heap;
  ESP_LOGD(TAG, "Connected to %s in %u ms; memory free %d KB before, %d KB now", host, (unsigned) (millis() - began_), before_ / 1024, heap / 1024);
  keptApi_ = !account;
  }
  const std::string client = panel_->kept_text("spotify-client");
  std::string request;
  if (account) {
    const std::string form = spotifyRefreshBody(client, panel_->kept_text("spotify-token"));
    request = "POST /api/token HTTP/1.1\r\nHost: accounts.spotify.com\r\nContent-Type: application/x-www-form-urlencoded\r\nContent-Length: " + std::to_string(form.size()) + "\r\n";
    request += "User-Agent: now-playing/" ESPHOME_PROJECT_VERSION "\r\nConnection: close\r\n\r\n" + form;
    token_ = new TokenAnswer;
  } else {
    std::string line = "GET /v1/me/player?additional_types=episode";
    if (job == COMMAND) {
      const uint8_t c = commands_ & -commands_; commands_ &= ~c; sent_ = c;  // one at a time, the lowest first
      char path[64];
      if (c == PLAY_PAUSE) line = media_.playing() ? "PUT /v1/me/player/pause" : "PUT /v1/me/player/play";
      else if (c == NEXT) line = "POST /v1/me/player/next";
      else if (c == PREVIOUS) line = "POST /v1/me/player/previous";
      else { int v = volume_ < 0 ? 50 : volume_; v += c == LOUDER ? 10 : -10; v = v < 0 ? 0 : v > 100 ? 100 : v; volume_ = v; snprintf(path, sizeof path, "PUT /v1/me/player/volume?volume_percent=%d", v); line = path; }
      token_ = new TokenAnswer;  // for "error.message"
    } else playback_ = new Playback;
    request = line + " HTTP/1.1\r\nHost: api.spotify.com\r\nAuthorization: Bearer " + access_ + "\r\nUser-Agent: now-playing/" ESPHOME_PROJECT_VERSION "\r\n";
    if (job == COMMAND) request += "Content-Length: 0\r\n";
    request += "\r\n";  // and the connection stays open for the next poll
  }
  client_->write((const uint8_t *) request.data(), request.size());
  for (char &c : request) c = 0;  // what it held is a token
  job_ = job; head_ = Head(); dechunk_ = Dechunk(); line_.clear(); left_ = -1; phase_ = HEAD;
  return true;
}

void SpotifyLink::step(bool asking) {
  if (phase_ == HEAD) return head();
  if (phase_ == BODY) return body();
  if (!network::is_connected() || panel_->fetch_busy()) return;
  const uint32_t now = millis();
  if (!asking && media_.active()) media_.clear();  // Spotify is not the source any more: it shows nothing
  if (!asking && !commands_ && client_) close();  // nothing to ask: the kept connection goes, for its memory
  if ((int32_t) (now - nextTry_) < 0) return;  // after no connection, too little memory or no clock: nothing at all until then
  if (!signed_in()) return;
  if (!asking && !commands_) return;
  if (access_.empty() || (int32_t) (now - accessUntil_) >= 0) { start(REFRESH); return; }
  if (commands_) { start(COMMAND); return; }
  if ((int32_t) (now - nextPoll_) >= 0) start(PLAYER);
}

void SpotifyLink::head() {
  while (client_->available() > 0 && !head_.done) {
    const int c = client_->read(); if (c < 0) break; if (c == '\r') continue;
    if (c != '\n') { if (line_.size() < 300) line_ += (char) c; continue; }
    head_.line(line_.c_str()); line_.clear();
  }
  if (!head_.done) { if (millis() - began_ > 15000 || (!client_->connected() && client_->available() <= 0)) finish(false); return; }
  left_ = head_.chunked ? -1 : head_.length; phase_ = BODY;
  if (left_ == 0) finish(true);  // no body (204: nothing plays): over a kept connection nothing more would come to say so
  if (left_ == 0 || head_.status == 204) finish(true);
}

void SpotifyLink::body() {
  uint8_t buf[512];
  for (int round = 0; round < 8; round++) {
    const int heap = (int) panel_->free_memory(); if (heap < least_) least_ = heap;
    const int avail = client_->available();
    if (avail <= 0) break;
    int want = avail < (int) sizeof buf ? avail : (int) sizeof buf; if (!head_.chunked && left_ > 0 && want > left_) want = (int) left_;
    int n = client_->read(buf, want); if (n <= 0) break;
    if (!head_.chunked && left_ > 0) left_ -= n;
    if (head_.chunked) { n = dechunk_.take(buf, n); if (dechunk_.broken()) return finish(false); }
    if (playback_) playback_->take(buf, n); else if (token_) token_->take(buf, n);
    if (left_ == 0 || (head_.chunked && dechunk_.ended())) return finish(true);
  }
  if (!client_->connected() && client_->available() <= 0) return finish(left_ <= 0 && !(head_.chunked && !dechunk_.ended()));
  if (millis() - began_ > 20000) finish(false);
}

void SpotifyLink::finish(bool complete) {
  const uint32_t now = millis(); const int status = complete ? head_.status : -1; const Job job = job_;
  Playback *playback = playback_; TokenAnswer *token = token_; playback_ = nullptr; token_ = nullptr;
#ifndef USE_ESP32
  ESP_LOGD(TAG, "TLS stack used %u of %d bytes", (unsigned) stack_thunk_get_max_usage(), ARTPANEL_TLS_STACK);
#endif
  if (reused_ && !complete) {  // the server had closed the kept connection in the meantime: once more, over a new one, right away
    close(); delete playback; delete token; nextPoll_ = nextTry_ = now; reused_ = false;
    if (job == COMMAND) commands_ |= sent_;
    ESP_LOGD(TAG, "The kept connection was gone: connecting again");
    return;
  }
  const bool soon = job == PLAYER && complete && playback && (status == 200) && playback->haveItem;  // playing or paused: the next poll is near
  if (!soon || head_.closing || !client_ || !client_->connected()) close();
  else phase_ = IDLE;  // the connection stays for the next poll, in a few seconds
  const int after = (int) panel_->free_memory();
  ESP_LOGD(TAG, "Answer %d in %u ms; memory free %d KB before, %d KB least, %d KB after", status, (unsigned) (now - began_), before_ / 1024, least_ / 1024, after / 1024);
  if (!told_ && status > 0) { told_ = true; ESP_LOGI(TAG, "First answer from Spotify in %u ms, with %d KB of memory free before, %d KB at the least, %d KB after", (unsigned) (now - began_), before_ / 1024, least_ / 1024, after / 1024); }
  switch (job) {
    case REFRESH: {
      if (status == 200 && token && !token->access.empty() && !token->broken()) {
        access_ = token->access; accessUntil_ = now + (uint32_t) ((token->expires > 300 ? token->expires - 120 : 60) * 1000);
        if (!token->refresh.empty() && token->refresh != panel_->kept_text("spotify-token")) panel_->keep("spotify-token", token->refresh);
        if (fresh_) { fresh_ = false; said("Signed in"); panel_->notice("SPOTIFY", "OK", 2500); } else if (status_ != "Signed in") said("Signed in");
        nextTry_ = now; nextPoll_ = now; schedule_.failures = 0;
      } else if (status == 400 && token && (token->error == "invalid_grant" || token->error == "invalid_client")) {
        panel_->keep("spotify-token", std::string()); access_.clear();
        if (fresh_) { fresh_ = false; panel_->notice("SPOTIFY", "NO", 2500); said("Spotify refused the sign-in (" + token->error + (token->why.empty() ? std::string() : ": " + token->why) + "): check the client ID and sign in again", true); }
        else said("Spotify no longer accepts this panel's sign-in: sign in again", true);
      } else if (status == 400 && token && !token->error.empty()) {
        said("Spotify refused: " + token->error + (token->why.empty() ? std::string() : " (" + token->why + ")"), true); nextTry_ = now + schedule_.after(Schedule::ERROR);
      } else { said("No token from Spotify (answer " + std::to_string(status) + "): trying again later", true); nextTry_ = now + schedule_.after(Schedule::ERROR); }
      break;
    }
    case PLAYER: {
      Schedule::Outcome o;
      if (status == 200 && playback && !playback->broken()) {
        playback->into(media_, now); if (playback->volume >= 0) volume_ = playback->volume;
        o = !playback->haveItem ? Schedule::NOTHING : playback->playing ? Schedule::PLAYING : Schedule::PAUSED; if (status_.compare(0, 6, "Signed")) said("Signed in");
      } else if (status == 204) { media_.set(STATE, "idle", now); o = Schedule::NOTHING; if (status_.compare(0, 6, "Signed")) said("Signed in"); }
      else if (status == 401) { access_.clear(); nextPoll_ = now; break; }
      else if (status == 429) { o = Schedule::LIMITED; said("Spotify asks to wait " + std::to_string(head_.retryAfter) + " s", true); }
      else { o = Schedule::ERROR; said("Spotify answered " + std::to_string(status) + ": trying again later", true); }
      if (o == Schedule::NOTHING) { if (!nothingSince_) nothingSince_ = now | 1; } else nothingSince_ = 0;
      nextPoll_ = now + schedule_.after(o, playback ? playback->remainingMs() : -1, nothingSince_ ? now - nothingSince_ : 0, head_.retryAfter);
      break;
    }
    case COMMAND: {
      if (status >= 200 && status < 300) { nextPoll_ = now + 400; if (sent_ & (LOUDER | QUIETER)) { char v[8]; snprintf(v, sizeof v, "%d%%", volume_); panel_->notice("VOL", v, 1500); } }
      else if (status == 401) { access_.clear(); commands_ |= sent_; }
      else if (status == 403) { panel_->notice("NEEDS", "PREMIUM", 2500); said("Spotify does not let this account control playback: that needs Premium" + (token && !token->why.empty() ? " (" + token->why + ")" : std::string()), true); }
      else if (status == 404) { panel_->notice("NO", "DEVICE", 2500); said("No active Spotify device to control"); }
      else said("Spotify did not do it: answer " + std::to_string(status), true);
      break;
    }
    default: break;
  }
  delete playback; delete token;
}

}  // namespace artpanel
}  // namespace esphome
