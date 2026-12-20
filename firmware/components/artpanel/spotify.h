// Spotify without Home Assistant: the parts that need no network and no chip, so that the tests run them on a computer (test/core.cpp):
// the sign-in with PKCE (the code verifier, its challenge, the address of Spotify's sign-in page and the `state` that brings the answer
// back to this panel), a JSON reader that takes an answer as it arrives without keeping it, what is taken from Spotify's answers, and how
// long to wait before asking again. spotify.cpp does the asking. docs/SPOTIFY.md says how it fits together.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "media.h"
#include "verify.h"

namespace esphome {
namespace artpanel {

/** What the panel asks Spotify to allow: reading what plays, and playing, pausing, skipping and the volume (these need Premium). */
inline constexpr const char *SPOTIFY_SCOPES = "user-read-playback-state user-read-currently-playing user-modify-playback-state";
/** The redirect address for signing in through a computer's loopback, when no page of the site is used: Spotify allows HTTP only there. */
inline constexpr const char *SPOTIFY_LOOPBACK = "http://127.0.0.1:43117/callback";

/** Bytes as base64url without padding (RFC 4648, section 5), as PKCE wants it. */
inline std::string base64url(const uint8_t *data, size_t n) {
  static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  std::string out; out.reserve((n * 4 + 2) / 3);
  for (size_t i = 0; i < n; i += 3) {
    const uint32_t v = (uint32_t) data[i] << 16 | (i + 1 < n ? (uint32_t) data[i + 1] << 8 : 0) | (i + 2 < n ? data[i + 2] : 0);
    out += A[v >> 18 & 63]; out += A[v >> 12 & 63]; if (i + 1 < n) out += A[v >> 6 & 63]; if (i + 2 < n) out += A[v & 63];
  }
  return out;
}
/** The code verifier: 48 random bytes as 64 letters of base64url (RFC 7636 wants 43 to 128 of them). */
inline std::string pkceVerifier(const uint8_t random[48]) { return base64url(random, 48); }
/** The code challenge: base64url of the SHA-256 of the verifier (method S256). */
inline std::string pkceChallenge(const std::string &verifier) { Sha256 s; s.add(verifier.data(), verifier.size()); uint8_t h[32]; s.end(h); return base64url(h, 32); }

/** A text for an address or a form: letters, digits and -._~ stay, everything else is %XX. */
inline std::string urlEncode(const std::string &s) {
  std::string out; char hex[4];
  for (unsigned char c : s) { if (isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') out += (char) c; else { snprintf(hex, sizeof hex, "%%%02X", c); out += hex; } }
  return out;
}
inline std::string urlDecode(const std::string &s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '+') out += ' ';
    else if (s[i] == '%' && i + 2 < s.size() && isxdigit((unsigned char) s[i + 1]) && isxdigit((unsigned char) s[i + 2])) { out += (char) strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
    else out += s[i];
  }
  return out;
}
/** One parameter of a query (the part after ?, or a whole address with one), decoded; empty when it is not there. */
inline std::string queryValue(const std::string &query, const char *name) {
  size_t at = query.find('?'); at = at == std::string::npos ? 0 : at + 1; const size_t hash = query.find('#'); const std::string key = std::string(name) + "=";
  const size_t end = hash == std::string::npos ? query.size() : hash;
  while (at < end) {
    const size_t amp = query.find('&', at), stop = amp == std::string::npos || amp > end ? end : amp;
    if (!query.compare(at, key.size(), key)) return urlDecode(query.substr(at + key.size(), stop - at - key.size()));
    at = stop + 1;
  }
  return std::string();
}

/** The `state` of a sign-in: "np1_" and 32 hex digits that only this panel knows, "_" and how the browser reached the panel (an address in the
 *  home's network, with a port when it has one). The page that Spotify sends the browser back to (site/src/callback) reads the address from
 *  it and sends the browser on to the panel; the panel takes the answer only with its own hex digits. */
inline std::string spotifyState(const std::string &nonceHex, const std::string &host) { return "np1_" + nonceHex + "_" + host; }
inline bool spotifyStateNonce(const std::string &state, std::string &nonce) {
  if (state.compare(0, 4, "np1_") || state.size() < 4 + 32 + 2 || state[36] != '_') return false;
  for (int i = 4; i < 36; i++) if (!isxdigit((unsigned char) state[i])) return false;
  nonce = state.substr(4, 32); return true;
}

/** The address of Spotify's sign-in page for this panel. */
inline std::string spotifyAuthorize(const std::string &client, const std::string &redirect, const std::string &challenge, const std::string &state) {
  return "https://accounts.spotify.com/authorize?response_type=code&client_id=" + urlEncode(client) + "&scope=" + urlEncode(SPOTIFY_SCOPES) +
         "&redirect_uri=" + urlEncode(redirect) + "&code_challenge_method=S256&code_challenge=" + challenge + "&state=" + urlEncode(state);
}
/** The bodies of the two requests for a token (application/x-www-form-urlencoded). No client secret: PKCE needs none. */
inline std::string spotifyCodeBody(const std::string &client, const std::string &code, const std::string &redirect, const std::string &verifier) {
  return "grant_type=authorization_code&code=" + urlEncode(code) + "&redirect_uri=" + urlEncode(redirect) + "&client_id=" + urlEncode(client) + "&code_verifier=" + urlEncode(verifier);
}
inline std::string spotifyRefreshBody(const std::string &client, const std::string &refresh) { return "grant_type=refresh_token&refresh_token=" + urlEncode(refresh) + "&client_id=" + urlEncode(client); }
/** A client ID as Spotify's dashboard shows it: 32 hex digits. */
inline bool spotifyClientLooksRight(const std::string &id) { if (id.size() != 32) return false; for (char c : id) if (!isxdigit((unsigned char) c)) return false; return true; }

/** Reads JSON a byte at a time and says, for every value that is not an object or an array, where it is ("item.album.images[].url") and
 *  what it is, and when an object closes. Nothing of the answer is kept beyond the value that is being read (at most MOST letters of it), so
 *  an answer of any length takes the same few hundred bytes. */
class JsonScan {
 public:
  static constexpr size_t MOST = 600, DEEPEST = 24;
  virtual ~JsonScan() = default;
  /** A value: a string (decoded), or a number, true, false or null as written. */
  virtual void value(const std::string &path, const std::string &text, bool string) = 0;
  /** An object at `path` closed. */
  virtual void closed(const std::string &path) { (void) path; }
  bool broken() const { return broken_; }
  bool done() const { return started_ && depth_ == 0 && !broken_ && mode_ == AFTER; }
  void take(const uint8_t *data, size_t n) { for (size_t i = 0; i < n && !broken_; i++) byte((char) data[i]); }
  void take(const std::string &s) { take((const uint8_t *) s.data(), s.size()); }

 private:
  enum Mode : uint8_t { VALUE, STRING, ESCAPE, UNICODE, BARE, AFTER, KEY_OR_END, COLON };
  struct Frame { bool object; uint16_t at; };
  void fail() { broken_ = true; }
  void push(bool object) { if (depth_ >= DEEPEST) return fail(); stack_[depth_++] = {object, (uint16_t) path_.size()}; started_ = true; if (!object) path_ += "[]"; mode_ = object ? KEY_OR_END : VALUE; }
  void pop(bool object) {
    if (!depth_ || stack_[depth_ - 1].object != object) return fail();
    path_.resize(stack_[--depth_].at); if (object) closed(path_);
    mode_ = AFTER;
  }
  void ended(bool string) {  // a whole value or key was read
    if (key_) { key_ = false; const Frame &f = stack_[depth_ - 1]; path_.resize(f.at); if (!path_.empty()) path_ += '.'; path_ += text_; mode_ = COLON; }
    else { value(path_, text_, string); mode_ = AFTER; }
    text_.clear();
  }
  void add(char c) { if (text_.size() < MOST) text_ += c; }
  void addCode(uint32_t u) {
    if (u < 0x80) add((char) u);
    else if (u < 0x800) { add((char) (0xC0 | u >> 6)); add((char) (0x80 | (u & 63))); }
    else if (u < 0x10000) { add((char) (0xE0 | u >> 12)); add((char) (0x80 | (u >> 6 & 63))); add((char) (0x80 | (u & 63))); }
    else { add((char) (0xF0 | u >> 18)); add((char) (0x80 | (u >> 12 & 63))); add((char) (0x80 | (u >> 6 & 63))); add((char) (0x80 | (u & 63))); }
  }
  void byte(char c) {
    switch (mode_) {
      case STRING:
        if (c == '"') ended(true); else if (c == '\\') mode_ = ESCAPE; else add(c);
        return;
      case ESCAPE:
        mode_ = STRING;
        switch (c) { case 'n': add('\n'); break; case 't': add('\t'); break; case 'r': add('\r'); break; case 'b': add('\b'); break; case 'f': add('\f'); break;
          case 'u': mode_ = UNICODE; hex_ = 0; hexes_ = 0; break; default: add(c); }
        return;
      case UNICODE: {
        if (!isxdigit((unsigned char) c)) return fail();
        hex_ = hex_ * 16 + (uint32_t) (c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
        if (++hexes_ < 4) return;
        mode_ = STRING;
        if (hex_ >= 0xD800 && hex_ < 0xDC00) { high_ = hex_; return; }  // the first half of a pair: the second follows as \uXXXX
        if (hex_ >= 0xDC00 && hex_ < 0xE000 && high_) { addCode(0x10000 + ((high_ - 0xD800) << 10) + (hex_ - 0xDC00)); high_ = 0; return; }
        high_ = 0; addCode(hex_); return;
      }
      case BARE:
        if (isalnum((unsigned char) c) || c == '.' || c == '-' || c == '+') { add(c); return; }
        ended(false); break;  // and the letter that ended it is read below
      default: break;
    }
    if (c == ' ' || c == '\n' || c == '\r' || c == '\t') return;
    switch (mode_) {
      case KEY_OR_END:
        if (c == '}') return pop(true);
        if (c != '"') return fail();
        key_ = true; mode_ = STRING; return;
      case COLON: if (c != ':') return fail(); mode_ = VALUE; return;
      case VALUE:
        if (c == '{') return push(true);
        if (c == '[') return push(false);
        if (c == ']') return pop(false);  // an empty array
        if (c == '"') { mode_ = STRING; started_ = true; return; }
        if (isalnum((unsigned char) c) || c == '-') { mode_ = BARE; started_ = true; add(c); return; }
        return fail();
      case AFTER:
        if (!depth_) return fail();  // something after the end
        if (c == ',') { mode_ = stack_[depth_ - 1].object ? KEY_OR_END : VALUE; return; }
        if (c == '}') return pop(true);
        if (c == ']') return pop(false);
        return fail();
      default: return fail();
    }
  }
  std::string path_, text_; Frame stack_[DEEPEST]; size_t depth_ = 0; Mode mode_ = VALUE; bool key_ = false, broken_ = false, started_ = false; uint32_t hex_ = 0, high_ = 0; int hexes_ = 0;
};

/** What Spotify's GET /v1/me/player says (and GET /v1/me/player/currently-playing, which has the same fields but the device). */
struct Playback : JsonScan {
  bool playing = false, haveItem = false; long progressMs = -1, durationMs = -1; int volume = -1; std::string kind, title, artist, album, device, image;
  int imageWidth = 0;
  void value(const std::string &p, const std::string &v, bool string) override {
    if (p == "is_playing") playing = v == "true";
    else if (p == "progress_ms") progressMs = string ? -1 : atol(v.c_str());
    else if (p == "currently_playing_type") kind = v;
    else if (p == "device.volume_percent") volume = string || v == "null" ? -1 : atoi(v.c_str());
    else if (p == "device.name") device = v;
    else if (p == "item.name") { title = v; haveItem = true; }
    else if (p == "item.duration_ms") durationMs = atol(v.c_str());
    else if (p == "item.artists[].name") { if (artists_ < 2) { if (!artist.empty()) artist += ", "; artist += v; } artists_++; }
    else if (p == "item.album.name") album = v;
    else if (p == "item.show.name") { if (artist.empty()) artist = v; album = v; }
    else if (p == "item.album.images[].url" || p == "item.images[].url" || p == "item.show.images[].url") url_ = v;
    else if (p == "item.album.images[].width" || p == "item.images[].width" || p == "item.show.images[].width") width_ = v == "null" ? 0 : atoi(v.c_str());
  }
  /** Of the sizes of the cover, the smallest that is at least as wide as the LEDs twice (64 of 640, 300 and 64); one without a width only when there is no other. */
  void closed(const std::string &p) override {
    if (p != "item.album.images[]" && p != "item.images[]" && p != "item.show.images[]") return;
    if (p == "item.show.images[]" && !image.empty()) { url_.clear(); width_ = 0; return; }  // an episode's own picture comes first
    if (!url_.empty()) {
      const bool better = image.empty() || (width_ >= 64 && (imageWidth < 64 || width_ < imageWidth)) || (imageWidth < 64 && width_ > imageWidth);
      if (better) { image = url_; imageWidth = width_; }
    }
    url_.clear(); width_ = 0;
  }
  /** Into the panel's player state, as if Home Assistant had sent it. */
  void into(Media &m, uint32_t now) const {
    m.set(STATE, !haveItem ? "idle" : playing ? "playing" : "paused", now);
    m.set(TITLE, title.c_str(), now); m.set(ARTIST, artist.c_str(), now); m.set(ALBUM, album.c_str(), now); m.set(PICTURE, image.c_str(), now); m.set(APP, "Spotify", now);
    char n[24];
    if (durationMs > 0) { snprintf(n, sizeof n, "%.3f", durationMs / 1000.0); m.set(DURATION, n, now); } else m.set(DURATION, "None", now);
    if (progressMs >= 0) { snprintf(n, sizeof n, "%.3f", progressMs / 1000.0); m.set(POSITION, n, now); m.set(POSITION_AT, "None", now); } else m.set(POSITION, "None", now);
    if (volume >= 0) { snprintf(n, sizeof n, "%.2f", volume / 100.0); m.set(VOLUME, n, now); }
  }
  long remainingMs() const { return durationMs > 0 && progressMs >= 0 ? durationMs - progressMs : -1; }

 private:
  std::string url_; int width_ = 0, artists_ = 0;
};

/** What Spotify's token endpoint says. */
struct TokenAnswer : JsonScan {
  std::string access, refresh, error, why; long expires = 0;
  void value(const std::string &p, const std::string &v, bool) override {
    if (p == "access_token") access = v; else if (p == "refresh_token") refresh = v; else if (p == "expires_in") expires = atol(v.c_str());
    else if (p == "error") error = v; else if (p == "error_description") why = v; else if (p == "error.message") why = v;
  }
};

/** When to ask Spotify next, in milliseconds from now. Often while a track plays, right after it ends, rarely when nothing plays, and
 *  ever more rarely after errors (5 s doubling up to 5 minutes); a 429 waits as long as Spotify says. */
struct Schedule {
  enum Outcome { PLAYING, PAUSED, NOTHING, ERROR, LIMITED };
  int failures = 0;
  uint32_t after(Outcome o, long remainingMs = -1, uint32_t nothingForMs = 0, long retryAfterS = 0) {
    if (o == ERROR) { failures++; const int shift = failures - 1 > 6 ? 6 : failures - 1; const uint32_t d = 5000u << shift; return d > 300000 ? 300000 : d; }
    if (o == LIMITED) { failures++; const long s = retryAfterS > 0 ? retryAfterS : 30; return (uint32_t) (s > 3600 ? 3600 : s) * 1000 + 500; }
    failures = 0;
    if (o == PLAYING) { uint32_t d = 3000; if (remainingMs >= 0 && remainingMs + 700 < (long) d) d = (uint32_t) (remainingMs + 700 < 1000 ? 1000 : remainingMs + 700); return d; }
    if (o == PAUSED) return 8000;
    return nothingForMs < 10 * 60000 ? 15000 : 60000;
  }
};

}  // namespace artpanel
}  // namespace esphome
