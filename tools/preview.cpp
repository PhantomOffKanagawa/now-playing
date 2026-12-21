// What the panel would show, as a PNG: a picture decoded and shrunk by the panel's own code (decode.cpp), drawn by its own Screen
// (screen.h) with a clock, the passing title, the progress bar or the idle screen, and enlarged with each LED as a round dot.
// npm run preview -- --image cover.jpg --out preview.png [options]; scripts/preview.mjs compiles this and says what the options are.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "decode.h"
#include "media.h"
#include "screen.h"

using namespace esphome::artpanel;

namespace {

uint32_t crc(const uint8_t *p, size_t n, uint32_t c = 0xffffffffu) {
  for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1))); }
  return c;
}
/** A PNG without compression (stored deflate blocks): simple, and the pictures are small. */
bool writePng(const char *file, const std::vector<uint8_t> &rgb, int w, int h) {
  std::vector<uint8_t> raw; for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgb.begin() + (size_t) y * w * 3, rgb.begin() + (size_t) (y + 1) * w * 3); }
  std::vector<uint8_t> z = {0x78, 0x01}; uint32_t a = 1, b = 0;
  for (size_t at = 0; at < raw.size(); at += 65535) {
    const size_t n = raw.size() - at < 65535 ? raw.size() - at : 65535; z.push_back(at + n == raw.size()); z.push_back(n & 255); z.push_back(n >> 8); z.push_back(~n & 255); z.push_back((~n >> 8) & 255);
    z.insert(z.end(), raw.begin() + at, raw.begin() + at + n);
  }
  for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
  const uint32_t adler = b << 16 | a; for (int s = 24; s >= 0; s -= 8) z.push_back(adler >> s & 255);
  FILE *f = fopen(file, "wb"); if (!f) return false;
  const auto chunk = [&](const char *type, const std::vector<uint8_t> &data) {
    uint8_t len[4] = {(uint8_t) (data.size() >> 24), (uint8_t) (data.size() >> 16), (uint8_t) (data.size() >> 8), (uint8_t) data.size()}; fwrite(len, 1, 4, f);
    std::vector<uint8_t> all(type, type + 4); all.insert(all.end(), data.begin(), data.end()); fwrite(all.data(), 1, all.size(), f);
    const uint32_t c = ~crc(all.data(), all.size()); uint8_t cc[4] = {(uint8_t) (c >> 24), (uint8_t) (c >> 16), (uint8_t) (c >> 8), (uint8_t) c}; fwrite(cc, 1, 4, f);
  };
  fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
  chunk("IHDR", {(uint8_t) (w >> 24), (uint8_t) (w >> 16), (uint8_t) (w >> 8), (uint8_t) w, (uint8_t) (h >> 24), (uint8_t) (h >> 16), (uint8_t) (h >> 8), (uint8_t) h, 8, 2, 0, 0, 0});
  chunk("IDAT", z); chunk("IEND", {}); fclose(f); return true;
}

struct FileFeed : Feed { FILE *f = nullptr; int pull(uint8_t *to, int most) override { return (int) fread(to, 1, most, f); } };
struct Frames { std::vector<std::vector<uint8_t>> all; std::vector<uint32_t> ms; };
bool keep(void *user, const uint8_t *rgb, uint32_t ms, int) { auto *f = static_cast<Frames *>(user); f->all.emplace_back(rgb, rgb + BYTES); f->ms.push_back(ms); return true; }

const char *arg(int argc, char **argv, const char *name, const char *otherwise) { for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], name)) return argv[i + 1]; return otherwise; }
bool flag(int argc, char **argv, const char *name) { for (int i = 1; i < argc; i++) if (!strcmp(argv[i], name)) return true; return false; }

}  // namespace

int main(int argc, char **argv) {
  if (argc < 2 || flag(argc, argv, "--help")) {
    puts("preview --out file.png [--image cover.jpg] [--state playing|paused|idle|pushed] [--idle clock|image|cover|dark] [--paused cover|clock-over|dim|clock]\n"
         "        [--face large|stacked|ring|analog|'plain analog'|corner|bar|prism|sunset|disco|calendar|split|miami|arcade|vinyl|skyline|orbit|cassette|equalizer|lunar|daylight] [--layout original|large|stacked|bar|'with date'] [--over] [--backdrop plate|'dark plate'|outline|shadow|none] [--time 21:07] [--title 'Song - Artist' --at 600] [--progress 0.4]\n"
         "        [--fit crop|fit|stretch] [--saturation 1.2] [--frame N] [--night clock|dark] [--color r,g,b|cover] [--dot 12] [--flat]");
    return argc < 2 ? 1 : 0;
  }
  Look look; look.frames = 64; const std::string fit = arg(argc, argv, "--fit", "crop"); look.fit = fit == "fit" ? Fit::FIT : fit == "stretch" ? Fit::STRETCH : Fit::CROP;
  look.tune.saturation = (float) atof(arg(argc, argv, "--saturation", "1.2"));
  Frames frames; Decoded d;
  if (const char *file = arg(argc, argv, "--image", nullptr)) {
    FileFeed feed; feed.f = fopen(file, "rb"); if (!feed.f) { fprintf(stderr, "cannot open %s\n", file); return 1; }
    static uint8_t room[16384]; Window window(room, sizeof room, &feed, -1); d = decodePicture(window, look, keep, &frames); fclose(feed.f);
    fprintf(stderr, "%s: %s %dx%d, decoded at 1/%d, %d frame(s), %ld bytes of decoder memory%s%s\n", file, kindName(d.kind), d.width, d.height, d.kind == Kind::GIF ? 1 : d.scale, d.frames, d.memory, d.ok ? "" : ": ", d.why);
    if (!d.ok) return 2;
  }
  const std::string state = arg(argc, argv, "--state", frames.all.empty() ? "idle" : "playing"), idle = arg(argc, argv, "--idle", "clock"), paused = arg(argc, argv, "--paused", "clock-over");
  State s; s.playing = state == "playing"; s.paused = state == "paused"; s.pushed = state == "pushed"; s.haveCover = !frames.all.empty(); s.haveImage = s.haveCover;
  s.idle = idle == "image" ? State::IDLE_IMAGE : idle == "cover" ? State::IDLE_COVER : idle == "dark" ? State::IDLE_DARK : State::IDLE_CLOCK;
  s.whenPaused = paused == "cover" ? State::PAUSED_COVER : paused == "dim" ? State::PAUSED_DIM : paused == "clock" ? State::PAUSED_CLOCK : State::PAUSED_COVER_CLOCK;
  s.clockAlways = flag(argc, argv, "--over"); const std::string night = arg(argc, argv, "--night", ""); s.night = !night.empty(); s.atNight = night == "dark" ? State::NIGHT_DARK : night == "clock" ? State::NIGHT_CLOCK : State::NIGHT_DIM;
  Scene scene; scene.progress = (float) atof(arg(argc, argv, "--progress", "-1")); decide(s, scene);
  const std::string face = arg(argc, argv, "--face", "large"); for (int f = 0; f < (int) Face::COUNT; f++) if (face == faceName((Face) f)) { scene.face = scene.overFace = (Face) f; }
  scene.layout = layoutOf(arg(argc, argv, "--layout", "original"));
  scene.backdrop = backdropOf(std::string(arg(argc, argv, "--backdrop", "plate")).c_str());
  int hh = 21, mm = 7; sscanf(arg(argc, argv, "--time", "21:07"), "%d:%d", &hh, &mm); scene.time.valid = true; scene.time.hour = hh; scene.time.minute = mm; scene.time.second = 30; scene.time.weekday = 0; scene.time.day = 20; scene.time.month = 12;
  scene.hours24 = !flag(argc, argv, "--12h"); scene.fade = 0;
  const std::string color = arg(argc, argv, "--color", "cover"); const int pick = atoi(arg(argc, argv, "--frame", "0"));
  const uint8_t *picture = frames.all.empty() ? nullptr : frames.all[pick < (int) frames.all.size() ? pick : 0].data();
  if (color == "cover" && picture) { accentOf(picture, scene.clockColor); memcpy(scene.barColor, scene.clockColor, 3); }
  else if (color != "cover") { int r = 255, g = 255, b = 255; sscanf(color.c_str(), "%d,%d,%d", &r, &g, &b); scene.clockColor[0] = scene.barColor[0] = (uint8_t) r; scene.clockColor[1] = scene.barColor[1] = (uint8_t) g; scene.clockColor[2] = scene.barColor[2] = (uint8_t) b; }
  static Screen screen; if (picture) { screen.cover(picture, 0); screen.image(picture, 0, false); }
  uint32_t now = 1000; if (const char *title = arg(argc, argv, "--title", nullptr)) { screen.words(title, now); now += (uint32_t) atoi(arg(argc, argv, "--at", "900")); }
  uint8_t out[BYTES]; screen.render(scene, now, out);
  // Enlarged: every LED a round dot on the black of the panel, or a square when --flat.
  const int dot = atoi(arg(argc, argv, "--dot", "12")), side = W * dot; const bool flat = flag(argc, argv, "--flat"); std::vector<uint8_t> big((size_t) side * side * 3, 8);
  for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) {
    const int lx = x / dot, ly = y / dot; const float fx = (x % dot + .5f) / dot - .5f, fy = (y % dot + .5f) / dot - .5f; const float r = fx * fx + fy * fy;
    const float k = flat ? 1 : r < .16f ? 1 : r < .2f ? (.2f - r) / .04f : 0; uint8_t *p = &big[((size_t) y * side + x) * 3];
    for (int c = 0; c < 3; c++) p[c] = (uint8_t) (8 + (out[(ly * W + lx) * 3 + c] - 8) * k);
  }
  const char *file = arg(argc, argv, "--out", "preview.png"); if (!writePng(file, big, side, side)) { fprintf(stderr, "cannot write %s\n", file); return 1; }
  fprintf(stderr, "%s: %s, %s%s\n", file, state.c_str(), scene.base == Base::COVER ? "cover" : scene.base == Base::IMAGE ? "image" : scene.base == Base::CLOCK ? "clock" : "dark", scene.clockOver ? " with a clock" : "");
  return 0;
}
