// The panel as a part of ESPHome. Drawing is Panel (panel.h), which knows neither ESPHome nor the board; here is what only the firmware
// can do: follow a media player of Home Assistant (sources.cpp), fetch and decode its cover without stopping the picture (fetch.cpp),
// answer the local API (api.cpp), keep the idle picture, decide what the LEDs show, and the panel's own network, the cable and updates
// (portal.cpp, usb_port.cpp, verify.cpp, copied from the sister project Tidepool). The entities are in panel.yaml.
#pragma once
#include <string>
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "decode.h"
#include "media.h"
#include "panel.h"

namespace esphome {
namespace web_server { class WebServer; }
namespace http_request { class HttpRequestUpdate; }
namespace time { class RealTimeClock; }
namespace artpanel {

/** What the panel's keys and Home Assistant ask of the player, as bits, for panel.yaml to turn into actions and events. */
enum : uint32_t { DO_PLAY_PAUSE = 1, DO_NEXT = 2, DO_PREVIOUS = 4, DO_LOUDER = 8, DO_QUIETER = 16, DO_SHOW = 32, DO_BRIGHTER = 64, DO_DARKER = 128, DO_SLEEP = 256 };

class Fetch;
class SpotifyLink;

class ArtPanel : public Component, public Panel {
 public:
  void setup() override; void loop() override; void on_shutdown() override; void dump_config() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }

  // ---- from panel.yaml
  /** How many media players the panel follows at most. */
  static constexpr int MAX_PLAYERS = 4;
  /** The media players to follow, such as media_player.living_room, up to MAX_PLAYERS separated by spaces; empty: none (sources.cpp). */
  void clock_player(const std::string &entity);
  void player(const std::string &entity);
  static int player_ids(const std::string &text, std::string ids[MAX_PLAYERS]);
  /** How the panel reaches Home Assistant for covers, such as http://192.168.1.10:8123. */
  void home_assistant(const std::string &address);
  /** Shows the picture at an address: now (for `seconds`, 0 until the next cover) or as the picture for when nothing plays. */
  void show_address(const std::string &address, bool idle, uint32_t seconds);
  void forget_idle();
  void fetch_again() { coverKey_.clear(); reset_clock_art(); }
  /** The title and artist pass once, now (the button Show title, and key D). */
  void show_title() { if (now().active()) { wordsWanted_ = now_playing(); wordsAt_ = millis() | 1; } }
  /** Whether the keys may act on the player: allowed, a player chosen, and Home Assistant connected. */
  bool may_tell_player() const;
  /** What a setting changed: the scene is decided again at once. */
  float sunElevation = NAN, sunAzimuth = NAN;
  int lunarPhase = -1;
  void changed() { decideAt_ = 0; }
  /** The light entity: on or off and how bright, 0..1. */
  void light(bool on, float brightness);
  /** What the keys asked since the last time (DO_*). */
  uint32_t take_actions() { const uint32_t a = actions_; actions_ = 0; return a; }
  void set_clock(time::RealTimeClock *clock) { clock_ = clock; }
  /** A brightness the local API asked for, 0..100, once; -1 for none. panel.yaml sets the light entity to it, so that Home Assistant hears of it. */
  int wanted_brightness() { const int b = wantedBrightness_; wantedBrightness_ = -1; return b; }
  /** True once after the local API chose a player: panel.yaml shows it in the text entity. */
  bool player_asked() { const bool a = playerAsked_; playerAsked_ = false; return a; }
  /** True once after the local API changed a setting of Spotify: panel.yaml shows them in their entities. */
  bool spotify_asked() { const bool a = spotifyAsked_; spotifyAsked_ = false; return a; }
  void settings_page(web_server::WebServer *page);
  void updates(http_request::HttpRequestUpdate *entity) { newer_ = entity; }
  void update_address(const std::string &address);
  std::string check_status = "Not checked yet";
  void look_for_newer();

  // ---- for the sensors in panel.yaml
  std::string now_playing() const;
  std::string last_picture() const { return lastPicture_; }
  /** How the panel reaches Home Assistant for covers: the setting, or, while it is empty, a guess from where Home Assistant connects from. */
  std::string home_assistant_base() const;
  const char *player_state() const { return now().value[STATE].empty() ? "none" : now().value[STATE].c_str(); }
  /** Where what plays comes from now: Home Assistant's player or Spotify (the setting "source": Home Assistant, Spotify, or both). */
  bool using_spotify() const;
  const Media &now() const;
  float track_progress() const {
    const float p = now().progress(epoch(), millis());
    return now().active() && p >= 0 ? 100 * p : NAN;
  }
  /** Home Assistant's player that is shown, among those followed (sources.cpp), and its entity ID. */
  int shown_slot() const; const char *shown_player() const; const Media &ha_media() const { return media_[shown_slot()]; }
  // ---- Spotify (spotify.cpp), for panel.yaml and the panel's page
  void spotify_forget(); std::string spotify_status() const;
  /** The sign-in the setup site made, pasted into the entity Spotify sign-in or sent over USB (docs/SPOTIFY.md). */
  void spotify_sign_in(const std::string &pasted);
  /** The setting "source", from the select. */
  void source(const std::string &s) { keep("source", s); coverKey_.clear(); changed(); }
  /** Bytes of memory free now, and the least since the start. */
  int free_memory() const; int least_memory() const { return least_; }

  // ---- for fetch.cpp and api.cpp
  /** A picture arrived for `target` (COVER, PUSHED or IDLE): decode it from `window`. */
  enum Target : uint8_t { COVER, PUSHED, IDLE, CLOCK_ART };
  Decoded take_picture(Window &window, Target target, const char *from);
  void fetched(Target target, const Decoded &d, const char *from, long bytes, uint32_t ms, int before, int least, int after);
  /** For spotify.cpp: whether a cover is being fetched (one connection at a time), and the clock in seconds since 1970, 0 when unknown. */
  bool fetch_busy() const; bool spotify_busy() const; void spotify_release(); long epoch() const;
  /** The state as JSON for GET /api/state. */
  std::string state_json() const;
  Look look() const;

 protected:
  void restart() override; void forget() override; void said(char level, const char *text) override;
  void allow_hotspot(bool on); void open_hotspot(); void close_hotspot();
  void listen_to_cable(); void answer_cable(); bool improv_lately(uint32_t ms) const;
  void open_door(); void answer_names(); void watch_join(); void open_api(); void answer_api();
  /** One attribute of a followed player (its place among them) arrived from Home Assistant (sources.cpp). */
  void attribute(int slot, int which, const char *value);
  void decide_scene(); void follow_cover(); void play_idle(); void handle_keys(); void pass_words();
  bool hand_cover(const uint8_t *rgb);

  Media media_[MAX_PLAYERS]; uint32_t startedAt_[MAX_PLAYERS] = {}, activeAt_[MAX_PLAYERS] = {}, silentSince_ = 0; bool coverStale_ = false; uint32_t coverRetryAt_ = 0, lookAt_ = 0; std::string coverKey_, coverFailed_, lastPicture_ = "none yet", wordsWanted_; uint32_t wordsAt_ = 0, decideAt_ = 0, pushedUntil_ = 0, volumeAt_ = 0;
  bool haveCover_ = false, pushed_ = false, haveImage_ = false, pendingCover_ = false, hotspot_ = false, listened_ = false, night_ = false, lightOn_ = true;
  FramePixels coverRgb_{}; uint8_t accent_[3] = {255, 255, 255}; float lightLevel_ = .5f; int least_ = 1 << 30;
  // The idle picture, played from its file: how many frames, which one is next and when.
  void reset_clock_art() {
    clockReady_ = clockPending_ = clockFetching_ = false;
    clockRetry_ = decideAt_ = 0;
  }
  std::string clockPicture_;
  uint32_t clockRetry_ = 0;
  bool clockReady_ = false, clockPending_ = false, clockFetching_ = false;
  int idleFrames_ = 0, idleAt_ = 0; uint32_t idleNext_ = 0; bool idleShown_ = false;
  int wantedBrightness_ = -1; bool playerAsked_ = false, spotifyAsked_ = false;
  uint32_t actions_ = 0; Fetch *fetch_ = nullptr; SpotifyLink *spotify_ = nullptr; std::string shownTitle_; time::RealTimeClock *clock_ = nullptr; http_request::HttpRequestUpdate *newer_ = nullptr;
};

}  // namespace artpanel
}  // namespace esphome
