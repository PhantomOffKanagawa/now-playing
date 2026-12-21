# To do

What is worth doing next, in the order it would probably be done. Each item says what it is for and what it costs. Done items leave the list
(the release notes and git history keep them).

## Faster covers from Spotify

A new track shows its cover about 4 s after the change. The poll already runs 0.7 s after the expected end of a track (`Schedule::after` in
`firmware/components/artpanel/spotify.h`); nearly all of the 4 s is the TLS handshake with Spotify's picture server (`i.scdn.co`), whose
ECDSA P-384 certificate chain the RP2040 checks slowly, and which does not resume sessions.

1. **Skip the certificate check for covers only.** Keep the check for the API connection, which carries the token; fetch the picture with
   `setInsecure()`. Saves about 2 s per cover. Risk: somebody on the network path could put another picture in place of the cover, and
   nothing more. One hour: `fetch.cpp` (the `spotify` branch in CONNECT), a line in `docs/SPOTIFY.md` and `docs/ARCHITECTURE.md`.
2. **Fetch the next cover before the track ends.** Near the end of a track ask `GET /v1/me/player/queue`, take the first item's 64-pixel
   cover, decode it into a second frame (3 KB) and swap at the change: the new cover shows at once. The answer is large (tens of KB, every
   queued track whole) but the parser streams. About a day: `spotify.cpp` (a QUEUE job and parser), `artpanel.cpp` (a second frame and the
   swap), tests for the parser in `test/core.cpp`.

## Spotify setup with fewer steps

- **A client ID baked into a build.** One Spotify app serves up to five listeners (User Management). `npm run esphome -- --spotify-client <id>`
  and the same for the site: for a gift, the receiver presses Sign in and hands the panel the result, without the developer dashboard.
  Half a day.
- **A pairing code instead of USB or pasting.** The panel shows a six-letter code on its LEDs; the site encrypts the sign-in with it and
  leaves it at a small relay (a Cloudflare Worker or a pod on the cluster); the panel polls the relay for ten minutes and takes it. Setup
  becomes: press Sign in, type the code off the LEDs. About a day, and a service to keep.

## The setup site

- **One-click install when the firmware is downloadable without signing in** (GitHub, public): the page fetches the `.uf2` itself and
  writes it to the `RPI-RP2` drive the owner picks once (File System Access API, Chrome and Edge; the drive handle can be remembered).
  Dropped from 0.3.0 because a private repository blocks the fetch. Half a day: `site/src/uf2.js` from git history (0.2.x), a step 3 variant.

## Memory

The panel runs with about 53 KB free, 23 KB while the connection to Spotify's API is open (`docs/ARCHITECTURE.md`, "Memory"). Watch the
sensor "Least memory free" in Home Assistant over a few days; under 10 KB something has to give. Candidates, in order: the API connection's
16 KB read buffer (Spotify's records would have to be smaller; `market=from_token` shortens the answers by the `available_markets` lists),
the web server, the 3 KB frame buffers that are static (`api.cpp`, `artpanel.cpp`).

## Other boards

**Adafruit Matrix Portal S3** (ESP32-S3, 2 MB PSRAM, HUB75): no memory fight, hardware TLS, ESPHome supports it, 64×64 panels. Needs a
HUB75 driver in `board.h`'s terms (ESPHome's HUB75 components on ESP32-HUB75-MatrixPanel-DMA), the ESP32 forms of `rp2040.getFreeHeap()`,
BearSSL (`WiFiClientSecure`, roots, the second stack) and LittleFS, and a 64-pixel layout of the clock faces and words (`W`, `H`, `BYTES`
are 32 today). Two to four days. **Pimoroni Interstate 75 W** (RP2350, HUB75) keeps the arduino-pico code path but the same tight RAM.
