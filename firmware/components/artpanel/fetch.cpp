// The steps of fetch.h on the chip, with the Arduino core's own network client: plain on the home's network, and encrypted (without
// checking certificates, which this chip cannot do) for an address that begins with https://, when there is memory for it.
#ifdef USE_ESP32
#include "transport.h"
#else
#include <StackThunk.h>
#include "tls_stack.h"
#endif
#include "fetch.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/core/version.h"
#ifndef USE_ESP32
#include <Arduino.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#endif
#include "roots.h"

namespace esphome {
namespace artpanel {
static const char *const TAG = "panel";

/** Memory a decode asks for from the heap: the shrink's 19 KB in blocks of 12 KB and less (JPEGDEC is static, decode.cpp; PNGdec takes
 *  about 50 KB more, and a PNG that does not fit fails with a reason), and room for ESPHome around it. An encrypted connection takes about 25 KB (15 KB to
 *  Spotify's picture servers, whose records are small); BearSSL's stack is static (stack_thunk.cpp). Measured on the panel (the log says what every picture took). The connection and
 *  the decoder would not fit side by side with the window in the 65 KB free on a running panel, so the window is taken first, while the
 *  heap is whole, and an encrypted connection is closed before the decoder starts when the picture is all in the window (BODY below). The window is 8 KB: Spotify's covers are 2 to 6 KB, and a larger
 *  picture is decoded as it arrives. */
static constexpr int DECODE_NEEDS = 20 * 1024, MARGIN = 8 * 1024, TLS_NEEDS = 25 * 1024, SPOTIFY_TLS_NEEDS = 15 * 1024;

void Fetch::start(const std::string &address, ArtPanel::Target target, uint32_t seconds) {
  if (state_ == BODY && waiting_) { nextAddress_ = address; nextTarget_ = target; nextSeconds_ = seconds; next_ = true; return; }  // never from inside a decode
  close(); address_ = address; target_ = target; seconds_ = seconds; redirects_ = 0; state_ = CONNECT;
}

void Fetch::drop() {
  if (client_) { client_->stop(); delete client_; client_ = nullptr; }
#ifndef USE_ESP32
  delete roots_; roots_ = nullptr;
#endif

}

void Fetch::close() {
  drop();
  delete window_; window_ = nullptr; free(memory_); memory_ = nullptr; state_ = IDLE; waiting_ = false;
}

void Fetch::fail(const char *why) {
  Decoded d; snprintf(d.why, sizeof d.why, "%s", why);
  panel_->fetched(target_, d, address_.c_str(), bytes_, millis() - began_, before_, least_, panel_->free_memory());
  close(); if (next_) { next_ = false; start(nextAddress_, nextTarget_, nextSeconds_); }
}

void Fetch::take(const uint8_t *file, int size, ArtPanel::Target target) {
  const int before = panel_->free_memory(); const uint32_t began = millis(); Window w(file, size); least_ = before;
  const Decoded d = panel_->take_picture(w, target, "the local API"); const int after = panel_->free_memory();
  panel_->fetched(target, d, "the local API", size, millis() - began, before, d.ok ? before - (int) d.memory : after, after);
}

bool Fetch::ended() const { return left_ == 0 || (head_.chunked && dechunk_.ended()); }

int Fetch::pull(uint8_t *to, int most) {
  if (!client_ || ended()) return 0;
  for (;;) {
    const int heap = panel_->free_memory(); if (heap < least_) least_ = heap;
    const int avail = client_->available();
    if (avail > 0) {
      int want = most < avail ? most : avail; if (!head_.chunked && left_ > 0 && want > left_) want = (int) left_;
      const int n = client_->read(to, want); if (n <= 0) continue;
      bytes_ += n;
      if (head_.chunked) { const int m = dechunk_.take(to, n); if (dechunk_.broken()) return -1; if (!m) { if (dechunk_.ended()) return 0; continue; } return m; }
      if (left_ > 0) left_ -= n;
      return n;
    }
    if (!client_->connected()) return left_ > 0 || (head_.chunked && !dechunk_.ended()) ? -1 : 0;  // closed: the end, unless the head said there was more
    if (!waiting_) return LATER;
    if (millis() - began_ > 20000) return -1;
    delay(1); App.feed_wdt();
  }
}

void Fetch::step() {
  switch (state_) {
    case IDLE: return;
    case CONNECT: {
      if (panel_->spotify_busy()) return;  // one encrypted connection at a time: the cover waits for Spotify's answer
      panel_->spotify_release();  // and the connection Spotify keeps open between polls goes, for its memory
      Url url; if (!url.parse(address_.c_str())) return fail("not an address that begins with http:// or https://");
      began_ = millis(); bytes_ = 0; before_ = least_ = panel_->free_memory();
      const std::string hostName = url.host; const auto ends = [&](const char *s) { const size_t n = strlen(s); return hostName.size() >= n && !hostName.compare(hostName.size() - n, n, s); };
      const bool spotify = ends(".scdn.co") || ends(".spotifycdn.com");
      secure_ = url.secure; const int needs = Fetch::WINDOW + MARGIN + DECODE_NEEDS + (!url.secure ? 0 : spotify ? SPOTIFY_TLS_NEEDS : TLS_NEEDS);
      if (before_ < needs) { char why[96]; snprintf(why, sizeof why, "only %d KB of memory free, and this needs %d KB", before_ / 1024, needs / 1024); return fail(why); }
      // The window first, before the connection takes the heap apart.
      memory_ = (uint8_t *) esphome::artpanel::pixelMemory(WINDOW); if (!memory_) return fail("no memory for the window");
#ifdef USE_ESP32
      client_ = new Transport(url.secure);
#else
      if (url.secure) {
        // Spotify's covers are checked against the roots in roots.h; any other address cannot be, and is fetched without a check.
        // Spotify's picture servers send records of 5 KB at most (seen with openssl s_client -msg), so 6 KB take them; others may send 16 KB.
        auto *tls = new BearSSL::WiFiClientSecure; tls->setBufferSizes(spotify ? 6144 : 16384, 512); client_ = tls;
        // The handshake with Spotify's picture servers takes some 3 s on this chip, most of it checking their RSA certificates; a session
        // kept from the last cover is taken up again without that, in well under a second.
        if (spotify) { if (!session_) session_ = new BearSSL::Session; tls->setSession(session_); }
        const long now = panel_->epoch();
        if (spotify && panel_->kept("check-certificates") > 0 && now > 1767225600) { roots_ = new BearSSL::X509List(SPOTIFY_ROOTS); tls->setTrustAnchors(roots_); tls->setX509Time(now); }
        else tls->setInsecure();
      } else client_ = new WiFiClient;
#endif
      client_->setTimeout(4000);
      if (!client_->connect(url.host, url.port)) {
        char why[180];
#ifdef USE_ESP32
        snprintf(why, sizeof why, "%s:%d: %s", url.host, url.port, client_->error().c_str());
#else
        snprintf(why, sizeof why, "no connection to %s:%d", url.host, url.port);
#endif
        return fail(why);
      }
      char host[110]; if ((url.secure && url.port == 443) || (!url.secure && url.port == 80)) snprintf(host, sizeof host, "%s", url.host); else snprintf(host, sizeof host, "%s:%d", url.host, url.port);
      client_->printf("GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: now-playing/" ESPHOME_PROJECT_VERSION "\r\nAccept: image/jpeg,image/png,image/gif;q=0.9,*/*;q=0.5\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n", url.path.c_str(), host);
      head_ = Head(); dechunk_ = Dechunk(); line_.clear(); left_ = -1; state_ = HEAD;
      return;
    }
    case HEAD: {
      // The head arrives a line at a time, without waiting for it.
      while (client_->available() > 0 && !head_.done) {
        const int c = client_->read(); if (c < 0) break; if (c == '\r') continue;
        if (c != '\n') { if (line_.size() < 600) line_ += (char) c; continue; }
        head_.line(line_.c_str()); line_.clear();
      }
      if (!head_.done) { if (millis() - began_ > 10000 || (!client_->connected() && client_->available() <= 0)) return fail("no answer"); return; }
      if (head_.status >= 300 && head_.status < 400 && !head_.location.empty() && redirects_ < 4) {
        std::string next = head_.location;
        if (next[0] == '/') { Url url; url.parse(address_.c_str()); next = std::string(url.secure ? "https://" : "http://") + url.host + ((url.secure ? url.port != 443 : url.port != 80) ? ":" + std::to_string(url.port) : "") + next; }
        const int r = redirects_ + 1; close(); address_ = next; redirects_ = r; state_ = CONNECT; return;
      }
      if (head_.status != 200) { char why[60]; snprintf(why, sizeof why, "the server answered %d", head_.status); return fail(why); }
      left_ = head_.chunked ? -1 : head_.length;
      window_ = new Window(memory_, WINDOW, this, head_.chunked ? -1 : head_.length); waiting_ = false; state_ = BODY;
      return;
    }
    case BODY: {
      // Whatever has arrived goes into the window, up to 8 KB a step; once the picture is all there or the window is full, it is decoded.
      for (int n = 0, got; n < 8192 && (got = window_->prefill(2048)) > 0;) n += got;
      if (!window_->ended() && !window_->full() && !ended() && client_->connected()) { if (millis() - began_ > 20000) return fail("the picture did not arrive in time"); return; }
#ifndef USE_ESP32
      if (secure_ && client_) ESP_LOGD(TAG, "TLS stack used %u of %d bytes", (unsigned) stack_thunk_get_max_usage(), ARTPANEL_TLS_STACK);
#endif
      if (window_->ended()) drop();  // all of it is in the window: the connection's memory goes to the decoder
      waiting_ = true; const uint32_t decodeAt = millis();
      const Decoded d = panel_->take_picture(*window_, target_, address_.c_str());
      if (d.ok) ESP_LOGD(TAG, "Decoded in %u ms, of which waiting for the network: the window took %ld more bytes", (unsigned) (millis() - decodeAt), window_->waited());
      const int heap = panel_->free_memory(); if (before_ - (int) d.memory < least_) least_ = before_ - (int) d.memory;
      panel_->fetched(target_, d, address_.c_str(), bytes_, millis() - began_, before_, least_, heap);
      close(); if (next_) { next_ = false; start(nextAddress_, nextTarget_, nextSeconds_); }
      return;
    }
  }
}

}  // namespace artpanel
}  // namespace esphome
