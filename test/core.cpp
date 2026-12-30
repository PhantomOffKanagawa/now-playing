// What the firmware decides without its hardware, compiled for this computer (test/core.test.mjs): the player's attributes, cover addresses,
// HTTP answers, the sliding window, the decoders on real files, the shrink to 32x32, what the screen shows when, the settings, night, and the
// panel's two cores handing over pictures and keys. Each check is a word on the command line; it prints what failed and exits with 1.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "decode.h"
#include "snapshot.h"
#include "panel_jpeg.h"
#include "media.h"
#include "board.h"
#include "panel.h"
#include "spotify.h"
#include "stream.h"

using namespace esphome::artpanel;
namespace host { extern uint32_t now, down; extern uint8_t picture[esphome::artpanel::BYTES]; extern int shows; extern float bright; extern void (*begin)(); extern void (*turn)(); }

static int failed = 0;
#define CHECK(c) do { if (!(c)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #c); failed = 1; } } while (0)
static const char *fixtures = "test/fixtures";

static bool near(float a, float b, float e = .01f) { return fabsf(a - b) <= e; }

static void media() {
  Media m; CHECK(!m.active());
  CHECK(m.set(STATE, "playing", 0) && m.playing() && m.active());
  CHECK(m.set(TITLE, "A song", 0)); CHECK(!m.set(TITLE, "A song", 0));
  CHECK(!m.set(VOLUME, "0.5", 0));  // the volume changes nothing the LEDs show
  CHECK(m.set(TITLE, "None", 0) && m.value[TITLE].empty());  // Home Assistant sends None for an attribute that went away
  m.set(STATE, "paused", 0); CHECK(m.paused() && m.active() && !m.playing());
  m.set(STATE, "idle", 0); CHECK(!m.active());
  // Progress: from media_position, media_position_updated_at and the clock; without a clock from when the position arrived.
  m.set(STATE, "playing", 0); m.set(DURATION, "200", 0); m.set(POSITION, "50", 1000); m.set(POSITION_AT, "2026-12-20T10:00:00+00:00", 1000);
  const double at = isoSeconds("2026-12-20T10:00:00+00:00"); CHECK(near((float) (at - 1797760800.0), 0));
  CHECK(near(m.progress(at + 50, 1000), .5f)); CHECK(near(m.progress(0, 21000), .35f)); CHECK(near(m.progress(at + 1000, 0), 1));
  CHECK(near((float) (isoSeconds("2026-12-20 11:00:00.250+01:00") - at), .25f, .001f));
  m.set(STATE, "paused", 0); CHECK(near(m.progress(at + 50, 99000), .25f));  // paused: where it stopped
  m.set(DURATION, "None", 0); CHECK(m.progress(at, 0) < 0);
}

static void addresses() {
  Url u;
  CHECK(u.parse("http://192.168.1.10:8123/api/media_player_proxy/media_player.x?token=a&cache=b") && !u.secure && !strcmp(u.host, "192.168.1.10") && u.port == 8123 && u.path == "/api/media_player_proxy/media_player.x?token=a&cache=b");
  CHECK(u.parse("https://i.scdn.co/image/ab67") && u.secure && u.port == 443 && u.path == "/image/ab67");
  CHECK(u.parse("http://host?x=1") && u.path == "/?x=1"); CHECK(u.parse("http://host#frag") && u.path == "/");
  CHECK(!u.parse("ftp://host/")); CHECK(!u.parse("http://[::1]/")); CHECK(!u.parse("http://user@host/")); CHECK(!u.parse("http://host:99999/")); CHECK(!u.parse("http://host/a b"));
  const std::string ha = "http://192.168.1.10:8123";
  CHECK(coverAddress(ha + "/", "/api/media_player_proxy/media_player.kitchen?token=T1&cache=c1") == ha + "/api/media_player_proxy/media_player.kitchen?token=T1&cache=c1");
  CHECK(coverAddress("", "/api/media_player_proxy/media_player.kitchen?token=T").empty());  // the address of Home Assistant is not set
  CHECK(guessedHomeAssistant("192.168.1.10") == "http://192.168.1.10:8123"); CHECK(guessedHomeAssistant("").empty()); CHECK(guessedHomeAssistant(nullptr).empty());
  CHECK(guessedHomeAssistant("fd00::1").empty());  // IPv6: the fetcher takes IPv4 only
  CHECK(coverAddress(ha, "").empty()); CHECK(coverAddress(ha, "data:image/png;base64,xx").empty());
  // Music Assistant's image proxy: asked for 160 pixels as JPEG, also when it named another size.
  CHECK(coverAddress(ha, "http://192.168.1.20:8097/imageproxy/0123abcd?size=512&fmt=png") == "http://192.168.1.20:8097/imageproxy/0123abcd?size=160&fmt=jpeg");
  CHECK(coverAddress(ha, "http://ma:8097/imageproxy/0123abcd") == "http://ma:8097/imageproxy/0123abcd?size=160&fmt=jpeg");
  CHECK(retryCover("the picture did not arrive in time"));
  CHECK(retryCover("the picture stopped arriving"));
  CHECK(retryCover("no answer"));
  CHECK(retryCover("no memory for the window"));
  CHECK(!retryCover("the server answered 404"));
  CHECK(!retryCover("unsupported image"));
  CHECK(sameCover(ha + "/api/media_player_proxy/m?token=T1&cache=c1") == sameCover(ha + "/api/media_player_proxy/m?token=T2&cache=c1"));
  CHECK(sameCover(ha + "/api/media_player_proxy/m?token=T1&cache=c1") != sameCover(ha + "/api/media_player_proxy/m?token=T1&cache=c2"));
  CHECK(withParameter("http://a/b?x=1&size=3&y=2", "size", "160") == "http://a/b?x=1&size=160&y=2");
}

static void http() {
  Head h; const char *lines[] = {"HTTP/1.1 200 OK", "Content-Type: image/jpeg", "content-length: 1234", "Transfer-Encoding: chunked", ""};
  for (const char *l : lines) h.line(l);
  CHECK(h.done && h.status == 200 && h.length == 1234 && h.chunked && h.type == "image/jpeg");
  Head r; r.line("HTTP/1.1 302 Found"); r.line("Location: /elsewhere"); r.line(""); CHECK(r.status == 302 && r.location == "/elsewhere");
  Head bad; bad.line("garbage"); CHECK(bad.done && bad.status < 0);
  // A chunked body, split at every possible place, comes out whole.
  const std::string body = "5\r\nhello\r\n7;ext=1\r\n, world\r\n0\r\n\r\n";
  for (size_t cut = 0; cut <= body.size(); cut++) {
    Dechunk d; std::string out, a = body.substr(0, cut), b = body.substr(cut);
    std::vector<uint8_t> x(a.begin(), a.end()), y(b.begin(), b.end());
    out.append((char *) x.data(), d.take(x.data(), (int) x.size())); out.append((char *) y.data(), d.take(y.data(), (int) y.size()));
    CHECK(out == "hello, world" && d.ended() && !d.broken());
  }
  Dechunk broken; uint8_t junk[] = "zz\r\n"; broken.take(junk, 4); CHECK(broken.broken());
}

/** A feed that gives a few bytes at a time, or LATER while `later` says so. */
struct Bytes : Feed {
  std::vector<uint8_t> data; size_t at = 0; int step = 300; bool later = false, fail = false;
  int pull(uint8_t *to, int most) override {
    if (later) return LATER;
    if (fail && at > data.size() / 2) return -1;
    int n = (int) std::min<size_t>(data.size() - at, (size_t) std::min(most, step)); memcpy(to, data.data() + at, n); at += n; return n;
  }
};

static void window() {
  Bytes f; for (int i = 0; i < 50000; i++) f.data.push_back((uint8_t) (i * 7 + i / 256));
  uint8_t mem[8192]; Window w(mem, sizeof mem, &f, (long) f.data.size());
  f.later = true; CHECK(w.prefill(4096) == 0 && !w.ended());  // nothing there yet: no waiting, no end
  f.later = false; int got = 0; while (!w.full()) got += w.prefill(1000); CHECK(got == 8192 && f.at == 8192 && w.waited() == 0);
  // Reads forward with small steps back, as the decoders do; everything comes out as it was.
  uint8_t buf[700]; bool same = true;
  for (long at = 0; at < 50000; at += 600) { const long from = at > 100 ? at - 100 : at; const int n = w.read(from, buf, 700); for (int i = 0; i < n; i++) same = same && buf[i] == f.data[from + i]; if (n <= 0) same = false; }
  CHECK(same); CHECK(w.waited() == 50000 - 8192);
  CHECK(w.read(100, buf, 10) == -1);  // slid past it
  CHECK(w.read(49990, buf, 100) == 10); CHECK(w.read(50000, buf, 10) == 0);
  Bytes g; g.data.assign(30000, 1); g.fail = true; uint8_t m2[4096]; Window v(m2, sizeof m2, &g, 30000); long at = 0; int n; while ((n = v.read(at, buf, 512)) > 0) at += n; CHECK(n == -1 && v.failed() && at < 30000);
}

struct Frames { std::vector<std::vector<uint8_t>> rgb; std::vector<uint32_t> ms; };
static bool keep(void *user, const uint8_t *rgb, uint32_t ms, int) { auto &f = *static_cast<Frames *>(user); f.rgb.emplace_back(rgb, rgb + BYTES); f.ms.push_back(ms); return true; }
static std::vector<uint8_t> file(const char *name) { std::string p = std::string(fixtures) + "/" + name; FILE *f = fopen(p.c_str(), "rb"); std::vector<uint8_t> d; if (!f) { printf("no %s\n", p.c_str()); failed = 1; return d; } int c; while ((c = fgetc(f)) != EOF) d.push_back((uint8_t) c); fclose(f); return d; }
/** Decodes a fixture through a window of 12 KB fed 700 bytes at a time, as the panel does. */
static Decoded decodeFile(const char *name, Frames &out, Look look = Look()) {
  Bytes f; f.data = file(name); f.step = 700; static uint8_t mem[12 * 1024]; Window w(mem, sizeof mem, &f, (long) f.data.size());
  const Decoded d = decodePicture(w, look, keep, &out);
  printf("  %s: %s %s %dx%d scale 1/%d, %d frame(s), %ld bytes of memory, %ld bytes waited for%s%s\n", name, d.ok ? "ok" : "refused", kindName(d.kind), d.width, d.height, d.scale, d.frames, d.memory, w.waited(), d.ok ? "" : ": ", d.why);
  return d;
}
static const uint8_t *px(const std::vector<uint8_t> &rgb, int x, int y) { return &rgb[(y * W + x) * 3]; }

static void decoding() {
  { Frames f; const Decoded d = decodeFile("cover-640.jpg", f); CHECK(d.ok && d.kind == Kind::JPEG && d.width == 640 && d.scale == 8 && f.rgb.size() == 1); CHECK(d.memory < 48 * 1024); }
  { Frames f; const Decoded d = decodeFile("cover-300.jpg", f); CHECK(d.ok && d.scale == 4); }
  { Frames f; const Decoded d = decodeFile("cover-64.jpg", f); CHECK(d.ok && d.scale == 1); }
  { Frames f; const Decoded d = decodeFile("progressive.jpg", f);
    CHECK(d.ok && d.scale == 8 && f.rgb.size() == 1);
    if (d.ok) {
      bool varied = false;
      for (int i = 3; i < BYTES; ++i) varied |= f.rgb[0][i] != f.rgb[0][i%3];
      CHECK(varied);
    }
  }
  // A 600-square progressive first scan with 2x2 factors for every component.
  // One 1-bit DC code (zero difference) makes each block neutral gray.
  for (int count : {1, 3}) {
    std::vector<uint8_t> data = {255,216,255,219,0,67,0};
    data.insert(data.end(),64,1);
    data.insert(data.end(),{255,194,0,uint8_t(8+3*count),8,2,88,2,88,uint8_t(count)});
    for (int k=1;k<=count;k++) data.insert(data.end(),{uint8_t(k),0x22,0});
    data.insert(data.end(),{255,196,0,20,0,1});
    data.insert(data.end(),16,0);
    data.insert(data.end(),{255,218,0,uint8_t(6+2*count),uint8_t(count)});
    for (int k=1;k<=count;k++) data.insert(data.end(),{uint8_t(k),0});
    data.insert(data.end(),{0,0,0});
    data.insert(data.end(),((count==1 ? 75*75 : 38*38*12)+7)/8,0);
    Window win(data.data(),data.size()); Frames frames;
    const auto result = decodePicture(win,Look{},keep,&frames);
    CHECK(result.ok && result.width == 600 && result.scale == 8 && frames.rgb.size() == 1);
    if (result.ok) CHECK(frames.rgb[0][0] > 110 && frames.rgb[0][BYTES-3] == frames.rgb[0][0]);
    Window truncated(data.data(),data.size()-32);
    CHECK(!decodePicture(truncated,Look{},keep,&frames).ok);
  }
  { Frames f; Look l; l.fit = Fit::FIT; l.background[0] = l.background[1] = l.background[2] = 0; const Decoded d = decodeFile("alpha.png", f, l); CHECK(d.ok && d.kind == Kind::PNG && d.width == 120 && d.height == 80);
    if (d.ok) { const uint8_t *top = px(f.rgb[0], 16, 1); CHECK(top[0] + top[1] + top[2] == 0); }  // fit: 120x80 leaves bars above and below
    CHECK(d.memory < 80 * 1024); }
  { Frames f; const Decoded d = decodeFile("deep.png", f); CHECK(!d.ok); }
  { Frames f; const Decoded d = decodeFile("pixel16.png", f); CHECK(d.ok && d.width == 16); }
  { Frames f; Look l; l.frames = 10; const Decoded d = decodeFile("three.gif", f, l); CHECK(d.ok && d.kind == Kind::GIF && d.frames == 3 && f.rgb.size() == 3);
    if (f.rgb.size() == 3) { CHECK(px(f.rgb[0], 10, 10)[0] > 200 && px(f.rgb[0], 10, 10)[2] < 40); CHECK(px(f.rgb[1], 10, 10)[1] > 200); CHECK(px(f.rgb[2], 10, 10)[2] > 200); CHECK(f.ms[0] == 200); }
    CHECK(d.memory < 64 * 1024); }
  { Frames f; Look l; l.frames = 1; const Decoded d = decodeFile("three.gif", f, l); CHECK(d.ok && f.rgb.size() == 1); }  // a cover takes the first frame only
  { Frames f; const Decoded d = decodeFile("interlaced.gif", f); CHECK(d.ok); if (d.ok) { CHECK(px(f.rgb[0], W / 8, H / 2)[0] > 200); CHECK(px(f.rgb[0], W - W / 8 - 1, H / 2)[0] < 40); } }
  // The panel's camera endpoint must round-trip the LED grid without moving rows or swapping colors.
  {
    uint8_t rgb[BYTES] = {}; rgb[0] = 255; rgb[BYTES-1] = 255;
    Frames f; Bytes b; b.data.resize(SNAPSHOT_SIZE); snapshotPng(b.data.data(),rgb);
    uint8_t mem[8192]; Window w(mem, sizeof mem, &b, SNAPSHOT_SIZE);
    const Decoded d = decodePicture(w, Look(), keep, &f);
    CHECK(d.ok && f.rgb.size() == 1 && !memcmp(f.rgb[0].data(),rgb,BYTES));
  }
  {
    PanelJpeg jpeg;
    uint8_t rgb[BYTES] = {}; rgb[0] = 255; rgb[BYTES-1] = 255;
    const size_t n = jpeg.encode(rgb, W*3);
    CHECK(n && n <= PanelJpeg::CAPACITY);
    Frames f; Bytes b; b.data.assign(jpeg.data, jpeg.data+n);
    uint8_t mem[8192]; Window w(mem, sizeof mem, &b, n);
    const Decoded d = decodePicture(w, Look(), keep, &f);
    CHECK(d.ok && d.width == W*8 && d.height == H*8 && f.rgb.size() == 1 &&
          f.rgb.front().front() > 240 && f.rgb.front().back() > 240);
  }
  { Frames f; Bytes b; b.data.assign(100, 0x42); uint8_t m[4096]; Window w(m, sizeof m, &b, 100); const Decoded d = decodePicture(w, Look(), keep, &f); CHECK(!d.ok && d.kind == Kind::UNKNOWN); }
  // Truncated: half a JPEG fails or decodes, but never hangs or reads past the end.
  { Frames f; Bytes b; b.data = file("cover-300.jpg"); b.data.resize(b.data.size() / 2); uint8_t m[8192]; Window w(m, sizeof m, &b, (long) b.data.size()); decodePicture(w, Look(), keep, &f); CHECK(true); }
}

static void shrinking() {
  // One color in is the same color out, also through the shrink's linear light; crop of a wide picture keeps its middle.
  Shrink s; CHECK(s.begin(100, 50, Fit::CROP)); std::vector<uint8_t> row(100 * 3);
  for (int y = 0; y < 50; y++) { for (int x = 0; x < 100; x++) { row[x * 3] = x < 25 || x >= 75 ? 0 : 200; row[x * 3 + 1] = 100; row[x * 3 + 2] = 50; } s.row(y, 0, row.data(), 100, 3); }
  uint8_t out[BYTES]; Tune flat; flat.saturation = 1; flat.floor = 0; flat.blue = 1; s.finish(out, flat);
  CHECK(out[(16 * 32 + 16) * 3] > 190 && out[(16 * 32 + 16) * 3 + 1] > 90 && out[(16 * 32 + 16) * 3 + 1] < 110);
  CHECK(out[(16 * 32 + 0) * 3] > 190);  // cropped to the middle 50x50: the dark sides are gone
  Shrink t; CHECK(t.begin(100, 50, Fit::FIT)); for (int y = 0; y < 50; y++) t.row(y, 0, row.data(), 100, 3); uint8_t bg[3] = {1, 2, 3}; t.finish(out, flat, bg);
  CHECK(out[0] == 1 && out[1] == 2 && out[2] == 3); CHECK(out[(16 * 32 + 16) * 3] > 190);
  // Halfway between black and white in linear light is brighter than 128 in sRGB.
  Shrink g; g.begin(64, 1, Fit::STRETCH); uint8_t bw[64 * 3]; for (int i = 0; i < 64 * 3; i++) bw[i] = (i / 3) % 2 ? 255 : 0; g.row(0, 0, bw, 64, 3); g.finish(out, flat);
  CHECK(out[(16 * 32 + 16) * 3] > 170 && out[(16 * 32 + 16) * 3] < 200);  // about 188
  uint8_t a[3]; accentOf(out, a); CHECK(a[0] + a[1] + a[2] > 0);
}

static void deciding() {
  const auto scene = [](State s) { Scene sc; sc.progress = .5f; decide(s, sc); return sc; };
  State s; s.playing = true; s.haveCover = true;
  CHECK(scene(s).base == Base::COVER && !scene(s).clockOver && scene(s).progress == .5f);
  s.clockAlways = true; CHECK(scene(s).clockOver); s.clockAlways = false;
  s.playing = false; s.paused = true; CHECK(scene(s).base == Base::COVER && scene(s).clockOver);  // paused: the cover with a clock
  s.whenPaused = State::PAUSED_DIM; CHECK(scene(s).level < .5f); s.whenPaused = State::PAUSED_CLOCK; CHECK(scene(s).base == Base::CLOCK && scene(s).progress < 0);
  State idle; CHECK(scene(idle).base == Base::CLOCK);
  State art; art.clockArt = true;
  CHECK(scene(art).base == Base::IMAGE && scene(art).clockOver && scene(art).progress < 0);
  art.playing = true; CHECK(scene(art).base == Base::CLOCK);
  art.haveCover = true; CHECK(scene(art).base == Base::COVER && !scene(art).clockOver);
  art.playing = false; art.paused = true; CHECK(scene(art).base == Base::COVER);
  art.paused = false; art.night = true; art.atNight = State::NIGHT_CLOCK; CHECK(scene(art).base == Base::CLOCK);
  art.night = false; art.idle = State::IDLE_IMAGE; art.haveImage = true; CHECK(!scene(art).clockOver);
  idle.idle = State::IDLE_IMAGE; CHECK(scene(idle).base == Base::CLOCK); idle.haveImage = true; CHECK(scene(idle).base == Base::IMAGE);
  idle.idle = State::IDLE_DARK; CHECK(scene(idle).base == Base::DARK);
  State night = s; night.paused = false; night.playing = true; night.night = true; night.atNight = State::NIGHT_CLOCK; CHECK(scene(night).base == Base::CLOCK);
  night.atNight = State::NIGHT_DIM; CHECK(scene(night).base == Base::COVER);
  State pushed; pushed.pushed = true; pushed.haveCover = true; pushed.night = true; pushed.atNight = State::NIGHT_DARK; CHECK(scene(pushed).base == Base::COVER && scene(pushed).progress < 0);  // what somebody pushed shows, also at night
  CHECK(atNight(23 * 60, 22 * 60, 7 * 60) && atNight(3 * 60, 22 * 60, 7 * 60) && !atNight(12 * 60, 22 * 60, 7 * 60) && !atNight(5, 0, 0) && atNight(13 * 60, 12 * 60, 14 * 60));
  CHECK(near(roomBrightness(NAN, .1f, .8f), .8f) && near(roomBrightness(0, .1f, .8f), .1f) && near(roomBrightness(100, .1f, .8f), .8f) && roomBrightness(25, .1f, .8f) > .1f);
}

static void settings() {
  Settings s; CHECK(s.number("brightness") == 50 && s.text("player").empty() && std::isnan(s.number("nothing")));
  CHECK(s.set("player", std::string("media_player.kitchen")) && !s.set("player", std::string("media_player.kitchen")));
  CHECK(s.set("brightness", 30.f) && !s.set("brightness", 300.f));  // a number that is not believed changes nothing
  CHECK(s.set("home-assistant", std::string("http://a:8123\nfreezes=99")));  // a text cannot start a line of its own
  Settings t; const std::string f = s.write() + "from-a-newer-version=1\n"; CHECK(t.read(f.data(), f.size()));
  CHECK(t.text("player") == "media_player.kitchen" && t.number("brightness") == 30 && t.number("freezes") == 0);
  CHECK(t.write().find("from-a-newer-version=1") != std::string::npos);
  Settings u; u.usually("face", std::string("analog")); CHECK(u.text("face") == "analog"); CHECK(!u.read("junk", 4));
  Erase e; uint32_t now = 0; CHECK(e.step(false, true, false, now) == 0); CHECK(e.step(false, true, false, now += 1600) == 10);
  int left = 10; while (left > 0) left = e.step(false, true, false, now += 500); CHECK(left == -1);
  Erase stop; stop.step(true, false, false, 0); CHECK(stop.step(false, false, true, 100) == 0);  // after the button any key stops it
}

class Host : public Panel {
 public:
  int restarts = 0; std::string said_;
 protected:
  void restart() override { restarts++; } void forget() override {} void said(char, const char *t) override { said_ += t; said_ += '\n'; }
};

static void panel() {
  static Host p; p.hotspot("Now Playing", ""); p.start(); CHECK(host::begin && host::turn); host::begin();
  p.recall(); p.keep("player", std::string("media_player.den"));
  // A cover goes from the first core to the second in the mailbox, and the screen fades to it.
  uint8_t red[BYTES]; for (int i = 0; i < BYTES; i += 3) { red[i] = 220; red[i + 1] = 10; red[i + 2] = 10; }
  CHECK(p.cover(red)); CHECK(!p.cover(red));  // not taken yet
  Scene sc; State st; st.playing = true; st.haveCover = true; decide(st, sc); sc.fade = 400; p.scene(sc); p.level(1);
  for (int i = 0; i < 40; i++) { host::turn(); p.work(JOINED); }
  CHECK(p.cover(red));  // taken
  CHECK(host::picture[(16 * 32 + 16) * 3] > 150 && host::picture[(16 * 32 + 16) * 3 + 1] < 60);
  // Keys pressed on the second core arrive once on the first.
  host::down = KEY_B; host::turn(); host::now += 20; host::down = 0; host::turn(); host::now += 20; host::turn();
  CHECK(p.keys() == KEY_B); CHECK(p.keys() == 0);
  // The settings are written a few seconds after the last change, and read back after a restart.
  for (int i = 0; i < 300; i++) { host::now += 20; p.work(JOINED); }
  static Host q; q.hotspot("Now Playing", ""); q.start(); CHECK(q.kept_text("player") == "media_player.den");
  CHECK(p.restarts == 0);
}


/** Off Wi-Fi and without the time: the clock says so instead of dashes. A panel never on Wi-Fi under this firmware shows how to set it up
 *  even when it remembers a network of another firmware; once it has been on Wi-Fi, losing it shows the words and the small sign. */
static bool brightIn(const uint8_t *rgb, int y0, int y1) { for (int y = y0; y <= y1; y++) for (int x = 0; x < W; x++) if (rgb[(y * W + x) * 3] > 150) return true; return false; }
static void offline() {
  CHECK(Font::get().width("NO WI-FI") <= W && Font::get().width("PRESS") <= W && Font::get().width("VOL +") <= W);
  static Screen sc; Scene a; uint8_t on[BYTES], off[BYTES], later[BYTES];
  sc.render(a, 0, on); sc.render(a, 400, later); CHECK(memcmp(on, later, BYTES) != 0);  // the dots walk while it waits for the time
  CHECK(!brightIn(on, 0, 9));  // no words on Wi-Fi
  a.noWifi = true; sc.render(a, 0, off); CHECK(brightIn(off, 5, 9) && memcmp(on, off, BYTES) != 0);
  a.time.valid = true; a.time.hour = 9; uint8_t timed[BYTES]; sc.render(a, 0, timed); CHECK(memcmp(timed, off, BYTES) != 0);  // with the time it is a clock again

  // Every face draws something, on black and over a cover with every backdrop; the names of the settings find them.
  CHECK(faceOf("stacked", Face::LARGE) == Face::STACKED && faceOf("plain analog", Face::LARGE) == Face::PLAIN && faceOf("nonsense", Face::CORNER) == Face::CORNER);
  CHECK(backdropOf("dark plate") == Backdrop::DARK_PLATE && backdropOf("outline") == Backdrop::OUTLINE && backdropOf("") == Backdrop::PLATE && !strcmp(backdropName(Backdrop::SHADOW), "shadow"));
  uint8_t grey[BYTES]; memset(grey, 90, BYTES); static Screen faces; a.fade = 0; a.time.minute = 41; a.time.second = 30; a.time.weekday = 3; a.time.day = 24;
  for (int f = 0; f < (int) Face::COUNT; f++) {
    CHECK(faceOf(faceName((Face) f), Face::COUNT) == (Face) f);
    uint8_t out[BYTES]; a.base = Base::CLOCK; a.clockOver = false; a.face = (Face) f; faces.render(a, 1000, out);
    bool lit = false; for (int i = 0; i < BYTES; i++) lit |= out[i] > 120; CHECK(lit);
    for (int b = 0; b < (int) Backdrop::COUNT; b++) {
      a.base = Base::COVER; a.clockOver = true; a.overFace = (Face) f; a.backdrop = (Backdrop) b; faces.cover(grey, 1000); faces.render(a, 2000, out);
      bool dark = false, bright = false; for (int i = 0; i < BYTES; i++) { dark |= out[i] < 60; bright |= out[i] > 120; }
      CHECK(bright); if (b != (int) Backdrop::NONE && f != (int) Face::PLAIN && f != (int) Face::ANALOG) CHECK(dark);  // a plate, an outline or a shadow darkens something of the grey cover
    }
  }

  CHECK(moonPhase("unavailable") == -1 && moonPhase("waxing_gibbous") == 3);
  Scene sky; sky.time = {true, 22, 10, 1, 3, 21, 12}; sky.fade = 0;
  sky.face = Face::LUNAR;
  uint8_t phases[8][BYTES];
  for (int p = 0; p < 8; ++p) {
    sky.time.phase = p;
    faces.render(sky, 3000, phases[p]);
    for (int j = 0; j < p; ++j) CHECK(memcmp(phases[j], phases[p], BYTES) != 0);
  }
  sky.face = Face::DAYLIGHT;
  for (int p = 0; p < 4; ++p) {
    sky.time.elevation = p == 0 ? -15 : p == 1 ? 0 : 30;
    sky.time.azimuth = p == 3 ? 230 : 110;
    faces.render(sky, 3000, phases[p]);
    for (int j = 0; j < p; ++j) CHECK(memcmp(phases[j], phases[p], BYTES) != 0);
  }
  CHECK(layoutOf("unknown") == ClockLayout::ORIGINAL);
  for (int f = 0; f < (int) Face::COUNT; f++) {
    Scene sample;
    sample.face = sample.overFace = (Face) f;
    sample.time = {true, 21, 58, 59, 3, 31, 12};
    sample.fade = 0;
    uint8_t previous[BYTES] = {}, frame[BYTES];
    for (const char *name : {"original", "large", "stacked", "bar", "with date"}) {
      sample.layout = layoutOf(name);
      faces.render(sample, 3000, frame);
      CHECK(memcmp(frame, previous, BYTES) != 0);
      memcpy(previous, frame, BYTES);
      sample.hours24 = false;
      faces.render(sample, 3000, frame);
      if (sample.layout != ClockLayout::ORIGINAL || (sample.face != Face::VINYL && sample.face != Face::PLAIN && sample.face != Face::ANALOG)) CHECK(memcmp(frame, previous, BYTES) != 0);
      sample.hours24 = true;
      if (sample.layout == ClockLayout::WITH_DATE) {
        sample.time.day = 1;
        faces.render(sample, 3000, frame);
        CHECK(memcmp(frame, previous, BYTES) != 0);
        sample.time.day = 31;
      }
      if (sample.layout == ClockLayout::BAR || (sample.face == Face::BAR && sample.layout == ClockLayout::ORIGINAL)) {
        sample.base = Base::COVER; sample.clockOver = true;
        faces.render(sample, 3000, frame);
        CHECK(!memcmp(frame, grey, 23 * W * 3));
        sample.progressEnabled = true;
        faces.render(sample, 3000, previous);
        CHECK(!memcmp(previous + 22*W*3, frame + 23*W*3, 9*W*3));
        CHECK(!memcmp(previous + 31*W*3, grey, W*3));
        sample.progressEnabled = false;
        sample.base = Base::CLOCK; sample.clockOver = false;
      }
    }
  }

  board::format(); static Host f; f.hotspot("Now Playing", ""); f.start(); f.recall(); host::begin(); f.level(1);
  const auto frames = [&](Net net, int n) { for (int i = 0; i < n; i++) { f.work(net); host::turn(); host::now += 20; } };
  frames(OPEN_LOST, 30); CHECK(!strcmp(f.hotspot_now(), "open"));
  uint8_t fresh[BYTES]; memcpy(fresh, host::picture, BYTES);
  const uint8_t blank[BYTES] = {}; CHECK(!memcmp(f.shown(), blank, BYTES));  // setup stays on the LEDs only
  // The password screen, with the name on two lines: NOW PLAYING is 44 LEDs wide.
  uint8_t pass[BYTES]; char one[32], two[32]; passLines(Font::get().table(), W, "ABCD-EFGH", one, two);
  CHECK(passwordScreen(pass, W, H, Font::get().table(), "NOW PLAYING", one, two)); CHECK(!passwordScreen(pass, W, H, Font::get().table(), "AVERYLONGNAMEWITHOUTSPACES", one, two));
  CHECK(memcmp(fresh, off, BYTES) != 0 && !brightIn(fresh, 0, 0));
  frames(JOINED, 300); CHECK(f.kept("joined") == 1);
  frames(OPEN_LOST, 30); uint8_t lost[BYTES]; memcpy(lost, host::picture, BYTES);
  CHECK(memcmp(fresh, lost, BYTES) != 0);  // the password at first, the clock's words once it has been on Wi-Fi
  CHECK(brightIn(lost, 5, 9));  // "NO WI-FI"
  for (const int8_t *d : {(const int8_t *) "\x00\x02", (const int8_t *) "\x02\x01"}) { const uint8_t *p = lost + ((1 + d[1]) * W + W - 4 + d[0]) * 3; CHECK(p[2] == 255); }  // the sign, top right
  static Host g; g.hotspot("Now Playing", ""); g.start(); CHECK(g.kept("joined") == 1);  // kept over a restart
}

/** Spotify without Home Assistant (spotify.h): PKCE as RFC 7636 computes it, the sign-in's address and state, Spotify's answers as they
 *  arrive in pieces of any size, and when to ask next. The answers in test/fixtures/spotify have the shape of Spotify's (made-up values). */
static std::string text(const char *name) { const std::vector<uint8_t> d = file(name); return std::string(d.begin(), d.end()); }
template <class T> static T scanned(const std::string &json, size_t piece) { T t; for (size_t i = 0; i < json.size(); i += piece) t.take((const uint8_t *) json.data() + i, std::min(piece, json.size() - i)); return t; }
static void spotify() {
  // A picture is queued after a poll starts. Fetch::CONNECT waits for that poll
  // to finish, and no new poll may start during the picture transfer.
  int replySteps = 2, pictureSteps = 2;
  for (int tick = 0; tick < 4; ++tick) {
    if (pictureSteps && !replySteps) --pictureSteps;
    if (shouldStepSpotify(replySteps > 0, pictureSteps > 0)) {
      if (replySteps) --replySteps;
      else CHECK(pictureSteps == 0);
    }
  }
  CHECK(replySteps == 0 && pictureSteps == 0);
  CHECK(shouldStepSpotify(false, false));
  CHECK(!shouldStepSpotify(false, true));

  CHECK(spotifyRefreshBody("c", "AQC/r=") == "grant_type=refresh_token&refresh_token=AQC%2Fr%3D&client_id=c");
  CHECK(spotifyClientLooksRight("0123456789abcdef0123456789ABCDEF") && !spotifyClientLooksRight("0123") && !spotifyClientLooksRight("0123456789abcdef0123456789abcdeg"));

  // The answers, in pieces of one byte, of 7 and whole: the same each time.
  const std::string track = text("spotify/player-track.json");
  for (size_t piece : {(size_t) 1, (size_t) 7, track.size()}) {
    const Playback p = scanned<Playback>(track, piece);
    CHECK(!p.broken() && p.done() && p.playing && p.haveItem && p.title == "Night Drive" && p.artist == "The Example Band, A. Guest");
    CHECK(p.album == "Songs \"Quoted\" \xc3\xa0 la Caf\xc3\xa9 \xf0\x9f\x8e\xb5" && p.progressMs == 61500 && p.durationMs == 215000 && p.volume == 42 && p.device == "Kitchen speaker");
    CHECK(p.image == "https://i.scdn.co/image/ab67616d000048510000000000000000000000a1" && p.imageWidth == 64 && p.remainingMs() == 153500);
  }
  Playback p = scanned<Playback>(track, 13); Media m; p.into(m, 1000); CHECK(coverAddress("", p.image) == p.image);  // fetched as it is, without Home Assistant
  CHECK(m.playing() && m.value[TITLE] == "Night Drive" && m.value[PICTURE] == p.image && near(m.progress(0, 1000), 61.5f / 215) && near(m.progress(0, 11000), 71.5f / 215));
  const Playback e = scanned<Playback>(text("spotify/player-episode.json"), 5);
  CHECK(!e.broken() && !e.playing && e.title == "Episode 12: Small Lights" && e.artist == "A Podcast About Panels" && e.image == "https://i.scdn.co/image/episode-64" && e.volume == -1);
  const Playback ad = scanned<Playback>(text("spotify/player-ad.json"), 3); CHECK(!ad.broken() && !ad.haveItem && ad.playing);
  Media am; ad.into(am, 0); CHECK(!am.active());
  CHECK(scanned<Playback>("{\"a\":[1,2,{\"b\":[]}],\"c\":{}}", 1).done()); CHECK(scanned<Playback>("{\"a\":}", 1).broken()); CHECK(scanned<Playback>("{\"a\":1}}", 1).broken());
  CHECK(!scanned<Playback>("{\"a\":1", 1).done());

  const TokenAnswer t = scanned<TokenAnswer>(text("spotify/token.json"), 9);
  CHECK(t.access == "BQD-access-token-for-a-test-only" && t.refresh == "AQC-refresh-token-for-a-test-only" && t.expires == 3600);
  const TokenAnswer r = scanned<TokenAnswer>(text("spotify/token-refresh.json"), 64); CHECK(r.access == "BQD-second-access-token" && r.refresh.empty());  // the refresh token stays the old one
  const TokenAnswer bad = scanned<TokenAnswer>(text("spotify/token-error.json"), 2); CHECK(bad.error == "invalid_grant" && bad.why == "Invalid authorization code" && bad.access.empty());
  const TokenAnswer premium = scanned<TokenAnswer>(text("spotify/premium.json"), 4); CHECK(premium.why == "Player command failed: Premium required");

  // When to ask next.
  Schedule s;
  CHECK(s.after(Schedule::PLAYING, 100000) == 3000); CHECK(s.after(Schedule::PLAYING, 1500) == 2200); CHECK(s.after(Schedule::PLAYING, 100) == 1000);
  CHECK(s.after(Schedule::PAUSED) == 8000); CHECK(s.after(Schedule::NOTHING, -1, 60000) == 15000); CHECK(s.after(Schedule::NOTHING, -1, 11 * 60000) == 60000);
  CHECK(s.after(Schedule::ERROR) == 5000 && s.after(Schedule::ERROR) == 10000 && s.after(Schedule::ERROR) == 20000);
  for (int i = 0; i < 10; i++) s.after(Schedule::ERROR);
  CHECK(s.after(Schedule::ERROR) == 300000); CHECK(s.after(Schedule::PLAYING, 99999) == 3000 && s.failures == 0);
  CHECK(s.after(Schedule::LIMITED, -1, 0, 7) == 7500 && s.after(Schedule::LIMITED, -1, 0, 0) == 30500 && s.after(Schedule::LIMITED, -1, 0, 99999) == 3600500);
  Head h; h.line("HTTP/1.1 429 Too Many Requests"); h.line("Retry-After: 12"); h.line(""); CHECK(h.status == 429 && h.retryAfter == 12);
}

int main(int argc, char **argv) {
  if (argc < 2) { puts("usage: core <check> [fixtures]"); return 2; }
  if (argc > 2) fixtures = argv[2];
  const std::string c = argv[1];
  if (c == "media") media(); else if (c == "addresses") addresses(); else if (c == "http") http(); else if (c == "window") window();
  else if (c == "decode") decoding(); else if (c == "shrink") shrinking(); else if (c == "decide") deciding(); else if (c == "settings") settings();
  else if (c == "panel") panel(); else if (c == "spotify") spotify(); else if (c == "offline") offline(); else { printf("no check %s\n", argv[1]); return 2; }
  return failed;
}
