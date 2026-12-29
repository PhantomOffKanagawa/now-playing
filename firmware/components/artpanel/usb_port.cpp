// Settings over the cable (docs/USB.md), the half that knows ESPHome: every entity that Home Assistant gets is a thing here, found in
// ESPHome's own lists, so that a new entity in panel.yaml is there without a line of code. The lines themselves are usb.h.
// The serial port is also the log's and Improv's. ESPHome's Improv reads the port through the logger and throws away what is no packet of
// its own, so this file puts a reader of its own between the logger and the port: it takes the lines of this protocol out and gives every
// other byte to whoever reads, in order. Improv itself is untouched.
#include "artpanel.h"
#include "usb.h"
#include "portal.h"
#include "esphome/core/application.h"
#include "esphome/core/defines.h"
#include "esphome/core/hal.h"
#include "esphome/core/version.h"
#include "esphome/components/logger/logger.h"
#include "esphome/components/network/util.h"
#ifndef USE_ESP32
#include <Arduino.h>
#endif

namespace esphome { namespace artpanel {
namespace {
#ifndef USE_ESP32
// The logger keeps its port to itself; it is reached as tidepool.cpp reaches the Wi-Fi's members, and for the same version of ESPHome.
template <class Tag, typename Tag::type Member> struct Reach { friend typename Tag::type reach(Tag) { return Member; } };
struct Console { using type = Stream *logger::Logger::*; friend type reach(Console); }; template struct Reach<Console, &logger::Logger::hw_serial_>;

#endif
UsbPort lines;
ArtPanel *self = nullptr;
uint32_t improvAt = 0;

/** The port as the logger and Improv see it from now on. What is written goes out as before; what is read is only what is not ours. */
#ifdef USE_ESP32
struct Console {
  int available() { return 1; }
  int read() { uint8_t c; return logger::global_logger->console_read(c) ? c : -1; }
  int availableForWrite() { return 256; }
  void write(const uint8_t *p, size_t n) { logger::global_logger->console_write(p, n); }
};
struct Tap {
  Console console, *port = &console;
#else
struct Tap : public Stream {
  Stream *port = nullptr;
#endif
  uint8_t kept[64]; int first = 0, n = 0, spelled = 0;
  void pump() {
    static const char IMPROV[] = "IMPROV"; uint8_t on[5];
    while (!lines.waiting() && n <= (int) sizeof kept - 5 && port->available() > 0) { // what comes after a line of ours stays in the port until that line is answered
      const int c = port->read(); if (c < 0) break;
      const int more = lines.take((uint8_t) c, millis(), on);
      for (int i = 0; i < more; i++) { kept[(first + n++) % sizeof kept] = on[i]; spelled = on[i] == (uint8_t) IMPROV[spelled] ? spelled + 1 : on[i] == 'I'; if (spelled == 6) { spelled = 0; improvAt = millis() | 1; } }
    }
  }
#ifndef USE_ESP32
  int available() override { pump(); return n; }
  int read() override { pump(); if (!n) return -1; const int c = kept[first]; first = (first + 1) % sizeof kept; n--; return c; }
  int peek() override { pump(); return n ? kept[first] : -1; }
  size_t write(uint8_t c) override { return port->write(c); }
  size_t write(const uint8_t *buffer, size_t size) override { return port->write(buffer, size); }
  int availableForWrite() override { return port->availableForWrite(); }
  void flush() override { port->flush(); }
#endif
} tap;

enum Kind : uint8_t { SELECT, NUMBER, SWITCH, TEXT, LIGHT, BUTTON, SENSOR, TEXT_SENSOR };
const char *const KINDS[] = {"select", "number", "switch", "text", "light", "button", "sensor", "text_sensor"};
struct Thing { EntityBase *entity; Kind kind; };

struct Entities : UsbThings {
  Thing all[96]; int n = 0; bool found = false;
  void add(EntityBase *e, Kind kind) { if (!e->is_internal() && n < (int) (sizeof all / sizeof all[0])) all[n++] = {e, kind}; }
  /** The order of USB.md: what can be set, what can be pressed, what is reported. Found once, after every entity is there. */
  void find() {
    if (found) return;
    found = true;
#ifdef USE_SELECT
    for (auto *e : App.get_selects()) add(e, SELECT);
#endif
#ifdef USE_NUMBER
    for (auto *e : App.get_numbers()) add(e, NUMBER);
#endif
#ifdef USE_SWITCH
    for (auto *e : App.get_switches()) add(e, SWITCH);
#endif
#ifdef USE_TEXT
    for (auto *e : App.get_texts()) add(e, TEXT);
#endif
#ifdef USE_LIGHT
    for (auto *e : App.get_lights()) add(e, LIGHT);
#endif
#ifdef USE_BUTTON
    for (auto *e : App.get_buttons()) add(e, BUTTON);
#endif
#ifdef USE_SENSOR
    for (auto *e : App.get_sensors()) add(e, SENSOR);
#endif
#ifdef USE_TEXT_SENSOR
    for (auto *e : App.get_text_sensors()) add(e, TEXT_SENSOR);
#endif
  }
  int count() override { find(); return n; }
  void id(int i, char *to, size_t size) override { all[i].entity->write_object_id_to(to, size); }
  size_t value(const Thing &t, char *to, size_t size) {
    switch (t.kind) {
      case SELECT: { auto *e = static_cast<select::Select *>(t.entity); return jsonText(to, size, e->has_state() ? e->current_option().c_str() : ""); }
      case NUMBER: return jsonNumber(to, size, static_cast<number::Number *>(t.entity)->state);
      case SWITCH: return (size_t) snprintf(to, size, static_cast<switch_::Switch *>(t.entity)->state ? "true" : "false");
      case TEXT: return jsonText(to, size, static_cast<text::Text *>(t.entity)->state.c_str());
      case LIGHT: return (size_t) snprintf(to, size, static_cast<light::LightState *>(t.entity)->remote_values.is_on() ? "true" : "false");
      case SENSOR: { auto *e = static_cast<sensor::Sensor *>(t.entity); return jsonNumber(to, size, e->has_state() ? e->state : NAN); }
      case TEXT_SENSOR: return jsonText(to, size, static_cast<text_sensor::TextSensor *>(t.entity)->get_state().c_str());
      default: to[0] = 0; return 0;
    }
  }
  size_t thing(int i, char *to, size_t size) override {
    const Thing &t = all[i]; char text[OBJECT_ID_MAX_LEN]; char name[ENTITY_NAME_BUF_SIZE]; t.entity->write_object_id_to(text, sizeof text);
    size_t at = (size_t) snprintf(to, size, "\"id\":"); at += jsonText(to + at, size - at, text); at += (size_t) snprintf(to + at, size - at, ",\"kind\":\"%s\",\"name\":", KINDS[t.kind]);
    at += jsonText(to + at, size - at, t.entity->get_name_to(std::span<char, ENTITY_NAME_BUF_SIZE>(name)).c_str());
    if (t.kind != BUTTON) { at += (size_t) snprintf(to + at, size - at, ",\"value\":"); at += value(t, to + at, size - at); }
    if (t.kind == SELECT) at += (size_t) snprintf(to + at, size - at, ",\"options\":%d", (int) static_cast<select::Select *>(t.entity)->size());
    if (t.kind == NUMBER) {
      auto *e = static_cast<number::Number *>(t.entity);
      at += (size_t) snprintf(to + at, size - at, ",\"min\":"); at += jsonNumber(to + at, size - at, e->traits.get_min_value()); at += (size_t) snprintf(to + at, size - at, ",\"max\":"); at += jsonNumber(to + at, size - at, e->traits.get_max_value());
      at += (size_t) snprintf(to + at, size - at, ",\"step\":"); at += jsonNumber(to + at, size - at, e->traits.get_step());
    }
    if (t.kind == NUMBER || t.kind == SENSOR) { at += (size_t) snprintf(to + at, size - at, ",\"unit\":"); at += jsonText(to + at, size - at, t.entity->get_unit_of_measurement_ref().c_str()); }
    if (t.kind == TEXT) at += (size_t) snprintf(to + at, size - at, ",\"max\":%d", static_cast<text::Text *>(t.entity)->traits.get_max_length());
    if (t.kind == LIGHT) at += (size_t) snprintf(to + at, size - at, ",\"brightness\":%d", (int) (static_cast<light::LightState *>(t.entity)->remote_values.get_brightness() * 100 + .5f));
    const EntityCategory group = t.entity->get_entity_category();
    at += (size_t) snprintf(to + at, size - at, ",\"group\":\"%s\"", group == ENTITY_CATEGORY_CONFIG ? "config" : group == ENTITY_CATEGORY_DIAGNOSTIC ? "diagnostic" : ""); return at;
  }
  int options(int i) override { return all[i].kind == SELECT ? (int) static_cast<select::Select *>(all[i].entity)->size() : 0; }
  const char *option(int i, int k) override { return static_cast<select::Select *>(all[i].entity)->option_at((size_t) k); }
  /** As Home Assistant changes it: through the entity's own call, so that the value is checked, kept and told to whoever listens. */
  const char *set(int i, const char *text, char *now, size_t size) override {
    const Thing &t = all[i]; float v;
    switch (t.kind) {
      case SELECT: { auto *e = static_cast<select::Select *>(t.entity); const auto at = e->index_of(text); if (!at.has_value()) return "bad value"; e->make_call().set_index(*at).perform(); break; }
      case NUMBER: { auto *e = static_cast<number::Number *>(t.entity); if (!usbNumber(text, e->traits.get_min_value(), e->traits.get_max_value(), v)) return "bad value"; e->make_call().set_value(v).perform(); break; }
      case SWITCH: { const int on = usbSwitch(text); if (on < 0) return "bad value"; auto *e = static_cast<switch_::Switch *>(t.entity); if (on) e->turn_on(); else e->turn_off(); break; }
      case TEXT: { auto *e = static_cast<text::Text *>(t.entity); if ((int) strlen(text) > e->traits.get_max_length()) return "bad value"; e->make_call().set_value(std::string(text)).perform(); break; }
      case LIGHT: {
        auto *e = static_cast<light::LightState *>(t.entity); const int on = usbSwitch(text);
        if (on >= 0) e->make_call().set_state(on).perform(); else if (usbNumber(text, 1, 100, v)) e->make_call().set_state(true).set_brightness(v / 100).perform(); else return "bad value";
        break;
      }
      default: return "read only";
    }
    value(t, now, size); return nullptr;
  }
  const char *press(int i) override { if (all[i].kind != BUTTON) return "read only"; static_cast<button::Button *>(all[i].entity)->press(); return nullptr; }
  int notes() override { return portal_notes().count() + (portal_notes().missed() > 0); }
  size_t note(int k, char *to, size_t size) override {
    if (k >= portal_notes().count()) return (size_t) snprintf(to, size, "\"at\":%u,\"times\":%d,\"note\":\"later ones that found no room\"", (unsigned) (millis() / 1000), portal_notes().missed());
    const auto &n = portal_notes().note(k); int len = snprintf(to, size, "\"at\":%u,\"times\":%u,\"note\":", (unsigned) n.at, (unsigned) n.times); len += (int) jsonText(to + len, size - (size_t) len, n.text); return (size_t) len; }
  size_t hello(char *to, size_t size) override {
    size_t at = (size_t) snprintf(to, size, "\"name\":"); at += jsonText(to + at, size - at, App.get_name().c_str()); at += (size_t) snprintf(to + at, size - at, ",\"version\":\"" ESPHOME_PROJECT_VERSION "\",\"board\":\"" ARTPANEL_BOARD "\"");
    // Its address in the home's network, so that the setup site can open the panel's own pages (empty while it has none).
    std::string ip; if (network::is_connected()) for (const auto &a : network::get_ip_addresses()) if (a.is_ip4() && a.is_set()) { char b[48]; ip = a.str_to(b); break; }
    at += (size_t) snprintf(to + at, size - at, ",\"address\":"); at += jsonText(to + at, size - at, ip.c_str());
    // Whether it is on Wi-Fi, and its own network: "open", "opens when Wi-Fi is lost" or "off by the keys" (for the setup site's status).
    at += (size_t) snprintf(to + at, size - at, ",\"wifi\":%s", network::is_connected() ? "true" : "false");
    if (self) { at += (size_t) snprintf(to + at, size - at, ",\"own_network\":"); at += jsonText(to + at, size - at, self->hotspot_now()); }
    return at;
  }
  size_t room() override { const int free = tap.port ? tap.port->availableForWrite() : 0; return free > 0 ? (size_t) free : 0; }
  void write(const char *bytes, size_t len) override { if (tap.port) tap.port->write((const uint8_t *) bytes, len); }
} entities;
}

#ifdef USE_ESP32
bool read_improv(uint8_t &byte) {
  tap.pump();
  if (!tap.n) return false;
  byte = tap.kept[tap.first];
  tap.first = (tap.first + 1) % sizeof tap.kept;
  --tap.n;
  return true;
}
#endif
/** From here on the lines of the protocol are taken out of what the port receives. Once, when the logger has its port. */
void ArtPanel::listen_to_cable() {
  self = this;
#ifndef USE_ESP32
  Stream *&port = logger::global_logger->*reach(Console()); if (!port || port == &tap) return;
  tap.port = port; port = &tap;
#endif
}
/** Reads what arrived and answers. Called for every pass of the loop. */
void ArtPanel::answer_cable() { if (!tap.port) return; tap.pump(); lines.work(entities); }
/** Whether somebody set the Wi-Fi up over the cable within the last `ms`. */
bool ArtPanel::improv_lately(uint32_t ms) const { return improvAt && millis() - improvAt < ms; }
} }
