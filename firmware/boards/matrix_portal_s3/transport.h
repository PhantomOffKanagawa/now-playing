#pragma once
#include "esp_tls.h"
#include "lwip/sockets.h"
#include "esp_heap_caps.h"
#include "esp_err.h"
#include "esp_crt_bundle.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace esphome::artpanel {
// A buffered, nonblocking stream for the shared HTTP parsers. Plain HTTP
// supports local artwork. HTTPS always verifies against the IDF CA bundle.
class Transport {
  esp_tls_t *socket_ = nullptr;
  esp_tls_cfg_t config_{};
  uint8_t buffer_[2048];
  std::string error_;
  int offset_ = 0, end_ = 0;
  // IDF's plain TCP path reports success even when connect() returned
  // EINPROGRESS. Wait for writability before sending the first HTTP request.
  bool waitForTcp(uint32_t start) {
    int fd = -1;
    if (esp_tls_get_conn_sockfd(socket_, &fd) != ESP_OK || fd < 0 || fd >= FD_SETSIZE) {
      error_ = "No TCP socket";
      return false;
    }
    while (millis() - start < uint32_t(config_.timeout_ms)) {
      App.feed_wdt();
      fd_set writable;
      FD_ZERO(&writable);
      FD_SET(fd, &writable);
      timeval delay{0, 50000};
      int ready = ::select(fd + 1, nullptr, &writable, nullptr, &delay);
      if (!ready || (ready < 0 && errno == EINTR)) continue;
      int err = 0;
      socklen_t size = sizeof err;
      if (ready > 0 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &size) == 0 && !err) return true;
      error_ = "TCP connection failed (" + std::to_string(err ? err : errno) + ")";
      return false;
    }
    error_ = "TCP connection timed out";
    return false;
  }
  static bool retry(int result) {
    return result == ESP_TLS_ERR_SSL_WANT_READ || result == ESP_TLS_ERR_SSL_WANT_WRITE ||
           (result == -1 && (errno == EAGAIN || errno == EWOULDBLOCK));
  }
 public:
  explicit Transport(bool secure) {
    config_.non_block = true;
    config_.is_plain_tcp = !secure;
    if (secure) config_.crt_bundle_attach = esp_crt_bundle_attach;
  }
  ~Transport() { stop(); }
  void setTimeout(int ms) { config_.timeout_ms = ms; }
  const std::string &error() const { return error_; }
  bool connect(const char *host, int port) {
    socket_ = esp_tls_init();
    if (!socket_) { error_ = "No memory for TLS"; return false; }
    const uint32_t start = millis();
    while (millis() - start < uint32_t(config_.timeout_ms)) {
      App.feed_wdt();
      const int status = esp_tls_conn_new_async(host, strlen(host), port, &config_, socket_);
      if (status == 1) return !config_.is_plain_tcp || waitForTcp(start);
      if (status < 0) {
        esp_tls_error_handle_t handle = nullptr;
        int code = 0, flags = 0;
        esp_err_t err = esp_tls_get_error_handle(socket_, &handle);
        if (err == ESP_OK) err = esp_tls_get_and_clear_last_error(handle, &code, &flags);
        char reason[160];
        snprintf(reason, sizeof reason, "%s (TLS %d, verify 0x%x, largest internal block %u B)",
                 esp_err_to_name(err), code, unsigned(flags),
                 unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
        error_ = reason;
        return false;
      }
      delay(1);
    }
    error_ = "Connection timed out";
    return false;
  }
  void stop() {
    if (socket_) esp_tls_conn_destroy(socket_);
    socket_ = nullptr;
  }
  bool connected() const { return socket_ != nullptr; }
  int available() {
    if (end_ > offset_) return end_ - offset_;
    if (!socket_) return 0;
    errno = 0;
    int n = esp_tls_conn_read(socket_,buffer_,sizeof buffer_);
    if (n <= 0) { if (!retry(n)) stop(); return 0; }
    offset_ = 0;
    return end_ = n;
  }
  int read(uint8_t *out,int len) {
    int count = std::min(len,available());
    memcpy(out,buffer_+offset_,count);
    offset_ += count;
    return count;
  }
  int read() { return available() ? buffer_[offset_++] : -1; }
  void write(const uint8_t *data, size_t length) {
    const uint32_t start = millis();
    while (length && socket_) {
      errno = 0;
      int n = esp_tls_conn_write(socket_,data,length);
      if (n > 0) { data += n; length -= n; }
      else if (retry(n) && millis()-start < uint32_t(config_.timeout_ms)) { App.feed_wdt(); delay(1); }
      else stop();
    }
  }
  template<class... Args> void printf(const char *format, Args... args) {
    int n = snprintf(nullptr,0,format,args...);
    if (n <= 0) return;
    std::string line(n,'\0');
    snprintf(line.data(),line.size()+1,format,args...);
    write(reinterpret_cast<const uint8_t *>(line.data()),line.size());
  }
};
}
