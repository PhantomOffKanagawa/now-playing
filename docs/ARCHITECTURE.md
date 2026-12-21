# How Now Playing works

## Two cores

The RP2040 has two cores, and they never wait for each other.

- **The second core** draws, about 60 times a second: it takes the newest scene and pictures, renders them (`Screen` in `screen.h`), fades
  between them in linear light, and sends the result to the LEDs through Pimoroni's driver. It also reads the keys and the light sensor.
  Its loop is `Panel::turn()` in `panel.cpp`; nothing in it touches the network, the flash or ESPHome.
- **The first core** runs ESPHome: Wi-Fi, the API to Home Assistant, the web server, and everything this firmware adds (`artpanel.cpp`).
  It fetches and decodes covers in steps between ESPHome's other work (`fetch.cpp`).

They hand things over without locks, because the Cortex-M0+ has no atomic instructions: a mailbox for a new picture (one writer, one reader,
a barrier between writing the picture and raising the flag), a sequence counter around the scene, and a ring of 16 entries for keys. A cover
that arrives while the second core has not taken the last one simply waits one pass of the loop.

A watchdog on the first core restarts the panel when the picture has not changed for 15 seconds (not while an update is written), and counts
it in the sensor "Restarts after standing still".

## Following players (`sources.cpp`)

ESPHome can subscribe to the state and attributes of any entity in Home Assistant, but it fixes the entity ID when it is built. Here the panel
subscribes once for each player it is given (up to four, `MAX_PLAYERS`), to `state`, `media_title`, `media_artist`, `media_album_name`,
`entity_picture`, `media_position`, `media_position_updated_at`, `media_duration`, `volume_level` and `app_name`, all with a buffer of the
panel's own as their entity ID. When other players are chosen, the buffers get the new IDs (a place no longer used gets an ID that no entity
has), ESPHome's stored lengths are updated, and every connected Home Assistant is sent the panel's subscriptions again; Home Assistant takes a
new subscription at any time. Each player has a `Media` of its own; `shown_slot()` picks the one that plays and started last, else the one
active last. Home Assistant sends an attribute only when it changes, `None` when it went away, and nothing for one that is missing when the
subscription starts; the panel clears everything when the players change. A player that plays without a title or a cover for ten seconds is
named as such in **Now playing**: a voice assistant's own speaker does that, and its Music Assistant player is the one to follow.

Two details reach into ESPHome's classes from outside (the one way C++ allows to name a private member): the API connection's index of the next
subscription to send, and four members of the Wi-Fi component for the panel's own network. Both hold for ESPHome 2026.12.1, which the build pins.

## Spotify (`spotify.cpp`)

A second source beside Home Assistant's players, with its own `Media`. `ArtPanel::now()` is the one that is shown (the select Source), and
everything after it (covers, title, progress, the screens) does not know which it is. Requests are one TLS connection each, never at the
same time as a cover's download. The sign-in is the setup site's work; the panel gets its result through the entity **Spotify sign-in**.
Details: [SPOTIFY.md](SPOTIFY.md).

## A cover, from the player to the LEDs

1. `entity_picture` changes. The address is made whole (`coverAddress()` in `media.h`): a relative one gets the Home Assistant address in
   front (`home_assistant_base()`: the setting, or while it is empty, `http://<where Home Assistant connects from>:8123`), and Music
   Assistant's image proxy is asked for `size=160&fmt=jpeg`. The token in Home Assistant's proxy address is left out when the
   panel compares addresses, so the same cover is not fetched twice.
2. `fetch.cpp` checks that there is memory for it, connects (plain, or TLS without certificate checks when the address is HTTPS), and sends
   the request. It then waits for the head of the answer without blocking (redirects are followed, chunked bodies are taken apart in place).
3. The body flows into a **window** of 12 KB (`Window` in `stream.h`) while ESPHome goes on. A cover of Music Assistant (5 to 10 KB) is all
   there before decoding begins. Once the window is full or the body complete, the picture is decoded in one go; whatever did not fit is read
   from the network as the decoder needs it, while the window slides along and keeps 2 KB behind for decoders that step back.
4. The decoder (`decode.cpp`) is chosen by the first bytes: JPEGDEC with its built-in scaling (1/2, 1/4 or 1/8, as long as the short side
   stays at 64 pixels or more), PNGdec for PNG, and a GIF decoder of this project (LZW, interlacing, transparency, disposal, frame delays).
   Rows go into `Shrink` (`color.h`), which adds each pixel to the LEDs it covers, weighted by exactly the area it covers, in linear light
   (12 bits). Crop, fit or stretch decide which part of a picture that is not square fills the LEDs.
5. The sums become colors: saturation (120% by default), a floor below which the LEDs stay dark (their dimmest steps flicker), white balance
   (the Cosmic Unicorn's white is a little blue), then back to sRGB. An accent color is taken from the brightest saturated parts, for the clock and the bar.
6. The picture goes into the mailbox; the second core fades to it.

What is logged for each picture: the kind, size and scale, the bytes, the milliseconds, and free memory before, at the least, and after. The
same line is the sensor "Last picture".

## The idle picture

A picture or GIF for when nothing plays is decoded once, frame by frame, into a file in LittleFS (`/idle`: `NPI1`, then for each frame its delay
in milliseconds and 3072 bytes of LEDs), at most 48 frames (147 KB). It is written to `/idle.new` and renamed when complete, so a picture
that fails leaves the old one. The first core reads one frame at a time and hands it over.

## Deciding what to show

`decide()` in `screen.h` turns the state (playing, paused, a cover or not, an idle picture or not, a pushed picture, night) and the settings into a
scene: a base (cover, idle picture, clock, dark), a clock over it or not, a level, and the progress. It is pure and tested case by case.
Night is by the clock (minutes of the day, across midnight), by the room's light (with 3 points of hysteresis), or both. Auto brightness maps
the room's light, on the eye's scale, to between the least brightness and the light's own.

## Settings

Every setting is kept by name in a small text file (`/settings`, `settings.h`), written a few seconds after the last change, through a second
file and a rename. Only what differs from the usual is kept, so a newer version's usual applies to what was never touched. ESPHome itself
keeps only Wi-Fi and the key of Home Assistant. Every setting is an entity (`panel.yaml`), shown on ESPHome's web page, and readable and
writable over the cable ([USB.md](USB.md)).

## Memory

Measured by the build (`build/size.json`, `arm-none-eabi-size`) and on this computer with the panel's own decoders (`npm test` prints them):

| What | Bytes |
|---|---|
| RAM taken before the start (data + bss), of 256 KB (plus 8 KB for the stacks) | 154,496 (data 12,032, bss 142,464) |
| of which: the panel object (pictures for both cores, the screen, the settings) | 24,896 |
| of which: lwIP's buffers and heap | 60,917 |
| of which: Pimoroni's driver (the LEDs' bit planes) | 17,668 |
| Window for a download | 12,288 |
| Decoding a JPEG of any size (`Shrink` 16 KB, the frame, JPEGDEC 18 KB) | 37,408 |
| Decoding a PNG (PNGdec holds zlib's 32 KB window) | 67,784 to 68,264 |
| Decoding a GIF (two canvases for disposal, the LZW tables) | 42,394 (64x64) to 42,574 (100x100) |
| A TLS connection (BearSSL, measured in the sister project Tidepool) | about 27,500 |
| Spotify while it asks (`SpotifyLink`, the JSON reader, the roots parsed for checking) | about 4,000 besides the connection; nothing between requests |
| Program (flash), of 1,020 KB | 921,960 |
| An update (compressed), of 704 KB | 620,533 |

So about 100 KB are left for the heap before ESPHome connects; Wi-Fi, the API connection to Home Assistant and the web server take part of
that at run time. What is left is tight for an encrypted connection and a picture at once, and the heap breaks into pieces when large
blocks come and go, so the memory of the picture path is arranged (`fetch.cpp`, `decode.cpp`, `spotify.cpp`, `stack_thunk.cpp`):

- BearSSL runs on a second stack: `stack_thunk.cpp` is our copy of the core's, static and 8 KB instead of 6400 bytes. Checking the ECDSA
  P-384 chain of Spotify's picture servers takes 6.4 KB and overflowed the core's, which spoilt the heap next to it; and a block that size
  taken and given back with every connection left the heap in pieces.
- JPEGDEC (18 KB) is static: a block that size was often not to be had after a connection's 16 KB buffer had come and gone, with small
  things settled around the hole it left. The shrink's sums are two blocks of 12 and 4 KB, taken at the first picture and kept.
- The connection to Spotify's API (25 KB) is kept open from one poll to the next while something plays or is paused (HTTP keep-alive),
  instead of coming and going every 3 s; it is closed when nothing plays, and before a cover is fetched, for its memory.
- A cover takes its 8 KB window before its connection; the connection to Spotify's picture servers reads with a 6 KB buffer (their records
  are small, the API's are 16 KB) and is closed before the decoder starts when the picture is all in the window, as Spotify's 64-pixel
  covers (2 to 6 KB) are. Over HTTP the decoder runs beside the connection.
- The firmware checks before each download (36 KB for plain HTTP, 51 KB for Spotify's picture servers, 61 KB for other HTTPS) and says
  "only N KB of memory free" instead of trying; a cover that failed for memory is tried again after 15 s; a PNG that does not fit fails
  with "no memory for the PNG decoder".

A running panel has about 53 KB free with the API connection closed and 23 KB with it open; a cover leaves 26 KB at the tightest. The
log says what every picture and connection took ("memory free N KB before, N least, N after", "TLS stack used N of M bytes").
The decoders take their memory with malloc, never `new (std::nothrow)`: built without
exceptions, this toolchain's nothrow new aborts when memory is short, and the panel rebooted on every picture that did not fit.
ESPHome's and the Arduino core's own `new` abort the same way, so the panel needs headroom beside every connection.
The panel logs its free memory at the start, once a minute and with every picture, and reports it as the sensors "Memory free" and "Least memory free". Look at those first if
covers fail.

## Flash

2 MB: the program (up to 1,020 KB), then LittleFS (1,024 KB) with the settings, the idle picture (twice while it is replaced) and room for a
compressed update of up to 704 KB. Never change this split once panels are out: a store that begins elsewhere is an empty one.

## Files

| Where | What |
|---|---|
| `firmware/panel.yaml` | ESPHome: entities, the API, updates, Wi-Fi, scripts for the keys |
| `firmware/components/artpanel/` | The component. `panel.*`, `screen.h`, `color.h`, `font.h`, `decode.*`, `stream.h`, `media.h`, `settings.h`, `hotspot.h`, `usb.h`, `verify.h`, `spotify.h` compile on a computer too and are tested there; `artpanel.*`, `fetch.*`, `sources.cpp`, `spotify.cpp`, `api.cpp`, `portal.*`, `usb_port.cpp`, `verify.cpp` and `board_cosmic_unicorn.cpp` need the chip |
| `scripts/esphome.mjs` | Fetches ESPHome and Pimoroni's repository in fixed versions, stages everything in `firmware/gen`, builds, signs, checks |
| `tools/preview.cpp` | The preview: the panel's code on this computer, writing a PNG |
| `site/` | The setup site (`npm run site`): install, Wi-Fi, settings, log, Spotify's callback page |
| `test/` | `npm test`: the firmware's code on this computer, signatures, the preview, and agreements between files |
