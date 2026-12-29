// What a phone meets on the panel's own network (portal.h), on the chip: the names, and the page with the choice between Wi-Fi and settings.
#include "artpanel.h"
#include "portal.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/components/captive_portal/captive_portal.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/components/network/util.h"
#include "esphome/components/wifi/wifi_component.h"
#ifdef USE_WEBSERVER
#include "esphome/components/web_server/web_server.h"
#endif
#ifdef USE_ESP32
#include <lwip/sockets.h>
#else
#include <WiFi.h>
extern "C" {
#include <cyw43.h>
}
#include <WiFiUdp.h>
#endif

namespace esphome { namespace artpanel {

static const char *const TAG = "tidepool";

#ifndef USE_ESP32
// ESPHome's page for the Wi-Fi keeps its server of names to itself. The same way in as for the Wi-Fi's members in tidepool.cpp: after changing
// ESPHOME in scripts/native/esphome.mjs this either compiles or says which name is gone. Then try `dig` against a panel (native/README.md).
template <class Tag, typename Tag::type Member> struct Reach { friend typename Tag::type reach(Tag) { return Member; } };
struct Names { using type = web_server_base::CaptiveDNS captive_portal::CaptivePortal::*; friend type reach(Names); }; template struct Reach<Names, &captive_portal::CaptivePortal::dns_>;

struct Leases { using type = dhcp_server_t *WiFiClass::*; friend type reach(Leases); }; template struct Reach<Leases, &WiFiClass::_dhcpServer>;

// The address of the panel's own network is kept by the chip's software where nothing of ESPHome reaches it: ESPHome's own setting for it does
// nothing on this chip, and WiFi.softAPConfig() sets the address toward the home's Wi-Fi instead when it is called before that network is open.
struct OwnAt { using type = IPAddress WiFiClass::*; friend type reach(OwnAt); }; template struct Reach<OwnAt, &WiFiClass::_apIP>;
struct OwnWay { using type = IPAddress WiFiClass::*; friend type reach(OwnWay); }; template struct Reach<OwnWay, &WiFiClass::_apGW>;
struct OwnMask { using type = IPAddress WiFiClass::*; friend type reach(OwnMask); }; template struct Reach<OwnMask, &WiFiClass::_apMask>;

#endif
static PortalNotes notes;
PortalNotes &portal_notes() { return notes; }
static void note(const char *text) { notes.add(millis() / 1000, text); }

// What the chip's driver says while it tries to join the home's Wi-Fi, laid over each other (joinSays in portal.h). A try holds the first
// core for seconds, so a timer looks every 10 ms: the driver's state is one number, and reading it disturbs nothing. (The driver's events
// themselves would say more, but ESPHome already listens there, and only one can.)
#ifdef USE_ESP32
static const char *joinSaid = "";
static bool near(AsyncWebServerRequest *request) {
  if (!wifi::global_wifi_component->is_ap_active()) return false;
  sockaddr_storage addr{};
  socklen_t len = sizeof addr;
  int fd = httpd_req_to_sockfd(*request);
  if (getsockname(fd, reinterpret_cast<sockaddr *>(&addr), &len) || addr.ss_family != AF_INET) return false;
  return reinterpret_cast<sockaddr_in *>(&addr)->sin_addr.s_addr == inet_addr("4.3.2.1");
}
static std::string path_of(AsyncWebServerRequest *request) {
  char buffer[AsyncWebServerRequest::URL_BUF_SIZE];
  return request->url_to(buffer).c_str();
}
#else
static volatile uint32_t joinSeen = 0; static const char *joinSaid = "";
static bool joinLook(repeating_timer_t *) { const uint32_t s = cyw43_state.wifi_join_state; if (s) joinSeen = joinSeen | 1u << (s & 15) | (s & 0xe00); return true; }

/** Whether the request came to the address of the panel's own network from an address of that network. */
static bool near(AsyncWebServerRequest *request) {
  auto *const w = wifi::global_wifi_component; if (!w->is_ap_active() || request->client() == nullptr) return false;
  const IPAddress own = w->wifi_soft_ap_ip(), from = request->client()->remoteIP();
  return request->client()->localIP() == own && from[0] == own[0] && from[1] == own[1] && from[2] == own[2];
}

static std::string path_of(AsyncWebServerRequest *request) { return request->url().c_str(); }
#endif
/** The address of the panel on its own network, as text. */
static std::string here() { char text[network::IP_ADDRESS_BUFFER_SIZE]; return wifi::global_wifi_component->wifi_soft_ap_ip().str_to(text); }

/** Whether the request names the panel's own address as the computer it wants, or none. */
static bool own(AsyncWebServerRequest *request) {
#ifdef USE_ESP32
  const auto host = request->get_header("Host").value_or("");
  if (host.empty()) return true;
#else
  const String &host = request->host(); if (host.length() == 0) return true;
#endif
  const std::string at = here(); return host == at.c_str() || host == (at + ":80").c_str();
}

/** Whether the address presses a button that is under configuration: /button/<its id or its name>/press. */
static bool guarded(const char *url) {
  if (strncmp(url, "/button/", 8) != 0) return false;
  const char *const id = url + 8, *const end = strchr(id, '/'); const size_t n = end ? (size_t) (end - id) : strlen(id);
  for (auto *b : App.get_buttons()) {
    if (b->get_entity_category() != ENTITY_CATEGORY_CONFIG) continue;
    char text[OBJECT_ID_MAX_LEN]; b->write_object_id_to(text, sizeof text); const auto &name = b->get_name();
    if ((strlen(text) == n && !strncmp(text, id, n)) || (name.size() == n && !strncmp(name.c_str(), id, n))) return true;
  }
  return false;
}

/** In front of ESPHome's two pages, because it was added first (the panel is set up before the Wi-Fi). */
class Door : public AsyncWebHandler {
 public:
#ifdef USE_WEBSERVER
  static web_server::WebServer *settings;
#endif
  bool canHandle(AsyncWebServerRequest *request) const override {
#ifdef USE_ESP32
    if (portalBeside(static_cast<httpd_req_t *>(*request)->uri)) return true;
#endif
    const PortalTo way = to(request);
#ifndef USE_ESP32
    static const char *const WAY[] = {"esphome", "choice", "settings", "403", "302"};
    // Every request passes here once, before anybody answers it. On the home's Wi-Fi nothing is written down: this is about the panel's own network.
    if (wifi::global_wifi_component->is_ap_active()) {
      char text[PortalNotes::TEXT + 1]; snprintf(text, sizeof text, "http %s %.34s%.22s > %s", request->methodToString(), request->host().c_str(), request->url().c_str(), WAY[(int) way]); note(text);
      if (request->hasHeader("User-Agent")) { snprintf(text, sizeof text, "agent %.60s", request->header("User-Agent").c_str()); note(text); }
    }
#endif
    return way != PortalTo::ESPHOME;
  }
  void handleRequest(AsyncWebServerRequest *request) override {
#ifdef USE_ESP32
    httpd_req_t *raw = *request;
    if (const char *target = portalBeside(raw->uri)) {
      if (target[1] == '/' || strchr(target, '\\')) return request->send(400, "text/plain", "Invalid path");
      httpd_resp_set_status(raw, "307 Temporary Redirect");
      httpd_resp_set_hdr(raw, "Location", target);
      httpd_resp_send(raw, nullptr, 0);
      return;
    }
#endif
#ifdef USE_ESP32
    using String = std::string;
#endif
    switch (to(request)) {
      case PortalTo::ELSEWHERE: { auto *const on = request->beginResponse(302, "text/plain", ""); on->addHeader("Location", (String("http://") + here().c_str() + "/").c_str()); on->addHeader("Cache-Control", "no-store"); request->send(on); break; }
      case PortalTo::REFUSED: request->send(403, "text/plain", "Only from the panel's own network: hold volume up on the panel and join its network."); break;
#ifdef USE_WEBSERVER
      case PortalTo::SETTINGS: settings->handle_index_request(request); break;
#endif
      default: { auto *const page = request->beginResponse(200, "text/html", String(PORTAL_CHOICE) + joinSaid + PORTAL_CHOICE_END); page->addHeader("Cache-Control", "no-store"); request->send(page); }
    }
  }

 private:
  static PortalTo to(AsyncWebServerRequest *request) {
    const auto *const portal = captive_portal::global_captive_portal; const auto path = path_of(request); const char *const url = path.c_str(); bool page = false, wanted = false;
#ifdef USE_WEBSERVER
    page = settings != nullptr; wanted = page && settings->canHandle(request);
#endif
    const PortalTo to = portalRoute(url, request->method() == HTTP_GET, portal != nullptr && portal->is_active(), near(request), wanted, request->method() != HTTP_GET && guarded(url), own(request));
    return to == PortalTo::SETTINGS && !page ? PortalTo::ESPHOME : to;
  }
};

#ifdef USE_WEBSERVER
web_server::WebServer *Door::settings = nullptr;
void ArtPanel::settings_page(web_server::WebServer *page) { Door::settings = page; }
#endif

void ArtPanel::open_door() {
#ifndef USE_ESP32
  const IPAddress own(PORTAL_IP[0], PORTAL_IP[1], PORTAL_IP[2], PORTAL_IP[3]); WiFi.*reach(OwnAt()) = own; WiFi.*reach(OwnWay()) = own; WiFi.*reach(OwnMask()) = IPAddress(255, 255, 255, 0);
#endif
  static Door door; web_server_base::global_web_server_base->add_handler_without_auth(&door); }

/** The addresses beside ESPHome's page of settings lose their beginning before anybody looks at them (portalBeside), so they arrive where
 *  ESPHome expects them. */
#ifdef USE_ESP32
void ArtPanel::watch_join() {}
void ArtPanel::answer_names() {}
#else
class Beside : public AsyncWebRewrite {
 public:
  Beside() : AsyncWebRewrite("/settings/", "/") {}
  bool match(AsyncWebServerRequest *request) override { const char *const to = portalBeside(request->url().c_str()); if (to) _toUrl = to; return to; }
};

/** What became of the tries to join the home's Wi-Fi, as a note: it is there again after the notes began anew. */
static void join_note() { if (!*joinSaid) return; char text[PortalNotes::TEXT + 1]; snprintf(text, sizeof text, "wifi: %s", joinSaid); note(text); }

void ArtPanel::watch_join() {
  static repeating_timer_t timer; static bool looking = false, beside = false; static uint32_t all = 0, last = 0, since = 0, looked = 0, stored = 0;
  if (!looking) looking = add_repeating_timer_ms(10, joinLook, nullptr, &timer);
  if (!beside) if (auto *const server = web_server_base::global_web_server_base->get_server()) { server->addRewrite(new Beside()); beside = true; }
  // What the tries came to is said once the driver has been quiet for three seconds, and again only when it changes. It starts over when
  // the panel is on the Wi-Fi, and when another name or password is stored (only a sum of them is kept here, to see that; between tries ESPHome has none chosen).
  const uint32_t now = millis(); if (now - looked < 1000) return;
  looked = now; const uint32_t seen = joinSeen; const bool joined = network::is_connected();
  const auto sta = wifi::global_wifi_component->get_sta(); uint32_t sum = 2166136261u; for (const StringRef &text : {sta.get_ssid(), sta.get_password()}) for (size_t i = 0; i <= text.size(); i++) sum = (sum ^ (uint8_t) text.c_str()[i]) * 16777619u;
  if ((sum != stored && !sta.get_ssid().empty()) || joined) { stored = sum; all = 0; joinSeen = 0; last = 0; if (!joined) { joinSaid = ""; return; } }
  if (seen != last) { last = seen; since = now; }
  if (!joined && now - since < 3000) return;
  all |= seen; const char *const says = joinSays(all, joined); if (!*says || says == joinSaid) return;
  joinSaid = says; join_note(); ESP_LOGI(TAG, "%s (the driver said %x)", says, (unsigned) all);
}

void ArtPanel::answer_names() {
  static WiFiUDP port; static bool open = false; auto *const portal = captive_portal::global_captive_portal;
  const bool wanted = portal != nullptr && portal->is_active();
  if (!wanted) { if (open) { port.stop(); open = false; } return; }
  // Who is on the panel's network, and which addresses it gave out: once a second, into the notes.
  static uint32_t looked = 0; static int stations = -1; static uint8_t known[DHCPS_MAX_IP][6];
  if (millis() - looked >= 1000) {
    looked = millis(); char text[PortalNotes::TEXT + 1]; const int now = WiFi.softAPgetStationNum();
    if (now != stations) { if (stations <= 0 && now > 0) { notes.clear(); join_note(); } stations = now; snprintf(text, sizeof text, "joined: %d", now); note(text); }
    if (const dhcp_server_t *const d = WiFi.*reach(Leases())) for (int i = 0; i < DHCPS_MAX_IP; i++) { const uint8_t *const m = d->lease[i].mac; if (!memcmp(m, known[i], 6)) continue; memcpy(known[i], m, 6); snprintf(text, sizeof text, "address .%d for a device ending %02x:%02x", DHCPS_BASE_IP + i, m[4], m[5]); note(text); }
  }
  // ESPHome's own server of names has to let go of the port first; it starts again each time the panel's network opens.
  auto &theirs = portal->*reach(Names()); if (theirs.is_running()) theirs.stop();
  if (!open) { open = port.begin(53) != 0; if (!open) return; ESP_LOGI(TAG, "Every name leads to the panel while its own network is open"); }
  for (int i = 0; i < 4; i++) {
    const int size = port.parsePacket(); if (size <= 0) return;
    uint8_t in[300], out[320]; const int n = port.read(in, sizeof in); const IPAddress own = wifi::global_wifi_component->wifi_soft_ap_ip(); const uint8_t ip[4] = {own[0], own[1], own[2], own[3]};
    const int m = n > 0 && size <= (int) sizeof in ? dnsReply(in, n, out, sizeof out, ip) : 0;
    if (n >= 12) { char text[PortalNotes::TEXT + 1] = "name "; dnsNote(in, n, out, m, text + 5, sizeof text - 5); note(text); }
    if (m > 0 && port.beginPacket(port.remoteIP(), port.remotePort())) { port.write(out, (size_t) m); port.endPacket(); }
  }
}

#endif
}}
