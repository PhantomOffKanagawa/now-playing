// Which media players of Home Assistant the panel follows, chosen while it runs (the text "Media player" in panel.yaml, or the local API):
// up to MAX_PLAYERS of them, and the one that plays is shown (ArtPanel::shown_slot).
//
// ESPHome subscribes to Home Assistant's entities through a list of subscriptions, each with the entity ID it follows; Home Assistant asks for
// the list when it connects and from then on sends what changes. The panel subscribes once for each player it is given, to the state and the
// attributes it needs, all with a buffer of its own as their entity ID. When other players are chosen the buffers get the new IDs (an unused
// one an ID that no entity has), the subscriptions are measured again, and each connected Home Assistant is sent the panel's subscriptions
// once more, which it takes at any time (homeassistant/components/esphome/manager.py, async_on_state_subscription). States of a player that
// was followed before still arrive until Home Assistant connects again; they are for another ID and nobody takes them.
#include "artpanel.h"
#include "esphome/components/api/api_connection.h"
#include "esphome/components/api/api_server.h"
#include "esphome/core/log.h"

namespace esphome {
namespace artpanel {

// Which subscription an API connection sends next; -1 when it sends none. It is reached as artpanel.cpp reaches the Wi-Fi's members.
template <class Tag, typename Tag::type Member> struct Reach { friend typename Tag::type reach(Tag) { return Member; } };
struct SubsAt { using type = int api::APIConnection::*; friend type reach(SubsAt); }; template struct Reach<SubsAt, &api::APIConnection::state_subs_at_>;

/** The entity IDs that the panel's subscriptions name, one buffer for each place. Home Assistant's IDs are at most 255 letters; a player's
 *  are far shorter. */
static char followed[ArtPanel::MAX_PLAYERS][128];
static const char NONE[] = "media_player.none";  // nothing is followed in that place: an ID that no entity has
static int first = -1;  // the place of the panel's first subscription in ESPHome's list
static int places = 0;  // how many places have subscriptions

/** The entity IDs in a setting, separated by spaces or commas, cleaned: at most MAX_PLAYERS, each a media player's. */
int ArtPanel::player_ids(const std::string &text, std::string ids[MAX_PLAYERS]) {
  int n = 0; size_t i = 0;
  const auto sep = [](char c) { return c == ' ' || c == ',' || c == '\t' || c == '\n' || c == '\r' || c == ';'; };
  while (i < text.size()) {
    while (i < text.size() && sep(text[i])) i++;
    size_t j = i; while (j < text.size() && !sep(text[j])) j++;
    if (j > i) {
      const std::string id = text.substr(i, j - i);
      if (id.compare(0, 13, "media_player.") || id.size() >= sizeof followed[0]) ESP_LOGW("panel", "'%s' is not the entity ID of a media player, such as media_player.living_room", id.c_str());
      else if (n >= MAX_PLAYERS) ESP_LOGW("panel", "At most %d players: %s is left out", MAX_PLAYERS, id.c_str());
      else { bool twice = false; for (int k = 0; k < n; k++) twice |= ids[k] == id; if (!twice) ids[n++] = id; }
    }
    i = j;
  }
  return n;
}

// Follow only the picture. This subscription never participates in playback or key routing.
void ArtPanel::clock_player(const std::string &entity) {
  if (!recalled()) return;
  static char id[128] = "";
  static int index = -1;
  if (!entity.empty() && (entity.size() <= 13 || entity.size() >= sizeof id || entity.compare(0, 13, "media_player.") ||
      entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_", 13) != std::string::npos)) return;
  keep("clock-player", entity);
  auto *server = api::global_api_server;
  if (!server || entity == id || (entity.empty() && index < 0)) return;
  clockPicture_.clear(); reset_clock_art();
  snprintf(id, sizeof id, "%s", entity.empty() ? NONE : entity.c_str());
  if (index < 0) {
    index = 0; while (server->get_state_sub(index)) index++;
    server->subscribe_home_assistant_state(id, attributeName(PICTURE), [this](StringRef value) {
      const std::string picture = kept_text("clock-player").empty() || value.empty() ? "" : value.c_str();
      if (picture == clockPicture_) return;
      clockPicture_ = picture == "None" || picture.size() > 1024 ? "" : picture;
      reset_clock_art();
    });
  } else {
    auto *sub = const_cast<api::APIServer::HomeAssistantStateSubscription *>(server->get_state_sub(index));
    sub->entity_id_len = (uint16_t) strlen(id);
  }
  for (auto &client : server->active_clients()) { int &at = client.get()->*reach(SubsAt()); if (at < 0 || at > index) at = index; }
}

void ArtPanel::player(const std::string &entity) {
  if (!recalled()) return;  // the text entity starts empty, before what is kept was read
  std::string ids[MAX_PLAYERS]; const int n = player_ids(entity, ids);
  std::string clean; for (int k = 0; k < n; k++) { if (k) clean += ' '; clean += ids[k]; }
  keep("player", clean);
  bool same = n <= places; for (int k = 0; same && k < MAX_PLAYERS; k++) same = (k < n ? ids[k] : std::string(k < places ? NONE : "")) == (k < places ? followed[k] : "");
  if (same && places) return;
  for (int k = 0; k < MAX_PLAYERS; k++) { media_[k].clear(); startedAt_[k] = activeAt_[k] = 0; }
  coverKey_.clear(); haveCover_ = false; words(""); decideAt_ = 0;
  api::APIServer *server = api::global_api_server; if (!server) return;
  for (int k = 0; k < MAX_PLAYERS; k++) {
    const char *id = k < n ? ids[k].c_str() : NONE;
    if (k >= places) {
      if (k >= n) break;  // no subscription in this place yet, and nothing to follow with it
      if (first < 0) { int m = 0; while (server->get_state_sub(m)) m++; first = m; }
      snprintf(followed[k], sizeof followed[k], "%s", id);
      for (int a = 0; a < ATTRIBUTES; a++) server->subscribe_home_assistant_state(followed[k], attributeName(a), [this, k, a](StringRef value) { this->attribute(k, a, value.c_str()); });
      places = k + 1; ESP_LOGI("panel", "Following %s", followed[k]);
    } else {
      if (!strcmp(followed[k], id)) continue;
      snprintf(followed[k], sizeof followed[k], "%s", id);
      // Measured again: ESPHome keeps the length of each entity ID beside it.
      for (int i = 0; const api::APIServer::HomeAssistantStateSubscription *s = server->get_state_sub(i); i++)
        if (s->entity_id == followed[k]) const_cast<api::APIServer::HomeAssistantStateSubscription *>(s)->entity_id_len = (uint16_t) strlen(followed[k]);
      if (k < n) ESP_LOGI("panel", "Following %s from now on", followed[k]);
    }
  }
  // Every connected Home Assistant is sent the panel's subscriptions again, from the first of them on.
  for (auto &client : server->active_clients()) { int &at = client.get()->*reach(SubsAt()); if (at < 0 || at > first) at = first; }
}

/** Which of the followed players is shown: the one playing that started last; else the one that was active last; else the first that has a
 *  state at all. */
int ArtPanel::shown_slot() const {
  int best = -1; uint32_t at = 0;
  for (int k = 0; k < MAX_PLAYERS; k++) if (media_[k].playing() && (best < 0 || (int32_t) (startedAt_[k] - at) > 0)) { best = k; at = startedAt_[k]; }
  if (best >= 0) return best;
  for (int k = 0; k < MAX_PLAYERS; k++) if (media_[k].active() && (best < 0 || (int32_t) (activeAt_[k] - at) > 0)) { best = k; at = activeAt_[k]; }
  if (best >= 0) return best;
  for (int k = 0; k < MAX_PLAYERS; k++) if (!media_[k].value[STATE].empty()) return k;
  return 0;
}
/** The entity ID of the player that is shown; empty when none is followed. */
const char *ArtPanel::shown_player() const { const int k = shown_slot(); return k < places && strcmp(followed[k], NONE) ? followed[k] : ""; }

}  // namespace artpanel
}  // namespace esphome
