// SpotifyLink on the chip (spotify_link.h): the Arduino core's BearSSL client, checked against the roots in roots.h when "Check certificates"
// is on and the clock is known. Connecting and the handshake take the first core for a moment (the LEDs go on, they are the second core's);
// the answer is read in steps, as it arrives, into the JSON readers of spotify.h. No token, code or verifier is ever written to the log.
#include "spotify_link.h"
#include "artpanel.h"
#include "board.h"
#include "roots.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/core/version.h"
#include "esphome/components/network/util.h"
#include <Arduino.h>
#include <WiFiClientSecure.h>

namespace esphome {
namespace artpanel {
static const char *const TAG = "spotify";
/** Memory a connection takes (measured in the sister project Tidepool: 27.5 KB), and what has to stay free beside it. */
static constexpr int TLS_NEEDS = 30 * 1024, MARGIN = 12 * 1024;

bool SpotifyLink::signed_in() const { return !panel_->kept_text("spotify-token").empty() && !panel_->kept_text("spotify-client").empty(); }
std::string SpotifyLink::redirect() const { const std::string r = panel_->kept_text("spotify-redirect"); return r.empty() ? std::string(SPOTIFY_LOOPBACK) : r; }
std::string SpotifyLink::fresh_sign_in() const { return signInAt_ && millis() - signInAt_ < 120000 ? signInUrl_ : std::string(); }
void SpotifyLink::said(const std::string &text, bool warn) { status_ = text; if (warn) ESP_LOGW(TAG, "%s", text.c_str()); else ESP_LOGI(TAG, "%s", text.c_str()); }

std::string SpotifyLink::sign_in(const std::string &host) {
  const std::string client = panel_->kept_text("spotify-client");
  if (!spotifyClientLooksRight(client)) { said("Enter the client ID of your Spotify app first: 32 letters and digits from Spotify's developer dashboard", true); return std::string(); }
  uint8_t random[48 + 16];
  for (size_t i = 0; i < sizeof random; i += 4) { const uint32_t r = board::random(); memcpy(random + i, &r, 4); }
  verifier_ = pkceVerifier(random); char hex[33]; for (int i = 0; i < 16; i++) snprintf(hex + i * 2, 3, "%02x", random[48 + i]); nonce_ = hex;
  usedRedirect_ = redirect(); code_.clear();
  signInUrl_ = spotifyAuthorize(client, usedRedirect_, pkceChallenge(verifier_), spotifyState(nonce_, host)); signInAt_ = millis() | 1;
  said("Waiting for Spotify's answer to the sign-in");
  return signInUrl_;
}

void SpotifyLink::answer(const std::string &query) {
  const std::string error = queryValue(query, "error"), code = queryValue(query, "code"), state = queryValue(query, "state"); std::string nonce;
  if (!error.empty()) { said("Spotify did not sign in: " + error, true); return; }
  if (verifier_.empty() || !signInAt_ || millis() - signInAt_ > 15 * 60000) { said("This answer belongs to no sign-in of this panel, or one that is too old: start again", true); return; }
  if (!spotifyStateNonce(state, nonce) || nonce.size() != nonce_.size()) { said("The answer is not for this panel's sign-in: start again", true); return; }
  uint8_t diff = 0; for (size_t i = 0; i < nonce.size(); i++) diff |= (uint8_t) (tolower(nonce[i]) ^ nonce_[i]);
  if (diff || code.empty()) { said("The answer is not for this panel's sign-in: start again", true); return; }
  code_ = code; signInAt_ = 0; signInUrl_.clear(); said("Signing in");
}

void SpotifyLink::forget() {
  close(); panel_->keep("spotify-token", std::string()); access_.clear(); code_.clear(); verifier_.clear(); commands_ = 0; media_.clear();
  said("not signed in"); ESP_LOGI(TAG, "The sign-in to Spotify was forgotten");
}

void SpotifyLink::close() {
  if (client_) { client_->stop(); delete client_; client_ = nullptr; }
  delete roots_; roots_ = nullptr; delete playback_; playback_ = nullptr; delete token_; token_ = nullptr; phase_ = IDLE;
}

bool SpotifyLink::start(Job job) {
  const bool account = job == CODE || job == REFRESH; const char *host = account ? "accounts.spotify.com" : "api.spotify.com";
  before_ = least_ = (int) rp2040.getFreeHeap();
  if (before_ < TLS_NEEDS + MARGIN) { char why[96]; snprintf(why, sizeof why, "Waiting for memory: %d KB free, a connection needs %d KB", before_ / 1024, (TLS_NEEDS + MARGIN) / 1024); said(why); nextTry_ = millis() + 10000; return false; }
  const bool check = panel_->kept("check-certificates") > 0; const time_t now = (time_t) panel_->epoch();
  if (check && now < 1767225600) { said("Waiting for the clock, to check Spotify's certificates"); nextTry_ = millis() + 5000; return false; }
  client_ = new BearSSL::WiFiClientSecure; client_->setBufferSizes(16384, 1024);  // Spotify's servers do not shorten their records
  if (check) { roots_ = new BearSSL::X509List(SPOTIFY_ROOTS); client_->setTrustAnchors(roots_); client_->setX509Time(now); } else client_->setInsecure();
  client_->setTimeout(8000); App.feed_wdt();
  began_ = millis();
  if (!client_->connect(host, 443)) {
    char err[80] = ""; client_->getLastSSLError(err, sizeof err); close();
    said(std::string("No connection to ") + host + (err[0] ? std::string(": ") + err : std::string()) + (check ? " (if this says certificate, Spotify may have moved to another root: see docs/SPOTIFY.md)" : ""), true);
    nextTry_ = nextPoll_ = millis() + schedule_.after(Schedule::ERROR); return false;
  }
  const int heap = (int) rp2040.getFreeHeap(); if (heap < least_) least_ = heap;
  ESP_LOGD(TAG, "Connected to %s in %u ms; memory free %d KB before, %d KB now", host, (unsigned) (millis() - began_), before_ / 1024, heap / 1024);
  const std::string client = panel_->kept_text("spotify-client");
  std::string request;
  if (account) {
    const std::string form = job == CODE ? spotifyCodeBody(client, code_, usedRedirect_, verifier_) : spotifyRefreshBody(client, panel_->kept_text("spotify-token"));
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
    request += "Connection: close\r\n\r\n";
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
  if ((int32_t) (now - nextTry_) < 0) return;  // after no connection, too little memory or no clock: nothing at all until then
  if (!code_.empty()) { start(CODE); return; }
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
  if (left_ == 0 || head_.status == 204) finish(true);
}

void SpotifyLink::body() {
  uint8_t buf[512];
  for (int round = 0; round < 8; round++) {
    const int heap = (int) rp2040.getFreeHeap(); if (heap < least_) least_ = heap;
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
  close();
  const int after = (int) rp2040.getFreeHeap();
  ESP_LOGD(TAG, "Answer %d in %u ms; memory free %d KB before, %d KB least, %d KB after", status, (unsigned) (now - began_), before_ / 1024, least_ / 1024, after / 1024);
  if (!told_ && status > 0) { told_ = true; ESP_LOGI(TAG, "First answer from Spotify in %u ms, with %d KB of memory free before, %d KB at the least, %d KB after", (unsigned) (now - began_), before_ / 1024, least_ / 1024, after / 1024); }
  switch (job) {
    case CODE: case REFRESH: {
      if (status == 200 && token && !token->access.empty() && !token->broken()) {
        access_ = token->access; accessUntil_ = now + (uint32_t) ((token->expires > 300 ? token->expires - 120 : 60) * 1000);
        if (!token->refresh.empty() && token->refresh != panel_->kept_text("spotify-token")) panel_->keep("spotify-token", token->refresh);
        if (job == CODE) { code_.clear(); verifier_.clear(); said("Signed in"); panel_->notice("SPOTIFY", "OK", 2500); } else if (status_ != "Signed in") said("Signed in");
        nextTry_ = now; nextPoll_ = now; schedule_.failures = 0;
      } else if (status == 400 && token && token->error == "invalid_grant") {
        if (job == CODE) { code_.clear(); said("Spotify refused the sign-in (" + token->why + "): start again", true); }
        else { panel_->keep("spotify-token", std::string()); access_.clear(); said("Spotify no longer accepts this panel's sign-in: sign in again", true); }
      } else if (status == 400 && token && !token->error.empty()) {
        code_.clear(); said("Spotify refused: " + token->error + (token->why.empty() ? std::string() : " (" + token->why + ")") + ". Check the client ID and that the redirect address is registered exactly so in the app", true);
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
