// The panel as a part of ESPHome: starts the second core, follows the player, decides what the LEDs show, and does for the panel what
// only the firmware can (restart, forget, log). The Wi-Fi handling of the panel's own network is copied from the sister project Tidepool.
#include "artpanel.h"
#include "fetch.h"
#include "spotify_link.h"
#include "usb.h"
#include "verify.h"
#include "board.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"
#include "esphome/core/version.h"
#include "esphome/components/network/util.h"
#include "esphome/components/api/api_server.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/components/time/real_time_clock.h"
#ifdef USE_UPDATE
#include "esphome/components/http_request/update/http_request_update.h"
#endif
#ifdef USE_ESP32
#include <esp_system.h>
#else
#include <Arduino.h>
#include <WiFi.h>
#endif

namespace esphome {
namespace artpanel {
static const char *const TAG = "panel";
static const char *const IDLE_FILE = "/idle", *const IDLE_NEW = "/idle.new";
static constexpr int IDLE_FRAME = 2 + BYTES;  // how long it stays in ms, then the picture

// Turning the panel's own network off and on again needs four things of ESPHome's Wi-Fi that are not public there. The class cannot be
// derived from, so they are reached the one way the language allows from outside: a template that is made for a member by name may name
// any member. This holds for the version of ESPHome that scripts/esphome.mjs fetches; after changing that version, try the volume keys.
template <class Tag, typename Tag::type Member> struct Reach { friend typename Tag::type reach(Tag) { return Member; } };
struct HasAp { using type = bool wifi::WiFiComponent::*; friend type reach(HasAp); }; template struct Reach<HasAp, &wifi::WiFiComponent::has_ap_>;
struct SetUpAp { using type = void (wifi::WiFiComponent::*)(); friend type reach(SetUpAp); }; template struct Reach<SetUpAp, &wifi::WiFiComponent::setup_ap_config_>;
struct ListNetworks { using type = void (wifi::WiFiComponent::*)(); friend type reach(ListNetworks); }; template struct Reach<ListNetworks, &wifi::WiFiComponent::start_portal_scan_>;
struct ServePage { using type = void (wifi::WiFiComponent::*)(); friend type reach(ServePage); }; template struct Reach<ServePage, &wifi::WiFiComponent::start_ap_portal_>;
struct ShutAp { using type = void (wifi::WiFiComponent::*)(); friend type reach(ShutAp); }; template struct Reach<ShutAp, &wifi::WiFiComponent::disable_ap_>;
void ArtPanel::allow_hotspot(bool on) { wifi::global_wifi_component->*reach(HasAp()) = on; }
void ArtPanel::open_hotspot() { auto *w = wifi::global_wifi_component; (w->*reach(SetUpAp()))(); if (!w->has_sta()) (w->*reach(ListNetworks()))(); (w->*reach(ServePage()))(); }
void ArtPanel::close_hotspot() { auto *w = wifi::global_wifi_component; if (w->is_ap_active()) (w->*reach(ShutAp()))(); }

int ArtPanel::free_memory() const {
#ifdef USE_ESP32
  return esp_get_free_heap_size();
#else
  return rp2040.getFreeHeap();
#endif
}

/** Before ESPHome's Wi-Fi starts: its own network gets the password of this panel, and none at all when the volume keys turned it off. */
void ArtPanel::setup() {
  listen_to_cable(); open_door(); start();
  wifi::WiFiAP own = wifi::global_wifi_component->get_ap(); own.set_password(hotspot_password()); wifi::global_wifi_component->set_ap(own); allow_hotspot(hotspot_allowed());
  fetch_ = new Fetch(this); spotify_ = new SpotifyLink(this); open_api();
  // The idle picture that was kept: how many frames it has.
  uint8_t head[4]; if (board::readAt(IDLE_FILE, 0, head, 4) == 4 && !memcmp(head, "NPI1", 4)) { int n = 0; uint8_t probe[1]; while (n < 64 && board::readAt(IDLE_FILE, 4 + (long) n * IDLE_FRAME, probe, 1) == 1) n++; idleFrames_ = n; haveImage_ = n > 0; }
  decode_tick = [] { App.feed_wdt(); };
  ESP_LOGI(TAG, "Started with %d KB of memory free; the idle picture has %d frame(s)", free_memory() / 1024, idleFrames_);
}

void ArtPanel::loop() {
  auto *const w = wifi::global_wifi_component; const bool joined = network::is_connected(), open = w->is_ap_active();
  work(joined ? JOINED : !open ? ALONE : w->has_sta() ? OPEN_LOST : OPEN_NEW);
  if (!listened_ && recalled() && !hotspot_allowed() && !w->has_sta()) { listened_ = true; (w->*reach(ListNetworks()))(); }
  switch (hotspot_asked()) {
    case HotspotShow::OPEN: allow_hotspot(true); if (!joined && !open) { ESP_LOGI(TAG, "A volume key opens the panel's own network"); open_hotspot(); } break;
    case HotspotShow::ALLOW: allow_hotspot(true); break;
    case HotspotShow::CLOSE: allow_hotspot(false); ESP_LOGI(TAG, "The volume keys turn the panel's own network off"); close_hotspot(); break;
    default: break;
  }
  // With only its own network on, the Arduino core takes "join this network" for "open a network with that name" (WiFiClass::_beginInternal).
#ifndef USE_ESP32
  if (WiFi.getMode() == WIFI_AP) { WiFi.mode(WIFI_AP_STA); hotspot_ = true; }
#endif
  answer_cable(); answer_names(); watch_join(); answer_api();
  if (hotspot_ && joined) {  // once it has gone from its own network to the home's, it starts again (see Tidepool's notes on this)
    hotspot_ = false;
    if (!improv_lately(180000)) { ESP_LOGI(TAG, "On Wi-Fi for the first time, restarting"); this->set_timeout(6000, []() { App.safe_reboot(); }); }
    else this->set_timeout(180000, []() { if (api::global_api_server != nullptr && api::global_api_server->is_connected()) return; App.safe_reboot(); });
  }
  const int heap = free_memory(); if (heap < least_) least_ = heap;
  if (fetch_) fetch_->step();
  if (lookAt_ && (int32_t) (millis() - lookAt_) >= 0) { lookAt_ = 0; look_for_newer(); }
  if (updating() && spotify_) spotify_->release();  // an update downloads: Spotify's connection makes room for it, and polls wait
  else if (spotify_ && shouldStepSpotify(spotify_->busy(), fetch_busy())) spotify_->step(kept_text("source") == "Spotify" || kept_text("source") == "both");
  // The title passes when it changes while something plays, whichever source it comes from.
  { const Media &m = now(); const std::string t = m.playing() && !m.value[TITLE].empty() ? now_playing() : std::string();
    if (t != shownTitle_) { if (!t.empty() && kept("words") > 0) { wordsWanted_ = t; wordsAt_ = (millis() + 700) | 1; } shownTitle_ = t; }
    // When the player stops, the cover it showed belongs to that playing: should another come next, it appears on its own (follow_cover).
    static bool was = false; if (was && !m.active()) { words(""); coverStale_ = haveCover_ && kept_text("idle") != "last cover"; } if (was != m.active()) decideAt_ = 0; was = m.active();
    // A player that plays and says nothing about it (no title, no cover) is a speaker without metadata, such as a voice assistant's own: after a while the panel says so.
    if (m.playing() && m.value[TITLE].empty() && m.value[PICTURE].empty()) { if (!silentSince_) silentSince_ = millis() | 1; } else silentSince_ = 0; }
  if (pendingCover_) pendingCover_ = !cover(pushed_ ? fetch_->pushed() : coverRgb_);
  handle_keys(); follow_cover(); pass_words(); play_idle();
  if (pushed_ && pushedUntil_ && (int32_t) (millis() - pushedUntil_) >= 0) { pushed_ = false; pushedUntil_ = 0; if (haveCover_) pendingCover_ = !cover(coverRgb_); decideAt_ = 0; }
  if (!decideAt_ || millis() - decideAt_ >= 250) { decideAt_ = millis() | 1; decide_scene(); }
  // For whoever reads the log over the cable: one line a minute about how the panel is doing. It names no network and no password.
  static uint32_t toldAt = 0;
  if (millis() > 5000 && (!toldAt || millis() - toldAt > 60000)) {
    toldAt = millis() | 1; char ip[network::IP_ADDRESS_BUFFER_SIZE], wifi[80] = "no Wi-Fi"; if (joined) snprintf(wifi, sizeof wifi, "on Wi-Fi at %s", network::get_ip_addresses()[0].str_to(ip));
    ESP_LOGI(TAG, PROJECT_TITLE " " ESPHOME_PROJECT_VERSION ": %s; own network: %s; player %s is %s; %.0f pictures a second; %d KB free, least %d KB; last picture: %s",
             wifi, hotspot_now(), kept_text("player").empty() ? "(none)" : kept_text("player").c_str(), player_state(), (double) fps(), heap / 1024, least_ / 1024, lastPicture_.c_str());
  }
}

/** The light entity of panel.yaml: kept, so that after a start the panel is as bright as it was. */
void ArtPanel::light(bool on, float brightness) { lightOn_ = on; lightLevel_ = brightness; keep("lit", on); if (on) keep("brightness", roundf(brightness * 100)); decideAt_ = 0; }

void ArtPanel::decide_scene() {
  const Media &media = now(); State s; s.playing = media.playing(); s.paused = media.paused(); s.haveCover = haveCover_; s.haveImage = haveImage_; s.pushed = pushed_;
  const std::string idle = kept_text("idle"), paused = kept_text("paused"), does = kept_text("night-does"), nightBy = kept_text("night");
  s.idle = idle == "picture" ? State::IDLE_IMAGE : idle == "last cover" ? State::IDLE_COVER : idle == "dark" ? State::IDLE_DARK : State::IDLE_CLOCK;
  s.whenPaused = paused == "cover" ? State::PAUSED_COVER : paused == "dim cover" ? State::PAUSED_DIM : paused == "clock" ? State::PAUSED_CLOCK : State::PAUSED_COVER_CLOCK;
  s.atNight = does == "clock" ? State::NIGHT_CLOCK : does == "dark" ? State::NIGHT_DARK : State::NIGHT_DIM; s.clockAlways = kept("clock-always") > 0;
  Scene scene; Time &t = scene.time; double epoch = 0;
  if (clock_) { const ESPTime now = clock_->now(); if (now.is_valid()) { t.valid = true; t.hour = now.hour; t.minute = now.minute; t.second = now.second; t.weekday = now.day_of_week - 1; t.day = now.day_of_month; t.month = now.month; epoch = (double) now.timestamp; } }
  // Night: by the clock, by the room's light (with a little room between the two ways, so that it does not flicker), or by either.
  const bool byClock = nightBy == "by the clock" || nightBy == "both", byLight = nightBy == "by the room's light" || nightBy == "both";
  const float room = room_light(), dusk = kept("night-light");
  static bool darkRoom = false; if (!std::isnan(room)) darkRoom = darkRoom ? room < dusk + 3 : room < dusk;
  night_ = (byClock && t.valid && atNight(t.hour * 60 + t.minute, (int) kept("night-from"), (int) kept("night-to"))) || (byLight && !std::isnan(room) && darkRoom); s.night = night_;
  scene.progressEnabled = kept("progress") > 0;
  scene.progress = scene.progressEnabled ? media.progress(epoch, millis()) : -1;
  s.clockArt = clockReady_ && t.valid;
  decide(s, scene);
  t.elevation = sunElevation; t.azimuth = sunAzimuth; t.phase = lunarPhase;
  scene.layout = layoutOf(kept_text(scene.clockOver ? "over-layout" : "layout").c_str());
  scene.face = faceOf(kept_text("face").c_str(), Face::LARGE); scene.overFace = faceOf(kept_text("over-face").c_str(), Face::CORNER); scene.backdrop = backdropOf(kept_text("clock-backdrop").c_str());
  if (scene.base == Base::IMAGE && scene.clockOver) {
    scene.layout = layoutOf(kept_text("layout").c_str()); scene.overFace = scene.face;
    scene.progressEnabled = false; scene.progress = -1;
  }
  scene.hours24 = kept("hours24") > 0; scene.fade = (uint16_t) kept("fade");
  static const struct { const char *name; uint8_t c[3]; } COLORS[] = {{"white", {255, 255, 255}}, {"warm white", {255, 196, 140}}, {"red", {255, 40, 30}}, {"orange", {255, 130, 20}}, {"yellow", {255, 220, 40}}, {"green", {60, 230, 90}}, {"blue", {60, 120, 255}}, {"purple", {190, 80, 255}}};
  const std::string color = kept_text("clock-color"); const uint8_t *c = accent_; bool found = false;
  for (const auto &k : COLORS) if (color == k.name) { c = k.c; found = true; }
  if (!found && !(haveCover_ && (scene.base == Base::COVER || s.paused || s.playing))) c = COLORS[0].c;  // "from the cover" without one
  memcpy(scene.clockColor, c, 3); memcpy(scene.barColor, haveCover_ ? accent_ : c, 3);
  this->scene(scene);
  // How bright: as the light is set, lower in a dark room when that is wanted, and at most the night's brightness at night.
  float level = lightOn_ ? lightLevel_ : 0;
  if (level > 0 && kept("auto-brightness") > 0) level = roomBrightness(room, fminf(level, kept("least-brightness") / 100), level);
  if (night_ && s.atNight == State::NIGHT_DIM && level > 0) level = fminf(level, kept("night-brightness") / 100);
  if (scene.base == Base::DARK) level = 0;
  this->level(level);
}

/** A new cover when the player shows another one. The address without Home Assistant's token says whether it is another. */
void ArtPanel::follow_cover() {
  const Media &media = now();
  if (!media.active() || !fetch_) return;
  const std::string address = coverAddress(home_assistant_base(), media.value[PICTURE]), key = sameCover(address);
  if (key == coverKey_) { coverStale_ = false; return; }  // the same cover as before the stop: it stays
  if (key == coverFailed_ && (int32_t) (millis() - coverRetryAt_) < 0) return;  // failed for memory a moment ago: again after a while
  coverKey_ = key; coverFailed_.clear();
  if (coverStale_) { coverStale_ = false; haveCover_ = false; decideAt_ = 0; }  // another cover than the last playing's: the clock stays until it arrives, instead of a crossfade from the old one
  if (address.empty()) {
    haveCover_ = false; decideAt_ = 0;
    lastPicture_ = media.value[PICTURE].empty() ? "the player sends no cover (a voice assistant's own speaker does not: follow its Music Assistant player)" : "the cover is on Home Assistant, and the panel does not know its address: set Home Assistant address";
    return;
  }
  fetch_->start(address, COVER, 0);
}

/** The idle picture, frame by frame from its file, while it is what the LEDs show. */
static Pixels<IDLE_FRAME> idleFrame;  // Both idle modes share this buffer. Player artwork stays in RAM.
void ArtPanel::play_idle() {
  if (fetch_ && !clockPicture_.empty() && !pushed_ && !now().active() && kept_text("idle") == "clock") {
    idleShown_ = false;
    if (clockPending_ && image(idleFrame + 2, true)) { clockReady_ = true; clockPending_ = false; decideAt_ = 0; }
    if (clockPending_ || clockReady_ || fetch_->busy() || (clockRetry_ && (int32_t)(millis() - clockRetry_) < 0)) return;
    const auto address = coverAddress(home_assistant_base(), clockPicture_);
    clockRetry_ = millis() + 30000;
    if (!address.empty()) { clockFetching_ = true; fetch_->start(address, CLOCK_ART, 0); }
    return;
  }
  const bool wanted = haveImage_ && !pushed_ && !now().active() && kept_text("idle") == "picture" && !night_;
  if (!wanted) { idleShown_ = false; return; }
  if (idleShown_ && (idleFrames_ <= 1 || (int32_t) (millis() - idleNext_) < 0)) return;
  clockReady_ = clockPending_ = clockFetching_ = false;
  const int k = idleShown_ ? idleAt_ : 0;
  if (board::readAt(IDLE_FILE, 4 + (long) k * IDLE_FRAME, idleFrame, IDLE_FRAME) != IDLE_FRAME) { haveImage_ = false; return; }
  if (!image(idleFrame + 2, !idleShown_)) return;  // the second core has not taken the last one: next time
  const uint32_t ms = idleFrame[0] | idleFrame[1] << 8; idleNext_ = millis() + (ms ? ms : 100); idleAt_ = (k + 1) % (idleFrames_ ? idleFrames_ : 1); idleShown_ = true;
}

void ArtPanel::handle_keys() {
  const uint32_t k = keys(); if (!k) return;
  // With Spotify as the source the keys go to Spotify itself; the events for automations are fired either way.
  if (using_spotify() && kept("keys-control") > 0) spotify_->command((k & KEY_A ? SpotifyLink::PLAY_PAUSE : 0) | (k & KEY_B ? SpotifyLink::NEXT : 0) | (k & KEY_C ? SpotifyLink::PREVIOUS : 0) | (k & KEY_LOUDER ? SpotifyLink::LOUDER : 0) | (k & KEY_QUIETER ? SpotifyLink::QUIETER : 0));
  if (k & KEY_A) actions_ |= DO_PLAY_PAUSE;
  if (k & KEY_B) actions_ |= DO_NEXT;
  if (k & KEY_C) actions_ |= DO_PREVIOUS;
  if (k & KEY_D) { actions_ |= DO_SHOW; show_title(); }
  if (k & KEY_SLEEP) actions_ |= DO_SLEEP;
  if (k & KEY_BRIGHTER) actions_ |= DO_BRIGHTER;
  if (k & KEY_DARKER) actions_ |= DO_DARKER;
  if (k & (KEY_LOUDER | KEY_QUIETER)) { actions_ |= k & KEY_LOUDER ? DO_LOUDER : DO_QUIETER; volumeAt_ = millis() | 1; if (!using_spotify()) notice("VOL", k & KEY_LOUDER ? "+" : "-", 1500); }
}

bool ArtPanel::using_spotify() const {
  if (!spotify_) return false; const std::string source = kept_text("source"); const Media &spot = spotify_->media();
  if (source == "Spotify") return true;
  if (source != "both") return false;
  return spot.playing() || (!ha_media().active() && spot.active());  // Spotify when it plays, else Home Assistant's player
}
const Media &ArtPanel::now() const { return using_spotify() ? spotify_->media() : ha_media(); }
/** What the setup site made of the sign-in: "<client ID>:<refresh token>", or the token alone when the client ID is set already. Taken,
 *  kept, tried at once; never shown or logged. Spaces around it are forgiven; anything else is refused with a word in the status. */
void ArtPanel::spotify_sign_in(const std::string &pasted) {
  if (!spotify_) return;
  size_t from = pasted.find_first_not_of(" \t\r\n"), to = pasted.find_last_not_of(" \t\r\n"); if (from == std::string::npos) return;
  std::string v = pasted.substr(from, to - from + 1), client = kept_text("spotify-client");
  const size_t colon = v.find(':');
  if (colon != std::string::npos) { client = v.substr(0, colon); v = v.substr(colon + 1); }
  if (!spotifyClientLooksRight(client)) { spotify_->said_outside("The sign-in came without a client ID, and none is set: paste it as the setup site gives it, \"<client ID>:<token>\""); return; }
  if (v.size() < 20 || v.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.~+/=") != std::string::npos) { spotify_->said_outside("That is not a sign-in from the setup site"); return; }
  keep("spotify-client", client); keep("spotify-token", v); spotifyAsked_ = true; coverKey_.clear(); decideAt_ = 0;
  // Signing in means Spotify is wanted: a Source of Home Assistant alone would never ask it (the sign-in would wait forever).
  if (kept_text("source") != "Spotify" && kept_text("source") != "both") keep("source", std::string("both"));
  spotify_->signed_in_anew();
}
void ArtPanel::spotify_forget() { if (spotify_) spotify_->forget(); coverKey_.clear(); decideAt_ = 0; }
std::string ArtPanel::spotify_status() const { return spotify_ ? spotify_->status() : std::string("not started"); }
bool ArtPanel::fetch_busy() const { return fetch_ && fetch_->busy(); }
bool ArtPanel::spotify_busy() const { return spotify_ && spotify_->busy(); }
void ArtPanel::spotify_release() { if (spotify_) spotify_->release(); }
long ArtPanel::epoch() const { if (!clock_) return 0; const ESPTime t = clock_->now(); return t.is_valid() ? (long) t.timestamp : 0; }

bool ArtPanel::may_tell_player() const { return !using_spotify() && kept("keys-control") > 0 && shown_player()[0] != 0 && api::global_api_server != nullptr && api::global_api_server->is_connected(); }

std::string ArtPanel::now_playing() const {
  const std::string &t = now().value[TITLE], &a = now().value[ARTIST];
  if (t.empty() && a.empty() && silentSince_ && millis() - silentSince_ > 10000) return "This player sends no title or cover. Follow its Music Assistant player instead.";
  return t.empty() ? a : a.empty() ? t : t + " - " + a;
}
/** The words pass a moment after the title changed, when the artist has arrived too. */
void ArtPanel::pass_words() {
  if (!wordsAt_ || (int32_t) (millis() - wordsAt_) < 0) return;
  wordsAt_ = 0; words(wordsWanted_);
}

void ArtPanel::attribute(int slot, int which, const char *value) {
  if (slot < 0 || slot >= MAX_PLAYERS) return;
  Media &m = media_[slot]; const bool wasPlaying = m.playing();
  const bool changed = m.set(which, value, millis()); if (!changed && which != VOLUME) return;
  if (which == STATE) { if (m.playing() && !wasPlaying) startedAt_[slot] = millis() | 1; if (m.active()) activeAt_[slot] = millis() | 1; }
  if (which == VOLUME && slot == shown_slot() && volumeAt_ && millis() - volumeAt_ < 4000) { char v[8]; snprintf(v, sizeof v, "%d%%", (int) lroundf(strtof(value, nullptr) * 100)); notice("VOL", v, 1500); }
  if (which == STATE || which == PICTURE) decideAt_ = 0;
}

Look ArtPanel::look() const {
  Look l; const std::string fit = kept_text("fit"); l.fit = fit == "fit" ? Fit::FIT : fit == "stretch" ? Fit::STRETCH : Fit::CROP; l.tune.saturation = kept("saturation") / 100; return l;
}

namespace {
struct Sink { ArtPanel::Target target; uint8_t *first; int frames = 0; bool wrote = true; };
bool sink(void *user, const uint8_t *rgb, uint32_t ms, int index) {
  Sink &s = *static_cast<Sink *>(user);
  if (index == 0) memcpy(s.first, rgb, BYTES);
  if (s.target == ArtPanel::IDLE) {
    uint8_t head[2] = {(uint8_t) (ms & 255), (uint8_t) (ms >> 8 & 255)};
    if (index == 0) s.wrote = board::write(IDLE_NEW, (const uint8_t *) "NPI1", 4);
    s.wrote = s.wrote && board::append(IDLE_NEW, head, 2) && board::append(IDLE_NEW, rgb, BYTES);
  }
  s.frames = index + 1; return s.wrote;
}
}  // namespace

/** Decodes a picture that arrived, and hands it on: a cover, a picture to show now, or the idle picture, which is kept in a file. */
Decoded ArtPanel::take_picture(Window &window, Target target, const char *from) {
  // A cover is decoded straight into coverRgb_: the second core drew from its own copy, and a cover that fails is no cover any more.
  Look l = look(); l.frames = target == IDLE ? 48 : 1; uint8_t *first = target == COVER ? coverRgb_ : fetch_->pushed();
  if (target == CLOCK_ART) first = idleFrame + 2;
  Sink s{target, first};
  const Decoded d = decodePicture(window, l, sink, &s);
  if (!d.ok) { if (target == IDLE) board::remove(IDLE_NEW); return d; }
  switch (target) {
    case CLOCK_ART:
      clockPending_ = clockFetching_; clockFetching_ = false; break;
    case COVER:
      accentOf(coverRgb_, accent_); haveCover_ = true;
      if (pushed_ && !pushedUntil_) pushed_ = false;  // a picture that stays until the next cover
      if (!pushed_) pendingCover_ = !cover(coverRgb_);
      break;
    case PUSHED: pushed_ = true; pendingCover_ = !cover(first); break;
    case IDLE:
      if (!s.wrote || !board::rename(IDLE_NEW, IDLE_FILE)) { board::remove(IDLE_NEW); ESP_LOGW(TAG, "The idle picture could not be kept"); break; }
      idleFrames_ = s.frames; haveImage_ = true; idleShown_ = false; break;
  }
  decideAt_ = 0; (void) from; return d;
}

void ArtPanel::fetched(Target target, const Decoded &d, const char *from, long bytes, uint32_t ms, int before, int least, int after) {
  static const char *const WHAT[] = {"cover", "picture", "idle picture", "clock background"}; char text[200];
  if (d.ok) snprintf(text, sizeof text, "%s: %s %dx%d%s, %ld KB in %u ms; memory free %d KB before, %d KB least, %d KB after", WHAT[target], kindName(d.kind), d.width, d.height, d.kind == Kind::JPEG && d.scale > 1 ? (d.scale == 8 ? " at 1/8" : d.scale == 4 ? " at 1/4" : " at 1/2") : d.frames > 1 ? " animated" : "", (bytes + 1023) / 1024, (unsigned) ms, before / 1024, least / 1024, after / 1024);
  else snprintf(text, sizeof text, "%s failed: %s", WHAT[target], d.why);
  if (target == CLOCK_ART) from = "clock background player";  // Never log the signed picture URL.
  lastPicture_ = text; if (d.ok) ESP_LOGI(TAG, "%s (from %.60s)", text, from); else ESP_LOGW(TAG, "%s (from %.60s)", text, from);
  if (!d.ok && target == COVER) {
    haveCover_ = false; decideAt_ = 0;
    // Short of memory: the panel was busy with something else at the time, and the cover gets another try after a while.
    if (strstr(d.why, "memory")) { coverFailed_ = coverKey_; coverKey_.clear(); coverRetryAt_ = millis() + 15000; }
  }
}

void ArtPanel::show_address(const std::string &address, bool idle, uint32_t seconds) {
  if (!fetch_) return; Url url; if (!url.parse(address.c_str())) { lastPicture_ = "not an address that begins with http:// or https://"; return; }
  pushedUntil_ = !idle && seconds ? (millis() + seconds * 1000) | 1 : 0; fetch_->start(address, idle ? IDLE : PUSHED, seconds);
}
void ArtPanel::forget_idle() { board::remove(IDLE_FILE); haveImage_ = false; idleFrames_ = 0; decideAt_ = 0; }
/** The setting when there is one. Otherwise Home Assistant is taken to be where the first connection to the panel's API comes from, at port
 *  8123 over plain HTTP: right for most homes, and the setting is there for a proxy, HTTPS, another port, or a cluster. */
std::string ArtPanel::home_assistant_base() const {
  const std::string set = kept_text("home-assistant");
  if (!set.empty() || api::global_api_server == nullptr) return set;
  for (const auto &client : api::global_api_server->active_clients()) {
    if (!client) continue;
    char peer[socket::SOCKADDR_STR_LEN]; client->get_peername_to(peer);
    const std::string guess = guessedHomeAssistant(peer); if (!guess.empty()) return guess;
  }
  return set;
}
void ArtPanel::home_assistant(const std::string &address) {
  std::string a = address; while (!a.empty() && (a.back() == '/' || a.back() == ' ')) a.pop_back(); while (!a.empty() && a.front() == ' ') a.erase(0, 1);
  if (!a.empty() && a.compare(0, 7, "http://") && a.compare(0, 8, "https://")) a = "http://" + a;
  keep("home-assistant", a); fetch_again();
}

std::string ArtPanel::state_json() const {
  char text[160]; std::string j = "{\"version\":\"" ESPHOME_PROJECT_VERSION "\",\"player\":"; const auto put = [&](const std::string &s) { jsonText(text, sizeof text, s.c_str()); j += text; };
  put(kept_text("player")); j += ",\"source\":"; put(using_spotify() ? "Spotify" : "Home Assistant"); j += ",\"state\":"; put(player_state()); j += ",\"title\":"; put(now().value[TITLE]); j += ",\"artist\":"; put(now().value[ARTIST]); j += ",\"album\":"; put(now().value[ALBUM]);
  j += ",\"spotify\":{\"status\":"; put(spotify_status()); j += ",\"signed_in\":"; j += spotify_ && spotify_->signed_in() ? "true" : "false"; j += ",\"client\":"; put(kept_text("spotify-client"));
  j += ",\"source_setting\":"; put(kept_text("source").empty() ? std::string("Home Assistant") : kept_text("source")); j += "}";
  const float p = now().progress(clock_ && clock_->now().is_valid() ? (double) clock_->now().timestamp : 0, millis()); j += ",\"progress\":"; jsonNumber(text, sizeof text, p < 0 ? NAN : p); j += text;
  j += ",\"cover\":"; j += haveCover_ ? "true" : "false"; j += ",\"pushed\":"; j += pushed_ ? "true" : "false"; j += ",\"idle_picture_frames\":" + std::to_string(idleFrames_);
  j += ",\"night\":"; j += night_ ? "true" : "false"; j += ",\"on\":"; j += lightOn_ ? "true" : "false"; j += ",\"brightness\":" + std::to_string((int) lroundf(lightLevel_ * 100));
  j += ",\"home_assistant\":"; put(home_assistant_base()); j += ",\"shown_player\":"; put(using_spotify() ? "" : shown_player()); j += ",\"last_picture\":"; put(lastPicture_); j += ",\"memory_free\":" + std::to_string(free_memory()) + ",\"fps\":"; jsonNumber(text, sizeof text, fps()); j += text; j += "}";
  return j;
}

void ArtPanel::update_address(const std::string &address) {
#ifdef USE_UPDATE
  if (newer_) newer_->set_source_url(address.empty() ? "http://update.invalid/none.json" : address.c_str());
  if (!address.empty() && network::is_connected()) lookAt_ = (millis() + 2000) | 1;  // a new address is looked at right away, not in six hours
#endif
}
void ArtPanel::look_for_newer() {
#ifdef USE_UPDATE
  const std::string at = kept_text("updates");
  if (!newer_ || at.empty()) { check_status = "Update address not set"; return; }
  if (!network::is_connected()) { check_status = "Check failed: Wi-Fi disconnected"; return; }
  if (newer_->state == update::UPDATE_STATE_INSTALLING) { check_status = "Installing"; return; }
  if (fetch_->busy() || spotify_busy()) { check_status = "Media busy: try again"; return; }
  check_status = "Checking";
  spotify_release();  // the connection kept open to Spotify goes first: the look needs its memory (an encrypted connection of its own)
  newer_->update();
#endif
}

void ArtPanel::on_shutdown() { stop(); }
void ArtPanel::dump_config() { ESP_LOGCONFIG(TAG, PROJECT_TITLE " on " ARTPANEL_BOARD ": %dx%d LEDs; its own network: %s; updates: %s", W, H, hotspot_now(), update_guard()); }
void ArtPanel::restart() { App.safe_reboot(); }
void ArtPanel::forget() { global_preferences->reset(); }
void ArtPanel::said(char level, const char *text) {
  if (level == 'E') ESP_LOGE(TAG, "%s", text); else if (level == 'W') ESP_LOGW(TAG, "%s", text); else if (level == 'I') ESP_LOGI(TAG, "%s", text); else ESP_LOGD(TAG, "%s", text);
}

}  // namespace artpanel
}  // namespace esphome
