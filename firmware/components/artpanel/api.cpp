// The local API (docs/openapi.json, served at /api/openapi.json): push a picture or the address of one, set the picture for when nothing
// plays, choose the player, set the brightness, read the state and the picture on the LEDs. Like ESPHome's own page it has no password:
// whoever is on the home's network may use it, and the switch "Local API" turns it off.
//
// The web server answers in the network's own context, which may interrupt the firmware's loop at any moment. So the handlers here only
// copy what arrived into a slot of their own and answer; the loop takes it from there (answer_api), and nothing is shared while both work.
#include "artpanel.h"
#include "fetch.h"
#include "spotify_link.h"
#include "openapi.h"
#include "usb.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include <Arduino.h>

namespace esphome {
namespace artpanel {

namespace {
/** The largest picture that can be sent whole, and how much memory has to stay free beside it for decoding it. */
constexpr size_t MOST = 96 * 1024, BESIDE = 60 * 1024;

/** One thing asked, for the loop. Owned by the handlers while `ready` is false, by the loop while it is true. */
struct Ask {
  volatile bool ready = false; char what = 0; char text[800] = "", text2[300] = "", text3[40] = ""; uint8_t has = 0; ArtPanel::Target target = ArtPanel::PUSHED; uint32_t seconds = 0; int number = -1;
};
Ask ask;
/** A picture that arrives in the body of a request. 0: free, 1: arriving, 2: complete (the loop's), 3: refused. */
volatile uint8_t upload = 0; uint8_t *file = nullptr; size_t size = 0, room = 0; bool whole = false; volatile uint32_t pieceAt = 0; ArtPanel::Target fileTarget = ArtPanel::PUSHED; uint32_t fileSeconds = 0;
/** The state as JSON, written by the loop once a second into one of two buffers while the other one may be read. */
std::string states[2]; volatile int stateNow = 0;
bool enabled = true;

const char PAGE[] =
    "<!DOCTYPE html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\"><title>" PROJECT_TITLE ": a picture</title>"
    "<style>body{font:17px system-ui,sans-serif;margin:2em auto;max-width:26em;padding:0 1em;background:#111;color:#eee}input,select,button{font:inherit;margin:.3em 0}"
    "img{image-rendering:pixelated;width:256px;height:256px;background:#000;display:block;margin:1em 0}</style>"
    "<h1>" PROJECT_TITLE "</h1><img id=f src=/api/frame.bmp alt=\"what the LEDs show\">"
    "<p><select id=t><option value=now>Show it now</option><option value=idle>Keep it for when nothing plays</option></select></p>"
    "<p><input type=file id=p accept=\"image/jpeg,image/png,image/gif\"> <button onclick=send()>Send</button></p>"
    "<p><input id=u placeholder=\"or the address of a picture\" size=30> <button onclick=go()>Show</button></p><p id=s></p>"
    "<p><a href=/>All settings</a> &middot; <a href=/api/openapi.json>The API</a></p>"
    "<script>const s=document.getElementById('s'),t=()=>document.getElementById('t').value;"
    "function done(r){r.json().then(j=>{s.textContent=j.message||JSON.stringify(j)}).catch(()=>{s.textContent=r.status});setTimeout(()=>{document.getElementById('f').src='/api/frame.bmp?'+Date.now()},2500)}"
    "function send(){const f=document.getElementById('p').files[0];if(!f)return;s.textContent='Sending';fetch('/api/image?target='+t(),{method:'POST',body:f}).then(done)}"
    "function go(){const u=document.getElementById('u').value;fetch('/api/url?target='+t()+'&url='+encodeURIComponent(u),{method:'POST'}).then(done)}"
    "setInterval(()=>{document.getElementById('f').src='/api/frame.bmp?'+Date.now()},5000)</script></html>";

/** The panel's own page for Spotify: the client ID, the redirect address, the source, signing in and forgetting it. Everything it shows
 *  comes from /api/state; nothing secret is ever in it. */
const char SPOTIFY_PAGE[] =
    "<!DOCTYPE html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\"><title>" PROJECT_TITLE ": Spotify</title>"
    "<style>body{font:16px/1.45 system-ui,sans-serif;margin:0 auto;max-width:34em;padding:1em 1.2em 3em;background:#0e0f13;color:#e8e8ec}"
    "h1{font-size:1.5em;margin:.4em 0}h2{font-size:1.05em;margin:1.6em 0 .4em;color:#9fe3b8}input,select,button{font:inherit;padding:.45em .6em;border-radius:.45em;border:1px solid #3a3d48;background:#181a21;color:inherit}"
    "input{width:100%;box-sizing:border-box}button{background:#1db45a;border-color:#1db45a;color:#06140b;font-weight:600;cursor:pointer;margin:.3em .3em .3em 0}button.quiet{background:none;color:#e8e8ec;border-color:#3a3d48}"
    "code{background:#181a21;padding:.1em .35em;border-radius:.3em;word-break:break-all}.status{padding:.7em .9em;border-radius:.6em;background:#181a21;border-left:4px solid #1db45a}small,.note{color:#9a9ca8}a{color:#9fe3b8}</style>"
    "<h1>" PROJECT_TITLE " and Spotify</h1><p class=status id=st>Asking the panel...</p>"
    "<h2>1. Your Spotify app</h2><p class=note>In Spotify's developer dashboard (developer.spotify.com/dashboard), make an app with the Web API, and add this redirect URI to it exactly:</p>"
    "<p><code id=ru></code></p><label>Redirect URI the panel uses (leave empty for the computer's own address, 127.0.0.1)<input id=redirect placeholder=\"https://.../callback/\"></label>"
    "<label>Client ID of the app<input id=client placeholder=\"32 letters and digits\" autocomplete=off></label>"
    "<label>Show covers from<select id=source><option>Home Assistant</option><option>Spotify</option><option value=both>both: Spotify when it plays</option></select></label>"
    "<p><button onclick=save()>Save</button></p>"
    "<h2>2. Sign in</h2><p><button onclick=signin()>Sign in with Spotify</button> <button class=quiet onclick=forget()>Forget Spotify</button></p>"
    "<p class=note id=back>After you allow it, Spotify sends you back here by itself.</p>"
    "<div id=paste><p class=note>Did the browser not come back here by itself? With the address 127.0.0.1 it shows an error page instead, and some browsers stop at the site's callback page: copy the whole address from the address bar there and paste it here.</p>"
    "<input id=pasted placeholder=\"http://127.0.0.1:43117/callback?code=...\"><p><button onclick=answer()>Send it to the panel</button></p></div>"
    "<p><a href=/>All settings</a> &middot; <a href=/image>Send a picture</a> &middot; <a href=/api/openapi.json>The API</a></p>"
    "<script>const $=i=>document.getElementById(i);let first=1;"
    "async function state(){const s=await (await fetch('/api/state')).json();const p=s.spotify||{};$('st').textContent='Spotify: '+p.status+(p.signed_in?' (signed in)':'')+'. Showing covers from '+s.source+'.';"
    "$('ru').textContent=p.redirect;"
    "if(first){first=0;$('client').value=p.client||'';$('redirect').value=p.redirect.startsWith('http://127.0.0.1')?'':p.redirect;$('source').value=p.source_setting||'Home Assistant'}return s}"
    "async function post(u){const r=await fetch(u,{method:'POST'});let j={};try{j=await r.json()}catch(e){}if(!r.ok)$('st').textContent=j.message||('Error '+r.status);return r.ok}"
    "async function save(){first=1;await post('/api/spotify?client='+encodeURIComponent($('client').value.trim())+'&redirect='+encodeURIComponent($('redirect').value.trim())+'&source='+encodeURIComponent($('source').value));setTimeout(state,1500)}"
    "async function signin(){if(!await post('/api/spotify/login?host='+encodeURIComponent(location.host)))return;for(let i=0;i<10;i++){await new Promise(r=>setTimeout(r,800));const s=await state();if(s.spotify&&s.spotify.sign_in){location.href=s.spotify.sign_in;return}}}"
    "async function answer(){await post('/api/spotify/answer?url='+encodeURIComponent($('pasted').value.trim()));setTimeout(state,3000)}"
    "async function forget(){if(confirm('Forget the sign-in to Spotify?')){await post('/api/spotify/forget');setTimeout(state,1500)}}"
    "state();setInterval(state,4000)</script></html>";

const char SIGNING_IN[] =
    "<!DOCTYPE html><html lang=en><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\"><meta http-equiv=refresh content=\"3;url=/spotify\">"
    "<title>" PROJECT_TITLE ": signing in</title><body style=\"font:17px system-ui,sans-serif;background:#0e0f13;color:#e8e8ec;padding:2em\"><p>The panel is signing in to Spotify. This page goes on by itself.</p></body></html>";

void reply(AsyncWebServerRequest *request, int code, const char *message) {
  char text[200], quoted[160]; jsonText(quoted, sizeof quoted, message); snprintf(text, sizeof text, "{\"ok\":%s,\"message\":%s}", code < 300 ? "true" : "false", quoted);
  request->send(code, "application/json", text);
}
const char *param(AsyncWebServerRequest *request, const char *name) {
  const AsyncWebParameter *p = request->getParam(name); if (!p) p = request->getParam(name, true); return p ? p->value().c_str() : nullptr;
}
ArtPanel::Target targetOf(AsyncWebServerRequest *request) { const char *t = param(request, "target"); return t && !strcmp(t, "idle") ? ArtPanel::IDLE : ArtPanel::PUSHED; }
uint32_t secondsOf(AsyncWebServerRequest *request) { const char *t = param(request, "seconds"); return t ? (uint32_t) strtoul(t, nullptr, 10) : (uint32_t) -1; }

/** Takes a piece of a picture; the first piece decides whether there is room for it. `bound`: how long the picture is at most (the body; for a
 *  form, the whole form). `last`: the last piece of a file in a form, whose length is only known then. */
void take(AsyncWebServerRequest *request, const uint8_t *data, size_t len, size_t index, size_t bound, bool last) {
  if (index == 0) {
    if (upload != 0) { request->_tempObject = (void *) 1; return; }  // busy with another one: refused in handleRequest
    pieceAt = millis();
    if (!bound || bound > MOST || (size_t) rp2040.getFreeHeap() < bound + BESIDE || !(file = (uint8_t *) malloc(bound))) { upload = 3; room = bound; return; }
    upload = 1; size = 0; room = bound; whole = false; fileTarget = targetOf(request); fileSeconds = secondsOf(request);
  }
  if (upload != 1 || request->_tempObject) return;
  if (size + len > room) len = room - size;
  memcpy(file + size, data, len); size += len; pieceAt = millis();
  if (last || size == room) whole = true;
}

class Api : public AsyncWebHandler {
 public:
  bool canHandle(AsyncWebServerRequest *request) const override { const String &u = request->url(); return u.startsWith("/api/") || u == "/image" || u == "/spotify" || u == "/spotify/callback"; }
  bool isRequestHandlerTrivial() const override { return false; }
  void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) override { if (enabled && request->url() == "/api/image") take(request, data, len, index, total, false); }
  void handleUpload(AsyncWebServerRequest *request, const String &, size_t index, uint8_t *data, size_t len, bool last) override { if (enabled && request->url() == "/api/image") take(request, data, len, index, request->contentLength(), last); }
  void handleRequest(AsyncWebServerRequest *request) override {
    const String &url = request->url(); const bool post = request->method() == HTTP_POST;
    if (!enabled) return reply(request, 403, "The local API is turned off (switch Local API)");
    if (url == "/image") return request->send(200, "text/html", PAGE);
    if (url == "/api/openapi.json") return request->send(200, "application/json", OPENAPI);
    if (url == "/api/state") { const std::string &s = states[stateNow]; return request->send(200, "application/json", s.c_str()); }
    if (url == "/api/frame.bmp") return frame(request);
    if (url == "/spotify") return request->send(200, "text/html", SPOTIFY_PAGE);
    if (url == "/spotify/callback") {  // where Spotify, or the site's callback page, sends the browser back to
      if (ask.ready) return reply(request, 503, "Busy: go back and try again in a moment");
      std::string q = "?"; for (const char *name : {"code", "state", "error"}) { const char *v = param(request, name); if (v) { if (q.size() > 1) q += '&'; q += name; q += '='; q += urlEncode(v); } }
      snprintf(ask.text, sizeof ask.text, "%s", q.c_str()); ask.what = 'C'; ask.ready = true;
      AsyncWebServerResponse *r = request->beginResponse(200, "text/html", SIGNING_IN); r->addHeader("Cache-Control", "no-store"); r->addHeader("Referrer-Policy", "no-referrer"); return request->send(r);
    }
    if (!post) return reply(request, 405, "Use POST");
    if (url == "/api/image") {
      if (request->_tempObject) { request->_tempObject = nullptr; return reply(request, 503, "Busy with another picture: try again in a moment"); }
      if (upload == 3) { upload = 0; char why[120]; snprintf(why, sizeof why, room > MOST ? "Too large: at most %u KB" : room ? "Too little memory free for a picture of %u KB now" : "No picture in the body", (unsigned) (room > MOST ? MOST / 1024 : (room + 1023) / 1024)); return reply(request, room > MOST ? 413 : 503, why); }
      if (upload != 1 || !whole || !size) { if (upload == 1) { free(file); file = nullptr; upload = 0; } return reply(request, 400, "The picture did not arrive whole"); }
      upload = 2; return reply(request, 202, "Taken: it shows in a moment");
    }
    if (ask.ready) return reply(request, 503, "Busy: try again in a moment");
    ask.number = -1; ask.text[0] = 0; ask.target = targetOf(request); ask.seconds = secondsOf(request);
    if (url == "/api/url") { const char *u = param(request, "url"); if (!u || strncmp(u, "http", 4)) return reply(request, 400, "Give url=http://... or https://..."); snprintf(ask.text, sizeof ask.text, "%s", u); ask.what = 'u'; }
    else if (url == "/api/clear") ask.what = 'c';
    else if (url == "/api/brightness") { const char *v = param(request, "value"); if (!v) return reply(request, 400, "Give value=0..100"); ask.number = atoi(v); if (ask.number < 0 || ask.number > 100) return reply(request, 400, "Give value=0..100"); ask.what = 'b'; }
    else if (url == "/api/player") { const char *e = param(request, "entity"); if (!e) return reply(request, 400, "Give entity=media_player.something, or an empty one for none"); snprintf(ask.text, sizeof ask.text, "%s", e); ask.what = 'p'; }
    else if (url == "/api/spotify") {
      ask.has = 0; const char *c = param(request, "client"), *r = param(request, "redirect"), *s = param(request, "source");
      if (c) { ask.has |= 1; snprintf(ask.text, sizeof ask.text, "%s", c); if (*c && !spotifyClientLooksRight(c)) return reply(request, 400, "A client ID is 32 letters and digits, from the app in Spotify's dashboard"); }
      if (r) { ask.has |= 2; snprintf(ask.text2, sizeof ask.text2, "%s", r); if (*r && strncmp(r, "https://", 8) && strncmp(r, "http://127.0.0.1:", 17) && strncmp(r, "http://[::1]:", 13)) return reply(request, 400, "Spotify takes only https:// addresses, or http://127.0.0.1:<port>/..."); }
      if (s) { ask.has |= 4; snprintf(ask.text3, sizeof ask.text3, "%s", s); if (strcmp(s, "Home Assistant") && strcmp(s, "Spotify") && strcmp(s, "both")) return reply(request, 400, "source is Home Assistant, Spotify or both"); }
      ask.what = 'S';
    }
    else if (url == "/api/spotify/login") {
      const char *h = param(request, "host"); std::string host = h ? h : request->host().c_str();
      if (host.empty() || host.size() > 80 || host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-:[]") != std::string::npos) return reply(request, 400, "Give host=<the panel's address as the browser reached it>");
      snprintf(ask.text, sizeof ask.text, "%s", host.c_str()); ask.what = 'L';
    }
    else if (url == "/api/spotify/answer") { const char *u = param(request, "url"); if (!u) return reply(request, 400, "Give url=<the whole address Spotify sent the browser to>"); snprintf(ask.text, sizeof ask.text, "%s", u); ask.what = 'C'; }
    else if (url == "/api/spotify/forget") ask.what = 'F';
    else return reply(request, 404, "No such thing: see /api/openapi.json");
    ask.ready = true; reply(request, 202, "Taken");
  }

 private:
  /** The LEDs as a BMP of 32x32, bottom row first as BMP wants it. */
  static void frame(AsyncWebServerRequest *request);
};

}  // namespace

static ArtPanel *panel;
void Api::frame(AsyncWebServerRequest *request) {
  static uint8_t bmp[54 + BYTES]; const uint8_t *rgb = panel->shown(); const uint32_t all = sizeof bmp;
  static const uint8_t HEAD[54] = {'B', 'M', 0, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, W, 0, 0, 0, H, 0, 0, 0, 1, 0, 24, 0};
  memcpy(bmp, HEAD, 54); memcpy(bmp + 2, &all, 4); const uint32_t data = BYTES; memcpy(bmp + 34, &data, 4);
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const uint8_t *p = rgb + ((H - 1 - y) * W + x) * 3; uint8_t *q = bmp + 54 + (y * W + x) * 3; q[0] = p[2]; q[1] = p[1]; q[2] = p[0]; }
  AsyncWebServerResponse *r = request->beginResponse(200, "image/bmp", bmp, sizeof bmp); r->addHeader("Cache-Control", "no-store"); request->send(r);
}

void ArtPanel::open_api() { panel = this; static Api api; web_server_base::global_web_server_base->add_handler_without_auth(&api); }

/** What the handlers took, done here in the loop. */
void ArtPanel::answer_api() {
  enabled = kept("local-api") > 0;
  static uint32_t wrote = 0; if (!wrote || millis() - wrote > 1000) { wrote = millis() | 1; const int other = 1 - stateNow; states[other] = state_json(); stateNow = other; }
  // A sender that went away in the middle of a picture leaves it unfinished: after 15 s without a piece it is let go.
  if (upload == 1 && pieceAt && millis() - pieceAt > 15000) { uint8_t *gone = nullptr; noInterrupts(); if (upload == 1) { gone = file; file = nullptr; upload = 0; } interrupts(); free(gone); }
  if (upload == 3 && pieceAt && millis() - pieceAt > 15000) upload = 0;
  if (upload == 2) {
    if (fileTarget == PUSHED) pushedUntil_ = fileSeconds == (uint32_t) -1 ? (millis() + (uint32_t) kept("pushed-for") * 1000) | 1 : fileSeconds ? (millis() + fileSeconds * 1000) | 1 : 0;
    fetch_->take(file, (int) size, fileTarget); free(file); file = nullptr; upload = 0;
  }
  if (!ask.ready) return;
  switch (ask.what) {
    case 'u': show_address(ask.text, ask.target == IDLE, ask.seconds == (uint32_t) -1 ? (uint32_t) kept("pushed-for") : ask.seconds); break;
    case 'c': if (ask.target == IDLE) forget_idle(); else { pushed_ = false; pushedUntil_ = 0; if (haveCover_) pendingCover_ = !cover(coverRgb_); decideAt_ = 0; } break;
    case 'b': wantedBrightness_ = ask.number; break;
    case 'p': player(ask.text); playerAsked_ = true; break;
    case 'S':
      if (ask.has & 1) keep("spotify-client", std::string(ask.text));
      if (ask.has & 2) keep("spotify-redirect", std::string(ask.text2));
      if (ask.has & 4) source(ask.text3);
      spotifyAsked_ = true; break;
    case 'L': spotify_->sign_in(ask.text); break;
    case 'C': spotify_->answer(ask.text); break;
    case 'F': spotify_forget(); break;
    default: break;
  }
  ask.ready = false;
}

}  // namespace artpanel
}  // namespace esphome
