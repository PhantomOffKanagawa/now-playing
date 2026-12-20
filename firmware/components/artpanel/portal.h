// What a phone meets on the panel's own network: the answers to its questions for names, and which page it gets for which address.
// Nothing of Arduino or ESPHome is included, so that a computer can compile and test it (test/core.cpp); portal.cpp is the other half.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#ifndef PROJECT_TITLE
#define PROJECT_TITLE "Now Playing"  // __init__.py defines both from the YAML
#define PROJECT_HOTSPOT "Now Playing"
#endif
namespace esphome { namespace artpanel {

/** The panel's address on its own network. Not one of the addresses that are set aside for networks at home (192.168..., 10...), although
 *  the chip's software would take 192.168.4.1: an Android phone, Samsung's among them, that is told that the site it tests the network with
 *  is at such an address decides "this network has no internet" and never fetches the test page, so it never learns that there is a page
 *  to open. Seen in the notes of a Samsung with Android 17 in December 2026: it asked for the names, got 192.168.4.1, and fetched nothing
 *  from them. 4.3.2.1 is what other makers of such pages use for the same reason. Nothing on the panel's network reaches the internet, so
 *  it does not matter whose address that is out there. */
#define PORTAL_ADDRESS "4.3.2.1"
static const uint8_t PORTAL_IP[4] = {4, 3, 2, 1};

/** The answer to one question for a name (DNS), into `out`; returns its length, or 0 for no answer. Every name is at `ip` (four bytes, as they
 *  go over the network), so that the test a phone makes after joining ends at the panel and the phone opens the panel's page by itself.
 *  The server that comes with the chip's software answers three kinds of question with an error, after which a phone may decide that the
 *  network has no names at all and never make its test: a question with the addition for larger answers (EDNS, which Android sends) got
 *  "wrong format", and a question for an address of the newer kind (AAAA) or for how to reach a site (HTTPS) got "no such name", which says
 *  that the name has no address of any kind. Here the first is answered like every other, with an addition of its own, and the others get
 *  "no error" and no record: the name exists, it has no such address. */
inline int dnsReply(const uint8_t *in, int length, uint8_t *out, int room, const uint8_t *ip) {
  enum { HEAD = 12, FORMAT = 1, NOT_DONE = 4, A = 1, ANY = 255, IN = 1, OPT = 41 };
  if (length < HEAD || room < HEAD || (in[2] & 0x80)) return 0;
  const auto head = [&](int code, int questions, int answers, int more) {
    out[0] = in[0]; out[1] = in[1]; out[2] = (uint8_t) (0x84 | (in[2] & 0x79)); out[3] = (uint8_t) (0x80 | code);
    const int counts[] = {questions, answers, 0, more}; for (int i = 0; i < 4; i++) { out[4 + i * 2] = 0; out[5 + i * 2] = (uint8_t) counts[i]; }
    return (int) HEAD;
  };
  if (in[2] & 0x78) return head(NOT_DONE, 0, 0, 0);
  if (in[4] != 0 || in[5] != 1) return head(FORMAT, 0, 0, 0);
  int at = HEAD; while (at < length && in[at] != 0) { at += in[at] + 1; }
  if (at + 5 > length) return head(FORMAT, 0, 0, 0);
  const int kind = in[at + 1] << 8 | in[at + 2], group = in[at + 3] << 8 | in[at + 4], asked = at + 5 - HEAD;
  const bool here = (kind == A || kind == ANY) && (group == IN || group == ANY), larger = (in[10] | in[11]) != 0;
  if (HEAD + asked + (here ? 16 : 0) + (larger ? 11 : 0) > room) return 0;
  int n = head(0, 1, here, larger); memcpy(out + n, in + HEAD, (size_t) asked); n += asked;
  if (here) { static const uint8_t RECORD[] = {0xC0, HEAD, 0, A, 0, IN, 0, 0, 0, 60, 0, 4}; memcpy(out + n, RECORD, sizeof RECORD); n += sizeof RECORD; memcpy(out + n, ip, 4); n += 4; }
  if (larger) { static const uint8_t ADDITION[] = {0, 0, OPT, 2, 0, 0, 0, 0, 0, 0, 0}; memcpy(out + n, ADDITION, sizeof ADDITION); n += sizeof ADDITION; }
  return n;
}

/** What a question for a name was, for a person: `A+ connectivitycheck.gstatic.com =here`. The kind as a word or a number, + when it came
 *  with the addition for larger answers, and what `reply` (the answer of dnsReply, `size` bytes, 0 for none) said: here (the panel's
 *  address), none (the name has no such address) or the number of the error. */
inline void dnsNote(const uint8_t *in, int length, const uint8_t *reply, int size, char *to, size_t room) {
  char name[48]; int n = 0, at = 12;
  while (at < length && in[at] != 0) { const int len = in[at]; if (at + 1 + len > length) break; if (n && n < (int) sizeof name - 1) name[n++] = '.'; for (int i = 0; i < len && n < (int) sizeof name - 1; i++) { const char c = (char) in[at + 1 + i]; name[n++] = c > 32 && c < 127 && c != '"' && c != '\\' ? c : '?'; } at += len + 1; }
  name[n] = 0; const int kind = at + 2 < length ? in[at + 1] << 8 | in[at + 2] : 0; char word[8]; snprintf(word, sizeof word, kind == 1 ? "A" : kind == 28 ? "AAAA" : kind == 65 ? "HTTPS" : "%d", kind);
  char said[8]; if (size < 12) strcpy(said, "silence"); else if (reply[3] & 15) snprintf(said, sizeof said, "error%d", reply[3] & 15); else strcpy(said, reply[7] ? "here" : "none");
  snprintf(to, room, "%s%s %s =%s", word, length > 11 && (in[10] | in[11]) ? "+" : "", name, said);
}

/** What happened on the panel's own network, written down for whoever asks over the cable (`portal` in native/USB.md): the names a phone
 *  asked for, the pages it fetched, the addresses that were given out. It is there to find out why a phone does not open the panel's page
 *  by itself. Each note is a short text; one that repeats is counted instead of written again. What matters is how it began, so when the
 *  notes are full, new ones are only counted (`missed`), and whoever writes them begins anew when the first device joins an empty network.
 *  Nothing secret is in them: no password ever reaches the places that write here. They are gone at a restart. */
class PortalNotes {
 public:
  static constexpr int MOST = 32, TEXT = 71;
  struct Note { uint32_t at; uint16_t times; char text[TEXT + 1]; };
  /** `seconds`: since the start. What does not fit in a note is cut. */
  void add(uint32_t seconds, const char *text) {
    char cut[TEXT + 1]; snprintf(cut, sizeof cut, "%s", text);
    for (int i = 0; i < count_; i++) { Note &n = all_[i]; if (!strcmp(n.text, cut)) { if (n.times < 65535) n.times++; return; } }
    if (count_ == MOST) { if (missed_ < 65535) missed_++; return; }
    Note &n = all_[count_++]; n.at = seconds; n.times = 1; memcpy(n.text, cut, sizeof cut);
  }
  int count() const { return count_; }
  /** Note k, the oldest first. */
  const Note &note(int k) const { return all_[k]; }
  /** How many notes found no room. */
  int missed() const { return missed_; }
  void clear() { count_ = missed_ = 0; }

 private:
  Note all_[MOST]{}; int count_ = 0, missed_ = 0;
};

/** What became of the tries to join the home's Wi-Fi, in words for whoever entered it, without its name. `seen` is everything the chip's
 *  driver said while it tried, laid over each other: JOIN_NOT_FOUND, JOIN_REFUSED and JOIN_FAILED for how a try ended, JOIN_HEARD when the
 *  router answered the first greeting, JOIN_LET_IN when it let the panel in, JOIN_KEYED when the password was proven to both. The furthest any
 *  try got decides: between two tries the chip often finds nothing at all, and that says nothing. A router that lets the panel in and then
 *  finds no common key has another password (measured: the chip waits for the router's answer to its proof until the wait runs out); one that
 *  refuses before wants something this chip cannot do (it speaks WPA2 with AES on 2.4 GHz) or lets no new device in. */
enum : uint32_t { JOIN_FAILED = 1 << 2, JOIN_NOT_FOUND = 1 << 3, JOIN_REFUSED = 1 << 4, JOIN_HEARD = 1 << 9, JOIN_LET_IN = 1 << 10, JOIN_KEYED = 1 << 11 };
inline const char *joinSays(uint32_t seen, bool joined) {
  if (joined) return "The panel is on your Wi-Fi.";
  if (seen & JOIN_KEYED) return "Your Wi-Fi took the password and gave the panel no address.";
  if (seen & JOIN_LET_IN) return "Your Wi-Fi was found, and the password was not accepted.";
  if (seen & JOIN_REFUSED) return "Your Wi-Fi was found and refused the panel: maybe WPA3 only.";
  if (seen & JOIN_HEARD) return "Your Wi-Fi was found and did not let the panel in.";
  if (seen & JOIN_NOT_FOUND) return "Your Wi-Fi was not found: out of reach, off, or on 5 GHz only.";
  if (seen & JOIN_FAILED) return "Your Wi-Fi did not answer.";
  return "";
}

/** The panel's notes (portal.cpp). */
PortalNotes &portal_notes();

/** Who answers a request to the panel's web server. */
enum class PortalTo {
  /** ESPHome: its page of settings and what that page asks for, or its page for the Wi-Fi with what that page asks for. */
  ESPHOME,
  /** The page with the two ways on: to the Wi-Fi and to the settings. */
  CHOICE,
  /** ESPHome's page of settings, at an address of its own. */
  SETTINGS,
  /** Nobody: not from this network. */
  REFUSED,
  /** Nobody: the answer is "look at the panel's own address". */
  ELSEWHERE
};

/** The address at which ESPHome's page for the Wi-Fi is, while the panel's own network is open. ESPHome gives that page for every address
 *  that nothing else takes, so this is only a name for the link. */
static const char *const PORTAL_WIFI = "/wifi";
/** The address at which the settings are, on every network. On the home's Wi-Fi they are at "/" as well. */
static const char *const PORTAL_SETTINGS = "/settings";

/** Which of them it is. `open`: the panel's own network is open and ESPHome's page for the Wi-Fi is being served. `near`: the request
 *  comes from the panel's own network, whose password only the LEDs show, so from somebody who stands in front of the panel. `settings`:
 *  ESPHome's page of settings would take this address. `guarded`: it presses a button under configuration (restart, erase everything).
 *  `own`: the request names the panel's own address as the computer it wants, or none.
 *
 *  - Such a button is pressed only from the panel's own network: on the home's Wi-Fi the page has no password, and everybody there could
 *    erase the panel otherwise.
 *  - While the panel's own network is open, a request for another computer (every name leads to the panel) is sent on to the panel's own
 *    address, whatever it asks for: that is the answer every phone and computer takes for "this network wants you to open a page first".
 *  - There, "/" and every address that belongs to nobody get the page with the choice: what a phone then opens, and what somebody gets
 *    who types the panel's address. */
inline PortalTo portalRoute(const char *url, bool get, bool open, bool near, bool settings, bool guarded, bool own = true) {
  if (guarded && !near) return PortalTo::REFUSED;
  if (!get) return PortalTo::ESPHOME;
  if (!strcmp(url, PORTAL_SETTINGS)) return PortalTo::SETTINGS;
  if (!open) return PortalTo::ESPHOME;
  if (!own) return PortalTo::ELSEWHERE;
  if (!strcmp(url, "/")) return PortalTo::CHOICE;
  if (settings || !strcmp(url, PORTAL_WIFI) || !strcmp(url, "/config.json") || !strcmp(url, "/wifisave")) return PortalTo::ESPHOME;
  return PortalTo::CHOICE;
}

/** ESPHome's page of settings asks for everything beside the address it was fetched from: at /settings it asks for /settings/events and sends
 *  a change to /settings/switch/Pause/turn_on. What such an address is without that beginning, or null when it is not one of them. */
inline const char *portalBeside(const char *url) { const size_t n = strlen(PORTAL_SETTINGS); return strncmp(url, PORTAL_SETTINGS, n) || url[n] != '/' ? nullptr : url[n + 1] ? url + n : PORTAL_SETTINGS; }

/** The page with the choice, in two halves: between them goes what became of the last try to join the home's Wi-Fi (joinSays), when there was
 *  one. It says no password and no name of a network. */
static const char PORTAL_CHOICE[] =
    "<!DOCTYPE html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\"><title>" PROJECT_TITLE "</title>"
    "<style>body{font:18px system-ui,sans-serif;margin:2em auto;max-width:22em;padding:0 1em;background:#111;color:#eee}h1{font-size:1.6em}"
    "a{display:block;margin:1em 0;padding:1em;border-radius:.6em;background:#2a2a2a;color:#fff;text-decoration:none;font-weight:600}"
    "small{display:block;font-weight:400;opacity:.8;margin-top:.3em}</style>"
    "<h1>" PROJECT_TITLE "</h1><p>This panel is not on Wi-Fi. ";
static const char PORTAL_CHOICE_END[] =
    "</p>"
    "<a href=/wifi>Connect it to your Wi-Fi<small>For Home Assistant, what is playing and the time of day.</small></a>"
    "<a href=/settings>Change its settings<small>It works without Wi-Fi too. This page is at http://" PORTAL_ADDRESS " while you are on the network " PROJECT_HOTSPOT ".</small></a></html>";

}}
