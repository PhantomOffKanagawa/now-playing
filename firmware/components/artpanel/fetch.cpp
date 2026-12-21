// The steps of fetch.h on the chip, with the Arduino core's own network client: plain on the home's network, and encrypted (without
// checking certificates, which this chip cannot do) for an address that begins with https://, when there is memory for it.
#include "fetch.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/core/version.h"
#include <Arduino.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include "roots.h"

namespace esphome {
namespace artpanel {
static const char *const TAG = "panel";

/** Memory a decode asks for from the heap: JPEGDEC (about 18 KB; the shrink's 19 KB are static, decode.cpp; PNGdec about 49 KB, and a
 *  PNG that does not fit fails with a reason), and room for ESPHome around it. An encrypted connection takes about 37 KB (29 KB to
 *  Spotify's picture servers, whose records are small). Measured on the panel (the log says what every picture took). The connection and
 *  the decoder would not fit side by side with the window in the 65 KB free on a running panel, so the window is taken first, while the
 *  heap is whole, and an encrypted connection is closed before the decoder starts when the picture is all in the window (BODY below). */
static constexpr int DECODE_NEEDS = 20 * 1024, MARGIN = 8 * 1024, TLS_NEEDS = 37 * 1024;

void Fetch::start(const std::string &address, ArtPanel::Target target, uint32_t seconds) {
  if (state_ == BODY && waiting_) { nextAddress_ = address; nextTarget_ = target; nextSeconds_ = seconds; next_ = true; return; }  // never from inside a decode
  close(); address_ = address; target_ = target; seconds_ = seconds; redirects_ = 0; state_ = CONNECT;
}

void Fetch::drop() {
  if (client_) { client_->stop(); delete client_; client_ = nullptr; }
  delete roots_; roots_ = nullptr;
}

void Fetch::close() {
  drop();
  delete window_; window_ = nullptr; free(memory_); memory_ = nullptr; state_ = IDLE; waiting_ = false;
}

void Fetch::fail(const char *why) {
  Decoded d; snprintf(d.why, sizeof d.why, "%s", why);
  panel_->fetched(target_, d, address_.c_str(), bytes_, millis() - began_, before_, least_, rp2040.getFreeHeap());
  close(); if (next_) { next_ = false; start(nextAddress_, nextTarget_, nextSeconds_); }
}

void Fetch::take(const uint8_t *file, int size, ArtPanel::Target target) {
  const int before = rp2040.getFreeHeap(); const uint32_t began = millis(); Window w(file, size); least_ = before;
  const Decoded d = panel_->take_picture(w, target, "the local API"); const int after = rp2040.getFreeHeap();
  panel_->fetched(target, d, "the local API", size, millis() - began, before, d.ok ? before - (int) d.memory : after, after);
}

bool Fetch::ended() const { return left_ == 0 || (head_.chunked && dechunk_.ended()); }

int Fetch::pull(uint8_t *to, int most) {
  if (!client_ || ended()) return 0;
  for (;;) {
    const int heap = rp2040.getFreeHeap(); if (heap < least_) least_ = heap;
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
      Url url; if (!url.parse(address_.c_str())) return fail("not an address that begins with http:// or https://");
      began_ = millis(); bytes_ = 0; before_ = least_ = rp2040.getFreeHeap();
      // A plain connection is small, and the decoder runs beside it; an encrypted one is let go before the decoder starts, when it can be.
      secure_ = url.secure; const int needs = Fetch::WINDOW + MARGIN + (url.secure ? TLS_NEEDS : DECODE_NEEDS);
      if (before_ < needs) { char why[96]; snprintf(why, sizeof why, "only %d KB of memory free, and this needs %d KB", before_ / 1024, needs / 1024); return fail(why); }
      // The window first, before the connection takes the heap apart: once it had, not even 12 KB in one piece were to be had.
      memory_ = (uint8_t *) malloc(WINDOW); if (!memory_) return fail("no memory for the window");
      if (url.secure) {
        // Spotify's covers are checked against the roots in roots.h; any other address cannot be, and is fetched without a check.
        const std::string host = url.host; const auto ends = [&](const char *s) { const size_t n = strlen(s); return host.size() >= n && !host.compare(host.size() - n, n, s); };
        const bool spotify = ends(".scdn.co") || ends(".spotifycdn.com");
        // Spotify's picture servers send records of 5 KB at most (seen with openssl s_client -msg), so 8 KB take them; others may send 16 KB.
        auto *tls = new BearSSL::WiFiClientSecure; tls->setBufferSizes(spotify ? 8192 : 16384, 512); client_ = tls;
        const long now = panel_->epoch();
        if (spotify && panel_->kept("check-certificates") > 0 && now > 1767225600) { roots_ = new BearSSL::X509List(SPOTIFY_ROOTS); tls->setTrustAnchors(roots_); tls->setX509Time(now); }
        else tls->setInsecure();
      } else client_ = new WiFiClient;
      client_->setTimeout(4000);
      if (!client_->connect(url.host, url.port)) { char why[140]; snprintf(why, sizeof why, "no connection to %s:%d", url.host, url.port); return fail(why); }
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
      if (window_->ended()) drop();  // all of it is in the window: the connection's memory goes to the decoder
      if (secure_ && client_) {  // the picture did not fit: it is decoded as it arrives, beside the connection, when there is room for both
        const int heap = rp2040.getFreeHeap(); if (heap < DECODE_NEEDS + MARGIN) { char why[110]; snprintf(why, sizeof why, "only %d KB of memory free beside the encrypted connection, and decoding needs %d KB", heap / 1024, (DECODE_NEEDS + MARGIN) / 1024); return fail(why); }
      }
      waiting_ = true; const uint32_t decodeAt = millis();
      const Decoded d = panel_->take_picture(*window_, target_, address_.c_str());
      if (d.ok) ESP_LOGD(TAG, "Decoded in %u ms, of which waiting for the network: the window took %ld more bytes", (unsigned) (millis() - decodeAt), window_->waited());
      const int heap = rp2040.getFreeHeap(); if (before_ - (int) d.memory < least_) least_ = before_ - (int) d.memory;
      panel_->fetched(target_, d, address_.c_str(), bytes_, millis() - began_, before_, least_, heap);
      close(); if (next_) { next_ = false; start(nextAddress_, nextTarget_, nextSeconds_); }
      return;
    }
  }
}

}  // namespace artpanel
}  // namespace esphome
