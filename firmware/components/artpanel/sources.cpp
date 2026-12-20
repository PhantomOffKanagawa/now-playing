// Which media player of Home Assistant the panel follows, chosen while it runs (the text "Media player" in panel.yaml, or the local API).
//
// ESPHome subscribes to Home Assistant's entities through a list of subscriptions, each with the entity ID it follows; Home Assistant asks for
// the list when it connects and from then on sends what changes. The panel subscribes once, to the state and the attributes it needs, all with
// the same buffer of its own as their entity ID. When another player is chosen the buffer gets the new ID, the subscriptions are measured
// again, and each connected Home Assistant is sent the panel's subscriptions once more, which it takes at any time
// (homeassistant/components/esphome/manager.py, async_on_state_subscription). States of the player that was followed before still arrive
// until Home Assistant connects again; they are for another ID and nobody takes them.
#include "artpanel.h"
#include "esphome/components/api/api_connection.h"
#include "esphome/components/api/api_server.h"
#include "esphome/core/log.h"

namespace esphome {
namespace artpanel {

// Which subscription an API connection sends next; -1 when it sends none. It is reached as artpanel.cpp reaches the Wi-Fi's members.
template <class Tag, typename Tag::type Member> struct Reach { friend typename Tag::type reach(Tag) { return Member; } };
struct SubsAt { using type = int api::APIConnection::*; friend type reach(SubsAt); }; template struct Reach<SubsAt, &api::APIConnection::state_subs_at_>;

/** The entity ID that every subscription of the panel names. Home Assistant's IDs are at most 255 letters; a player's are far shorter. */
static char followed[128] = "";
static int first = -1;  // the place of the panel's first subscription in ESPHome's list

void ArtPanel::player(const std::string &entity) {
  if (!recalled()) return;  // the text entity starts empty, before what is kept was read
  size_t from = entity.find_first_not_of(" \t"), to = entity.find_last_not_of(" \t"); std::string id = from == std::string::npos ? "" : entity.substr(from, to - from + 1);
  if (!id.empty() && (id.compare(0, 13, "media_player.") || id.size() >= sizeof followed)) { ESP_LOGW("panel", "'%s' is not the entity ID of a media player, such as media_player.living_room", id.c_str()); id.clear(); }
  keep("player", id);
  if (id == followed) return;
  media_.clear(); coverKey_.clear(); haveCover_ = false; words(""); decideAt_ = 0;
  api::APIServer *server = api::global_api_server; if (!server) return;
  if (id.empty()) { snprintf(followed, sizeof followed, "media_player.none"); }  // nothing is followed: an ID that no entity has
  else snprintf(followed, sizeof followed, "%s", id.c_str());
  if (first < 0) {
    if (id.empty()) return;  // nothing to subscribe to yet
    int n = 0; while (server->get_state_sub(n)) n++; first = n;
    for (int a = 0; a < ATTRIBUTES; a++) server->subscribe_home_assistant_state(followed, attributeName(a), [this, a](StringRef value) { this->attribute(a, value.c_str()); });
    ESP_LOGI("panel", "Following %s", followed);
  } else {
    // Measured again: ESPHome keeps the length of each entity ID beside it.
    for (int i = 0; const api::APIServer::HomeAssistantStateSubscription *s = server->get_state_sub(i); i++)
      if (s->entity_id == followed) const_cast<api::APIServer::HomeAssistantStateSubscription *>(s)->entity_id_len = (uint16_t) strlen(followed);
    ESP_LOGI("panel", "Following %s from now on", followed);
  }
  // Every connected Home Assistant is sent the panel's subscriptions again, from the first of them on.
  for (auto &client : server->active_clients()) { int &at = client.get()->*reach(SubsAt()); if (at < 0 || at > first) at = first; }
}

}  // namespace artpanel
}  // namespace esphome
