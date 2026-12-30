// What is playing, as Home Assistant tells it, and the address of its cover. Home Assistant sends every attribute of the chosen
// media player as text, one at a time and only when it changes (homeassistant/components/esphome/manager.py): numbers as Python
// writes them, a time as "2026-12-20 10:00:00.123456+00:00", and "None" for an attribute that went away. Nothing of Arduino or
// ESPHome is included here, so that a computer compiles and tests it (test/core.cpp).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace esphome {
namespace artpanel {

/** The attributes of a media player that the panel follows, in the order they are subscribed (sources.cpp). */
enum Attribute : uint8_t { STATE, TITLE, ARTIST, ALBUM, PICTURE, POSITION, POSITION_AT, DURATION, VOLUME, APP, ATTRIBUTES };
inline const char *attributeName(int a) {
  static const char *const NAMES[ATTRIBUTES] = {nullptr, "media_title", "media_artist", "media_album_name", "entity_picture", "media_position", "media_position_updated_at", "media_duration", "volume_level", "app_name"};
  return a > 0 && a < ATTRIBUTES ? NAMES[a] : nullptr;
}

/** Seconds since 1970 of a time as Home Assistant writes it (ISO 8601 with a space or a T, fractions and a zone); NAN when it is none. */
inline double isoSeconds(const char *t) {
  int y, mo, d, h, mi; double s = 0; int n = 0;
  if (sscanf(t, "%4d-%2d-%2d%*1[ T]%2d:%2d:%lf%n", &y, &mo, &d, &h, &mi, &s, &n) < 6 || n <= 0) return NAN;
  const char *z = t + n; int sign = 0, zh = 0, zm = 0;
  if (*z == 'Z') sign = 0; else if (*z == '+' || *z == '-') { sign = *z == '-' ? -1 : 1; if (sscanf(z + 1, "%2d:%2d", &zh, &zm) < 1) return NAN; }
  // Days since 1970 by the proleptic Gregorian calendar (Howard Hinnant's days_from_civil).
  const int yy = y - (mo <= 2), era = (yy >= 0 ? yy : yy - 399) / 400, yoe = yy - era * 400, doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long days = (long) era * 146097 + doe - 719468;
  return days * 86400.0 + h * 3600 + mi * 60 + s - sign * (zh * 3600 + zm * 60);
}

/** What a media player is doing, from the attributes as they arrive. */
struct Media {
  std::string value[ATTRIBUTES];
  /** When POSITION last arrived, in the panel's milliseconds: for a player that sends no time with it. */
  uint32_t positionAt = 0;
  /** One attribute arrived. "None" means it went away. True when something the LEDs show changed. */
  bool set(int which, const char *text, uint32_t now) {
    if (which < 0 || which >= ATTRIBUTES) return false;
    const std::string v = !strcmp(text, "None") ? std::string() : std::string(text).substr(0, which == PICTURE ? 600 : 200);
    if (which == POSITION) positionAt = now;
    if (v == value[which]) return false;
    value[which] = v; return which != VOLUME && which != APP;
  }
  void clear() { for (auto &v : value) v.clear(); positionAt = 0; }
  bool playing() const { return value[STATE] == "playing" || value[STATE] == "buffering"; }
  bool paused() const { return value[STATE] == "paused"; }
  /** Playing or paused: there is something to show. Idle, standby, off, unavailable and unknown are not. */
  bool active() const { return playing() || paused(); }
  /** How far into the track, 0..1, or negative when it is not known. `epoch`: the panel's clock in seconds since 1970, 0 when it has none. */
  float progress(double epoch, uint32_t now) const {
    const float length = strtof(value[DURATION].c_str(), nullptr), at = strtof(value[POSITION].c_str(), nullptr);
    if (value[DURATION].empty() || value[POSITION].empty() || !(length > 0)) return -1;
    double t = at;
    if (playing()) {
      const double when = isoSeconds(value[POSITION_AT].c_str());
      if (epoch > 0 && !std::isnan(when) && epoch >= when) t += epoch - when; else if (positionAt) t += (now - positionAt) / 1000.0;
    }
    const float p = (float) (t / length); return p < 0 ? 0 : p > 1 ? 1 : p;
  }
};

/** The parts of an address: http or https, the computer, its port and the rest. False when it is not such an address. */
struct Url {
  bool secure = false; char host[96] = ""; int port = 80; std::string path = "/";
  bool parse(const char *address) {
    if (!strncmp(address, "http://", 7)) { secure = false; address += 7; port = 80; }
    else if (!strncmp(address, "https://", 8)) { secure = true; address += 8; port = 443; }
    else return false;
    const char *end = address; while (*end && *end != '/' && *end != '?' && *end != '#') end++;
    size_t n = end - address; const char *colon = (const char *) memchr(address, ':', n);
    if (address[0] == '[') return false;  // an IPv6 address: not on this chip
    if (colon) { char *stop; const long p = strtol(colon + 1, &stop, 10); if (stop != end || p < 1 || p > 65535) return false; port = (int) p; n = colon - address; }
    if (!n || n >= sizeof host || memchr(address, '@', n)) return false;
    memcpy(host, address, n); host[n] = 0;
    path = *end == '/' ? std::string(end) : *end == '?' ? "/" + std::string(end) : "/";
    const size_t hash = path.find('#'); if (hash != std::string::npos) path.resize(hash);
    for (char c : path) if ((unsigned char) c <= ' ') return false;
    return true;
  }
};

/** Sets (or adds) one query parameter of an address. */
inline std::string withParameter(const std::string &address, const char *name, const char *value) {
  const size_t q = address.find('?'); const std::string key = std::string(name) + "=";
  if (q != std::string::npos) {
    size_t at = q + 1;
    while (at < address.size()) {
      const size_t amp = address.find('&', at), end = amp == std::string::npos ? address.size() : amp;
      if (!address.compare(at, key.size(), key)) return address.substr(0, at) + key + value + address.substr(end);
      if (amp == std::string::npos) break;
      at = amp + 1;
    }
    return address + "&" + key + value;
  }
  return address + "?" + key + value;
}

/** Where the cover is. `picture`: the entity_picture of the player, mostly an address on Home Assistant without its computer
 *  (/api/media_player_proxy/...?token=...&cache=...); `base`: how the panel reaches Home Assistant, such as http://192.168.1.10:8123.
 *  Music Assistant's image proxy (/imageproxy/<id>?size=..&fmt=..) is asked for 160 pixels as JPEG instead of the full picture,
 *  which is a few KB instead of a few hundred (it allows the sizes 0, 80, 160, 256, 512 and 1024). Empty when there is none. */
/** Where Home Assistant probably is, from the address it connects to the panel from: its usual port, plain HTTP. Empty when there is no
 *  address, or an IPv6 one (the fetcher takes IPv4 only). */
inline std::string guessedHomeAssistant(const char *peer) {
  if (peer == nullptr || *peer == 0 || strchr(peer, ':') != nullptr) return std::string();
  return std::string("http://") + peer + ":8123";
}
inline std::string coverAddress(const std::string &base, const std::string &picture) {
  if (picture.empty()) return std::string();
  std::string at = picture;
  if (at[0] == '/') {
    if (base.empty()) return std::string();
    std::string b = base; while (!b.empty() && b.back() == '/') b.pop_back(); at = b + at;
  }
  if (at.compare(0, 7, "http://") && at.compare(0, 8, "https://")) return std::string();
  if (at.find("/imageproxy") != std::string::npos) { at = withParameter(at, "size", "160"); at = withParameter(at, "fmt", "jpeg"); }
  return at;
}

// Temporary failures can resolve while the player keeps the same cover URL.
inline bool retryCover(const char *why) {
  return strstr(why, "memory") || !strcmp(why, "no answer") ||
         !strcmp(why, "the picture did not arrive in time") || !strcmp(why, "the picture stopped arriving");
}

/** An address without what changes when nothing else does (Home Assistant's token), to tell whether the cover is another one. */
inline std::string sameCover(const std::string &address) {
  const size_t q = address.find('?'); if (q == std::string::npos) return address;
  std::string out = address.substr(0, q + 1); size_t at = q + 1;
  while (at <= address.size()) {
    const size_t amp = address.find('&', at), end = amp == std::string::npos ? address.size() : amp;
    if (address.compare(at, 6, "token=")) { if (out.back() != '?') out += '&'; out.append(address, at, end - at); }
    if (amp == std::string::npos) break;
    at = amp + 1;
  }
  return out;
}

}  // namespace artpanel
}  // namespace esphome
