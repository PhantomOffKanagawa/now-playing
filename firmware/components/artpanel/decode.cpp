// The decoders behind decode.h. JPEGDEC and PNGdec read through callbacks that take bytes from the Window (stream.h), so a cover is
// decoded while it arrives; their memory is asked for only while they work. The GIF decoder is written here: it needs 16 KB for its
// table of codes and one row of the frame, and shrinks every row to the LEDs as soon as it is decoded.
#include "decode.h"
#include <cstdio>
#include <new>
#include "JPEGDEC.h"
#include "progressive.h"
#include "PNGdec.h"

// Memory for the decoders comes from malloc, not from `new (std::nothrow)`: this toolchain is built without exceptions, and there
// libstdc++'s nothrow new calls the throwing one, which aborts the program when the memory is short. malloc says no and the
// picture fails with a reason instead.
#include <cstdlib>
#include <new>
template <class T> static T *fresh() { void *m = esphome::artpanel::pixelMemory(sizeof(T)); return m ? new (m) T : nullptr; }
template <class T> static void gone(T *p) { if (p) { p->~T(); free(p); } }
static uint8_t *bytes(size_t n) { return (uint8_t *) esphome::artpanel::pixelMemory(n); }
// The JPEG decoder is static (about 18 KB): a block of that size was often not to be had from the heap after a connection's 16 KB buffer
// had come and gone, with small things settled around the hole it left. Everything else a decode takes comes in blocks of 12 KB or less.
#ifndef ESP_PLATFORM
static JPEGDEC jpegDecoder;
#endif

namespace esphome {
namespace artpanel {

void (*decode_tick)() = nullptr;
static void tick() { if (decode_tick) decode_tick(); }

namespace {

/** What every decoder works with: the picture being shrunk, the frame for the sink, and the rows that arrive. */
struct Work {
  Shrink shrink; uint8_t frame[BYTES]; const Look *look; Decoded *out; uint8_t *row = nullptr; int rows = 0;
  FrameSink sink; void *user;
};

// ---- JPEG ----------------------------------------------------------------------------------------------------------------------

int32_t jpegRead(JPEGFILE *file, uint8_t *to, int32_t n) {
  const int got = static_cast<Window *>(file->fHandle)->read(file->iPos, to, n); if (got <= 0) return 0; file->iPos += got; return got;
}
int32_t jpegSeek(JPEGFILE *file, int32_t at) { file->iPos = at; return at; }
void jpegClose(void *) {}
int jpegDraw(JPEGDRAW *d) {
  Work &w = *static_cast<Work *>(d->pUser); const uint16_t *p = d->pPixels; uint8_t rgb[3 * 64];
  for (int y = 0; y < d->iHeight; y++) {
    for (int x0 = 0; x0 < d->iWidthUsed; x0 += 64) {
      const int n = d->iWidthUsed - x0 < 64 ? d->iWidthUsed - x0 : 64;
      for (int i = 0; i < n; i++) { const uint16_t c = p[y * d->iWidth + x0 + i]; rgb[i * 3] = (uint8_t) (((c >> 11) * 527 + 23) >> 6); rgb[i * 3 + 1] = (uint8_t) ((((c >> 5) & 63) * 259 + 33) >> 6); rgb[i * 3 + 2] = (uint8_t) (((c & 31) * 527 + 23) >> 6); }
      w.shrink.row(d->y + y, d->x + x0, rgb, n, 3);
    }
  }
  if (++w.rows % 16 == 0) tick();
  return 1;
}

bool decodeJpeg(Window &window, Work &w) {
  ProgressivePreview preview(window);
  if (preview.progressive()) {
    const bool ok = preview.decode(w.shrink, w.look->fit, tick);
    w.out->width = preview.width; w.out->height = preview.height; w.out->scale = 8;
    if (!ok && window.failed()) snprintf(w.out->why, sizeof w.out->why, "the picture stopped arriving");
    else if (!ok) snprintf(w.out->why, sizeof w.out->why, "JPEG %dx%d %02x/%02x scan %d at %d, blocks %d, end %02x",
                           preview.width, preview.height, preview.marker, preview.sampling, preview.components, preview.position(), preview.units, preview.terminator);
    return ok;
  }
#ifdef ESP_PLATFORM
  // Preserve internal RAM for Wi-Fi and TLS. The S3 has a separate PSRAM heap.
  JPEGDEC *jpeg = fresh<JPEGDEC>();
  if (!jpeg) { snprintf(w.out->why, sizeof w.out->why, "no memory for JPEG"); return false; }
#else
  JPEGDEC *jpeg = &jpegDecoder;
#endif
  bool ok = false;
  if (!jpeg->open(&window, (int) window.size(), jpegClose, jpegRead, jpegSeek, jpegDraw)) snprintf(w.out->why, sizeof w.out->why, "not a JPEG it can read (error %d)", jpeg->getLastError());
  else {
    const int width = jpeg->getWidth(), height = jpeg->getHeight(), least = width < height ? width : height;
    // As small as the decoder can make it while every LED still gets at least two of its pixels each way: an eighth of 640 is 80.
    int scale = 1; for (int s = 8; s > 1; s /= 2) if (least / s >= 64) { scale = s; break; }
    w.out->width = width; w.out->height = height; w.out->scale = scale;
    const int sw = (width + scale - 1) / scale, sh = (height + scale - 1) / scale;
    if (!w.shrink.begin(sw, sh, w.look->fit)) snprintf(w.out->why, sizeof w.out->why, "too large: %dx%d", width, height);
    else {
      jpeg->setUserPointer(&w); jpeg->setPixelType(RGB565_LITTLE_ENDIAN);
      const int options = scale == 8 ? JPEG_SCALE_EIGHTH : scale == 4 ? JPEG_SCALE_QUARTER : scale == 2 ? JPEG_SCALE_HALF : 0;
      if (!jpeg->decode(0, 0, options)) snprintf(w.out->why, sizeof w.out->why, window.failed() ? "the picture stopped arriving" : "it does not decode (error %d; a progressive JPEG?)", jpeg->getLastError());
      else ok = true;
    }
    jpeg->close();
  }
#ifdef ESP_PLATFORM
  gone(jpeg);
#endif
  return ok;
}

// ---- PNG -----------------------------------------------------------------------------------------------------------------------

Window *pngWindow;
void *pngOpen(const char *, int32_t *size) { *size = (int32_t) pngWindow->size(); return pngWindow; }
void pngClose(void *) {}
int32_t pngRead(PNGFILE *file, uint8_t *to, int32_t n) {
  const int got = static_cast<Window *>(file->fHandle)->read(file->iPos, to, n); if (got <= 0) return 0; file->iPos += got; return got;
}
int32_t pngSeek(PNGFILE *file, int32_t at) { file->iPos = at; return at; }
void pngDraw(PNGDRAW *d) {
  Work &w = *static_cast<Work *>(d->pUser); uint8_t *out = w.row; const uint8_t *s = d->pPixels; const int bits = d->iBpp;
  // A sample of `bits` bits at position i of the line, as 0..255.
  const auto sample = [&](int i) -> int {
    if (bits == 8) return s[i];
    if (bits == 16) return s[i * 2];
    const int per = 8 / bits, v = s[i / per] >> ((per - 1 - i % per) * bits) & ((1 << bits) - 1); return v * 255 / ((1 << bits) - 1);
  };
  const auto index = [&](int i) -> int { if (bits == 8) return s[i]; const int per = 8 / bits; return s[i / per] >> ((per - 1 - i % per) * bits) & ((1 << bits) - 1); };
  for (int x = 0; x < d->iWidth; x++) {
    uint8_t *p = out + x * 4;
    switch (d->iPixelType) {
      case PNG_PIXEL_GRAYSCALE: p[0] = p[1] = p[2] = (uint8_t) sample(x); p[3] = 255; break;
      case PNG_PIXEL_TRUECOLOR: p[0] = (uint8_t) sample(x * 3); p[1] = (uint8_t) sample(x * 3 + 1); p[2] = (uint8_t) sample(x * 3 + 2); p[3] = 255; break;
      case PNG_PIXEL_INDEXED: { const int c = index(x); p[0] = d->pPalette[c * 3]; p[1] = d->pPalette[c * 3 + 1]; p[2] = d->pPalette[c * 3 + 2]; p[3] = d->iHasAlpha ? d->pPalette[768 + c] : 255; break; }
      case PNG_PIXEL_GRAY_ALPHA: p[0] = p[1] = p[2] = (uint8_t) sample(x * 2); p[3] = (uint8_t) sample(x * 2 + 1); break;
      default: p[0] = (uint8_t) sample(x * 4); p[1] = (uint8_t) sample(x * 4 + 1); p[2] = (uint8_t) sample(x * 4 + 2); p[3] = (uint8_t) sample(x * 4 + 3); break;
    }
  }
  w.shrink.row(d->y, 0, out, d->iWidth, 4);
  if (++w.rows % 16 == 0) tick();
}

bool decodePng(Window &window, Work &w) {
  PNG *png = fresh<PNG>(); if (!png) { snprintf(w.out->why, sizeof w.out->why, "no memory for the PNG decoder (%u bytes)", (unsigned) sizeof(PNG)); return false; }
  w.out->memory += sizeof(PNG); bool ok = false; pngWindow = &window;
  if (png->open("", pngOpen, pngClose, pngRead, pngSeek, pngDraw) != PNG_SUCCESS) snprintf(w.out->why, sizeof w.out->why, "not a PNG it can read (error %d)", png->getLastError());
  else {
    w.out->width = png->getWidth(); w.out->height = png->getHeight();
    if (png->isInterlaced()) snprintf(w.out->why, sizeof w.out->why, "an interlaced PNG is not supported");
    else if (!w.shrink.begin(w.out->width, w.out->height, w.look->fit) || !(w.row = bytes((size_t) w.out->width * 4))) snprintf(w.out->why, sizeof w.out->why, "too large: %dx%d", w.out->width, w.out->height);
    else {
      w.out->memory += w.out->width * 4;
      if (png->decode(&w, 0) != PNG_SUCCESS) snprintf(w.out->why, sizeof w.out->why, window.failed() ? "the picture stopped arriving" : "it does not decode (error %d)", png->getLastError());
      else ok = true;
    }
    png->close();
  }
  free(w.row); w.row = nullptr; gone(png); return ok;
}

// ---- GIF -----------------------------------------------------------------------------------------------------------------------

/** Reads a GIF byte by byte from the window. */
struct Bytes {
  Window &window; long at = 0; uint8_t buf[256]; int have = 0, next = 0; bool bad = false;
  explicit Bytes(Window &w) : window(w) {}
  int get() {
    if (next == have) { have = window.read(at, buf, sizeof buf); if (have <= 0) { bad = true; have = next = 0; return 0; } at += have; next = 0; }
    return buf[next++];
  }
  int word() { const int a = get(); return a | get() << 8; }
  void skip(int n) { while (n-- > 0 && !bad) get(); }
  /** Skips sub-blocks up to and with the empty one. */
  void skipBlocks() { for (int n; !bad && (n = get()) != 0;) skip(n); }
};

/** The table of codes of one frame's LZW stream (GIF's own variant), decoding into pixels that are handed on row by row. */
struct Lzw {
  uint16_t prefix[4096]; uint8_t suffix[4096], stack[4097];
};

bool decodeGif(Window &window, Work &w) {
  Bytes in(window); in.skip(6);
  const int sw = in.word(), sh = in.word(), flags = in.get(); in.get(); in.get();
  w.out->width = sw; w.out->height = sh;
  if (in.bad || sw <= 0 || sh <= 0 || sw > Shrink::MOST || sh > Shrink::MOST) { snprintf(w.out->why, sizeof w.out->why, "not a GIF it can read (%dx%d)", sw, sh); return false; }
  uint8_t global[768]; int globalCount = 0;
  if (flags & 0x80) { globalCount = 2 << (flags & 7); for (int i = 0; i < globalCount * 3; i++) global[i] = (uint8_t) in.get(); }
  // The table of codes, one row of the frame, and the canvas the frames are laid on (and the one before, for frames that ask to be undone).
  Lzw *lzw = fresh<Lzw>(); uint8_t *indices = bytes(sw), *rgba = bytes((size_t) sw * 4), *canvas = bytes(2 * BYTES);
  bool ok = lzw && indices && rgba && canvas; if (!ok) snprintf(w.out->why, sizeof w.out->why, "no memory for the GIF decoder");
  w.out->memory += sizeof(Lzw) + sw * 5 + 2 * BYTES;
  uint8_t *const under = canvas, *const previous = canvas + BYTES;
  if (ok) for (int i = 0; i < W * H; i++) memcpy(under + i * 3, w.look->background, 3);
  int delay = 0, transparent = -1, dispose = 0, frames = 0; bool stop = false;
  while (ok && !in.bad && !stop) {
    const int block = in.get();
    if (block == 0x3b || in.bad) break;  // the end
    if (block == 0x21) {
      const int label = in.get();
      if (label == 0xf9) { const int n = in.get(); const int f = in.get(); delay = in.word() * 10; const int t = in.get(); in.skip(n - 4); in.skipBlocks(); dispose = f >> 2 & 7; transparent = f & 1 ? t : -1; }
      else in.skipBlocks();
      continue;
    }
    if (block != 0x2c) { if (!frames) { snprintf(w.out->why, sizeof w.out->why, "a broken GIF (block %02x)", block); ok = false; } break; }
    const int fx = in.word(), fy = in.word(), fw = in.word(), fh = in.word(), f = in.get(); uint8_t own[768]; const uint8_t *palette = global; int colors = globalCount;
    if (f & 0x80) { colors = 2 << (f & 7); for (int i = 0; i < colors * 3; i++) own[i] = (uint8_t) in.get(); palette = own; }
    const bool interlaced = f & 0x40; const int least = in.get();
    if (in.bad || least < 2 || least > 11 || fw <= 0 || fh <= 0) { if (!frames) { snprintf(w.out->why, sizeof w.out->why, "a broken GIF frame"); ok = false; } break; }
    w.shrink.begin(sw, sh, w.look->fit); if (dispose == 3) memcpy(previous, under, BYTES);
    // LZW, read in sub-blocks; every finished row of indices goes to the shrink at once.
    const int clear = 1 << least, end = clear + 1; int size = least + 1, next = end + 1, old = -1; uint8_t first = 0;
    uint32_t bits = 0; int count = 0, left = 0, x = 0, row = 0, pass = 0; bool done = false;
    int y = 0;
    const auto emitRow = [&]() {
      for (int i = 0; i < fw && fx + i < sw; i++) {
        const int c = indices[i]; uint8_t *p = rgba + i * 4;
        if (c == transparent || c >= colors) { p[0] = p[1] = p[2] = p[3] = 0; } else { p[0] = palette[c * 3]; p[1] = palette[c * 3 + 1]; p[2] = palette[c * 3 + 2]; p[3] = 255; }
      }
      if (fy + y < sh) w.shrink.row(fy + y, fx, rgba, fw + fx > sw ? sw - fx : fw, 4);
      // The next row: in order, or in the four passes of an interlaced frame.
      if (!interlaced) y++;
      else { static const int STEP[4] = {8, 8, 4, 2}, START[4] = {0, 4, 2, 1}; y += STEP[pass]; while (y >= fh && pass < 3) { pass++; y = START[pass]; } }
      if (++row % 16 == 0) tick();
    };
    const auto put = [&](uint8_t v) { if (row >= fh) return; if (x < fw && x < sw) indices[x] = v; if (++x == fw) { x = 0; emitRow(); } };
    while (!done && !in.bad) {
      if (!left) { left = in.get(); if (!left) break; }
      bits |= (uint32_t) in.get() << count; count += 8; left--;
      while (count >= size && !done) {
        const int code = bits & ((1 << size) - 1); bits >>= size; count -= size;
        if (code == clear) { size = least + 1; next = end + 1; old = -1; continue; }
        if (code == end) { done = true; break; }
        int c = code, n = 0;
        if (old < 0) { if (code >= clear) { done = true; break; } first = (uint8_t) code; put(first); old = code; continue; }
        if (code >= next) { if (code > next) { done = true; break; } lzw->stack[n++] = first; c = old; }
        while (c >= clear && n < 4096) { lzw->stack[n++] = lzw->suffix[c]; c = lzw->prefix[c]; }
        first = (uint8_t) c; lzw->stack[n++] = first;
        while (n) put(lzw->stack[--n]);
        if (next < 4096) { lzw->prefix[next] = (uint16_t) old; lzw->suffix[next] = first; next++; if (next == 1 << size && size < 12) size++; }
        old = code;
      }
    }
    if (!done) in.skipBlocks(); else { for (int n; !in.bad && (n = in.get()) != 0;) in.skip(n); }
    // The frame over what was there; then what stays for the next frame.
    w.shrink.finish(w.frame, w.look->tune, w.look->background, under);
    frames++; w.out->frames = frames;
    const uint32_t ms = delay < 20 ? 100 : (uint32_t) delay;  // as browsers do: 0 and 10 ms mean "as fast as it was meant", which is 100 ms
    if (!w.sink(w.user, w.frame, ms, frames - 1) || frames >= w.look->frames) stop = true;
    if (dispose == 2) {  // back to the background where the frame was
      for (int i = 0; i < W * H; i++) {
        const float share = w.shrink.share(i % W, i / W, fx, fy, fw, fh);  // the part of this LED that lies in the frame's rectangle
        for (int k = 0; k < 3; k++) under[i * 3 + k] = (uint8_t) lroundf(w.frame[i * 3 + k] * (1 - share) + w.look->background[k] * share);
      }
    } else if (dispose == 3) memcpy(under, previous, BYTES);
    else memcpy(under, w.frame, BYTES);
    transparent = -1; dispose = 0; delay = 0;
  }
  gone(lzw); free(indices); free(rgba); free(canvas);
  return ok && frames > 0;
}

}  // namespace


Decoded decodePicture(Window &window, const Look &look, FrameSink sink, void *user) {
  Decoded out; uint8_t head[8] = {0}; const int n = window.read(0, head, sizeof head); out.kind = sniff(head, n);
  Work *w = fresh<Work>();
  if (!w) { snprintf(out.why, sizeof out.why, "no memory to shrink a picture (%u bytes)", (unsigned) sizeof(Work)); return out; }
  w->look = &look; w->out = &out; w->sink = sink; w->user = user;
  bool ok = false;
  switch (out.kind) {
    case Kind::JPEG: ok = decodeJpeg(window, *w); break;
    case Kind::PNG: ok = decodePng(window, *w); break;
    case Kind::GIF: ok = decodeGif(window, *w); break;
    default: snprintf(out.why, sizeof out.why, n <= 0 ? "nothing arrived" : "not a JPEG, PNG or GIF");
  }
  if (ok && out.kind != Kind::GIF) { w->shrink.finish(w->frame, look.tune, look.background); out.frames = 1; sink(user, w->frame, 0, 0); }
  out.ok = ok; gone(w); return out;
}

}  // namespace artpanel
}  // namespace esphome
