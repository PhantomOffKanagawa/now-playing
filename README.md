<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/media/wordmark-dark.png">
    <img src="docs/media/wordmark-light.png" alt="Now Playing" width="520">
  </picture>
</p>

<p align="center">
  <a href="https://nowplaying.spooo.ky/"><img src="docs/media/banner.png" alt="The panel three ways: a cover with the title passing along the bottom, the same cover paused with the time over it, and the clock alone" width="100%"></a>
</p>

<p align="center">
  Album art and clocks for Cosmic Unicorn (32 × 32) and MatrixPortal S3 (64 × 64), with Home Assistant or Spotify.
</p>

<p align="center">
  <a href="https://nowplaying.spooo.ky/"><img src="docs/media/btn-what.png" alt="What it is" width="200"></a>
  <a href="https://nowplaying.spooo.ky/install/"><img src="docs/media/btn-install.png" alt="Install it" width="200"></a>
  <a href="docs/SPOTIFY.md"><img src="docs/media/btn-spotify.png" alt="Spotify" width="200"></a>
</p>

<p align="center"><a href="https://github.com/PhantomOffKanagawa/now-playing/releases/latest"><img src="https://img.shields.io/github/v/release/PhantomOffKanagawa/now-playing?label=release&style=flat-square&labelColor=0d343a&color=45b5c4" alt="Latest release"></a> <a href="https://github.com/PhantomOffKanagawa/now-playing/actions/workflows/test.yml"><img src="https://img.shields.io/github/actions/workflow/status/PhantomOffKanagawa/now-playing/test.yml?branch=main&label=tests&style=flat-square&labelColor=0d343a" alt="Tests"></a> <a href="https://esphome.io/"><img src="https://img.shields.io/badge/ESPHome-2026.12-0d343a?style=flat-square" alt="ESPHome 2026.12"></a> <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-0d343a?style=flat-square" alt="MIT license"></a></p>

Now Playing follows any media player of Home Assistant, or Spotify directly, fetches the cover, resizes it to the LED grid on the panel itself
and fades it in. When nothing plays it shows a clock, a picture or an animation of your own, or nothing. One file to install, no app, and
the panel keeps itself up to date.

Not made by or affiliated with Spotify or Pimoroni.

## Install

Choose your board on the [install page](https://nowplaying.spooo.ky/install/). Version 0.5.0 adds the native ESPHome **Panel** camera and matching clock previews for both displays.

**MatrixPortal S3** · [Open the 64 × 64 guide](https://nowplaying.spooo.ky/install/?board=matrix_portal_s3). Use `now-playing-matrix-portal-s3.factory.bin` with ESPHome Web for the first installation. See [wiring and controls](docs/MATRIX-S3.md), then follow steps 3 and 4 below.

**Cosmic Unicorn**

1. **Download** `now-playing-cosmic-unicorn.uf2` from the [latest release](https://github.com/PhantomOffKanagawa/now-playing/releases/latest).
2. **Hold BOOTSEL** on the back of the panel's Pico W while you plug in the USB cable. A drive called `RPI-RP2` appears; **drag the file onto it.**
   The panel restarts with Now Playing.
3. **Wi-Fi.** On the [install page](https://nowplaying.spooo.ky/install/) with the panel still on the cable, in Chrome or
   Edge; or join the network **Now Playing** that the panel opens (its LEDs show the password and a QR code that joins it) and choose your
   network on the page that opens.
4. **Home Assistant** finds the panel by itself (Settings > Devices & services > Discovered: ESPHome). Add it; it asks which player to follow.
   **Or Spotify:** the install page's Spotify step, or [docs/SPOTIFY.md](docs/SPOTIFY.md).

From then on the panel looks at the newest release every six hours and offers it in Home Assistant as the entity **Update**, with an
Install button. Updates are signed; the panel takes nothing else from the internet ([docs/UPDATES.md](docs/UPDATES.md)). The install page
also shows the panel's log and every setting over the cable, and what it says about itself: its version, address, Wi-Fi, memory and Spotify.

**For the 32 × 32 build**, use a [Pimoroni Cosmic Unicorn](https://shop.pimoroni.com/products/space-unicorns?variant=40842632953939) (32 × 32 RGB LEDs,
Raspberry Pi Pico W, a light sensor and nine keys; nothing is soldered), a USB cable for the first install and for power, and a 2.4 GHz
Wi-Fi network with Home Assistant on it, or a Spotify account (Premium for the account that makes the Spotify app).

## What it does

| | |
| --- | --- |
| **Any player** | Spotify, Sonos, Music Assistant, Plex, a TV, a Cast device: anything Home Assistant shows as a `media_player` with a picture. Up to four at once; the one that plays is shown. Chosen while the panel runs, in Home Assistant or on the panel's own page. |
| **Spotify without Home Assistant** | Sign in once on the install page with a Spotify app of your own, hand the panel the sign-in over USB or through Home Assistant, and the panel asks Spotify what plays; its keys control it. Or both: Spotify while it plays, Home Assistant's player otherwise. |
| **Covers decoded on the panel** | JPEG (decoded at 1/2, 1/4 or 1/8 of its size while it is read), PNG and GIF, shrunk by area in linear light and tuned for LEDs (saturation, a floor for the dimmest steps, white balance), on a chip with 264 KB of memory. The LEDs keep moving while a cover loads. |
| **Clock faces** | Choose from 21 faces for idle and over the cover, including [Prism, Sunset and Disco](docs/media/retro-clocks.png), digital and analog clocks, and [11 illustrated faces](docs/media/clock-gallery.png). |
| **Clock layout** | Every face has an original design plus [Large, Stacked, Bar and With date](docs/media/clock-layouts.png). Idle and cover layouts are independent. |
| **[Now Playing Card](dashboard/README.md)** | Preview and apply clock settings in Home Assistant. Daylight follows the Sun integration and Lunar shows the phase from the Moon integration. |
| **Idle screen** | The clock, a picture or animated GIF you upload (kept on the panel, up to 48 frames), the last cover dimmed, or dark. |
| **Title and progress** | Title and artist pass once along the bottom when the track changes, and a progress bar; both optional. |
| **Night and brightness** | Night mode by the clock, by the room's light (the panel's own sensor), or both: dim, a clock, or dark. Auto brightness follows the room. |
| **Nine keys** | A plays and pauses, B skips, C goes back, D shows the title; the volume keys change the player's volume and the brightness keys the panel's. Every key is also an event in Home Assistant, and a [blueprint](blueprints/now-playing-keys.yaml) maps them to anything. |
| **A local API** | Push a picture (now, or as the idle picture), show a picture from an address, set the brightness or choose the player: an [OpenAPI description](docs/openapi.json) and an upload page at `/image`. |
| **No app** | Wi-Fi over USB from a browser, or with the panel's own network and a QR code on its LEDs. Every setting is an entity in Home Assistant and on the panel's own web page. Holding both brightness keys erases everything after a countdown. |

## Now Playing Card

[Add Now Playing Card to Home Assistant Marketplace](https://my.home-assistant.io/redirect/marketplace_repository/?owner=PhantomOffKanagawa&repository=now-playing&category=plugin). Download the card, refresh your browser, then edit your dashboard and choose **Add card → Now Playing Card**. A single panel is detected automatically.

[Try all 21 faces in your browser](https://nowplaying.spooo.ky/#clocks) or [download Now Playing Card for Home Assistant](https://github.com/PhantomOffKanagawa/now-playing/releases/latest/download/now-playing-clock.js).

![Prism, Sunset and Disco rendered by the firmware](docs/media/retro-clocks.png)

Choose a face and layout for **Idle**, then switch to **Cover** to set a different clock over your music. For example, use Daylight with the date at idle and a narrow Lunar bar over album art. The bar moves up one LED when playback progress is enabled. Now Playing Card groups the large, stacked, bar and corner designs under **Classic**.

![Daylight in Large, Stacked, Bar and With date layouts](docs/media/clock-layouts.png)

The card shows what the panel is playing alongside a snapshot of its LEDs. The separate clock preview lets you try changes before you select **Apply to panel**. Display settings include brightness, saturation, crossfade, cover fit, titles and progress.

[Set up the card and camera](dashboard/README.md) with firmware 0.4.0 or later. The card is optional. You can still use the ESPHome entities directly.

## Home Assistant

**Choose the players.** In Now Playing Card, open **Players & Spotify → Media players**, search or filter by Music Assistant, and choose **Save**. You can also change the playback source or [connect Spotify directly](dashboard/README.md#players--spotify). For manual setup, enter up to four `media_player` entities separated by spaces. If several are playing, the panel shows the one that started most recently. The playback and volume keys target only the displayed player.
You can set the player list in any of these ways:

- In Home Assistant, on the panel's device page: the text **Media player**, such as `media_player.living_room media_player.kitchen`. (When the
  panel is added, Home Assistant also asks for it on a page of its own.)
- On the panel's web page (its address in a browser), under Text.
- With the local API: `curl -X POST "http://<panel>/api/player?entity=media_player.living_room"`.
- In an automation, with the action `text.set_value` on `text.now_playing_media_player`.

The panel subscribes to each player's state and attributes as soon as it is set, and to new ones whenever they change, without restarting.
A voice assistant's own speaker (such as `media_player.kitchen_voice_assistant_media_player`) reports only whether it plays, without a title or
a cover: follow the Music Assistant player for that speaker instead. The panel says so in **Now playing** when it meets such a player.

**The address of Home Assistant.** Covers of most players are served by Home Assistant itself, at an address without the computer in it
(`/api/media_player_proxy/media_player.x?token=...`). The panel takes Home Assistant to be where it connects to the panel from, at its usual
port: `http://<that address>:8123`. When that is not where Home Assistant answers (a proxy, HTTPS, another port, or a cluster whose connections
come from a node), write the right one into the text **Home Assistant address**, such as `http://192.168.1.10:8123`. Plain HTTP on your own
network is what the panel is made for; HTTPS works when there is memory for it, without checking the certificate. Covers from Music Assistant
come from its image proxy, which the panel asks for 160 pixels as JPEG instead of the whole picture: a few KB, decoded at once.

**Let the keys control the player.** For the keys A, B, C and the volume keys to act on the player, Home Assistant has to allow the panel to
perform actions: Settings > Devices & services > ESPHome > the panel > Configure > **Allow the device to perform Home Assistant actions**. The
switch **Keys control the player** on the panel turns this off; the keys then only send their events, for the
[blueprint](blueprints/now-playing-keys.yaml) or your own automations.

### Entities

| Entity | What it does |
|---|---|
| Panel (light) | On, off and brightness. |
| Media player, Home Assistant address (text) | What the panel follows (up to four players), and how it reaches Home Assistant (empty: guessed from where it connects from). |
| Clock background player (text) | Optional media player whose artwork appears behind the idle clock. Pick it under **Display settings → Clock → Background player** in the [card](dashboard/README.md#clock-background). |
| Show picture from address, Idle picture from address (text) | Shows the picture at an address now, or keeps it for when nothing plays. |
| When nothing plays, When paused, Clock face, Clock face over the cover, Clock layout, Clock layout over the cover, Clock backdrop, Clock color, Cover fit (select) | What the LEDs show, and how; the backdrop (a plate, an outline, a shadow) keeps the clock readable over a cover. |
| Night mode, At night, Night begins, Night ends, Night brightness, Night below room light | Night by the clock and/or the room's light. |
| Auto brightness, Least brightness | Darker in a dark room. |
| Title and artist, Progress bar, Clock over the cover, 24-hour clock, Crossfade, Color saturation (switch, number) | Details. |
| Source (select), Spotify client ID, Spotify sign-in (text), Check Spotify certificates (switch), Forget Spotify (button), Spotify (sensor) | Spotify without Home Assistant ([docs/SPOTIFY.md](docs/SPOTIFY.md)). Signing in is on the install page; the sign-in is handed over USB or pasted into **Spotify sign-in**. |
| Keys control the player, Local API (switch) | Whether the keys act on the player, and whether the panel answers the local API. |
| Key (event) | Every key of the panel: `play_pause`, `next`, `previous`, `show`, `sleep`, `brighter`, `darker`, `volume_up`, `volume_down`. |
| Now playing, Last picture, Room light, Memory free, Least memory free, Pictures per second, Wi-Fi signal (sensor) | What the panel is doing, including how much memory the last cover took. |
| Show title, Forget idle picture, Restart, Factory reset (button) | |
| Check for updates, Firmware check | Request a firmware check in Home Assistant and read the result or error under Diagnostics. Installation is separate. |
| Update, Update address, Updates are | Newer firmware from the Update address (a release's own address is built in), and whether updates are signed. |

## Local API

The panel answers on its own address in your network. There is no password, as for ESPHome's own page; the switch **Local API** turns it off.

```sh
curl http://<panel>/api/state                                                      # what it shows and follows (JSON)
curl -X POST --data-binary @cover.jpg "http://<panel>/api/image"                   # show a picture now (for "Show a pushed picture for", 30 s)
curl -X POST --data-binary @cat.gif "http://<panel>/api/image?target=idle"         # keep an animation for when nothing plays
curl -X POST "http://<panel>/api/url?url=http://example.com/a.png&seconds=0"       # show a picture until the next cover
curl -X POST "http://<panel>/api/clear?target=idle"                                # forget the idle picture
curl -X POST "http://<panel>/api/brightness?value=40"
curl -X POST "http://<panel>/api/player?entity=media_player.kitchen"
curl -o frame.png http://<panel>/api/frame.png                                     # Home Assistant Generic Camera still image
curl -o frame.bmp http://<panel>/api/frame.bmp                                     # what the LEDs show, 32x32 or 64x64
```

Pictures: JPEG (baseline or a first-scan preview for supported progressive images), PNG (8 bits per channel, not interlaced) or GIF, at most 96 KB when sent, any size when fetched from
an address. The whole description is [docs/openapi.json](docs/openapi.json), served by the panel at `/api/openapi.json`; `http://<panel>/image` is
a page to send a picture from a phone.

## Build and test

Linux or macOS with Node 20.11 or newer, git, Python 3 and g++. Run `npm install` once.

| Command | |
|---|---|
| `npm run matrix-s3` | Builds the [MatrixPortal S3 64 × 64 port](docs/MATRIX-S3.md) as separate factory and OTA binaries. |
| `npm run esphome` | Builds `build/now-playing-cosmic-unicorn.uf2` for USB and the files of an update. The first run fetches ESPHome 2026.12.1 with its compilers (about 1.4 GB) into `.tools/`; `ESPHOME_TOOLS=/path/to/esphome` reuses a copy with `venv/` and `pio/` in it. |
| `npm test` | The firmware's own code, compiled with g++ on this computer, the scripts and the site. |
| `npm run preview -- --image cover.jpg --out preview.png --state paused --time 21:07` | What the panel would show, drawn by its own code. Every option is at the top of [scripts/preview.mjs](scripts/preview.mjs). |
| `npm run site -- --serve` | Builds the site into `site/dist` and serves it on this computer. `--address https://example.com/now-playing/` builds it for where it will be served: the Spotify redirect URI is `<address>callback/`. |
| `npm run release` | Both firmware builds and the card, checked, in `build/release-<version>`. |
| `python3 scripts/media.py` | The pictures of this README and of the welcome page, from renders of the panel's own code. |

The tests run on GitHub for every push and pull request (`.github/workflows/test.yml`). When the version in `package.json` goes up on `main`, the [release workflow](.github/workflows/release.yml) runs the tests and waits for [owner approval](docs/UPDATES.md#making-a-release) before building, signing and publishing. The site deploys separately on GitHub Pages
(set Settings > Pages > Source to "GitHub Actions" once). The same workflows under `.forgejo/` serve a Forgejo of our own.

```
firmware/panel.yaml                 the ESPHome configuration: every entity, key and interval
firmware/components/artpanel/       the component: fetching (fetch.cpp), Spotify (spotify.cpp), decoding (decode.cpp), the picture (screen.h),
                                    what Home Assistant sees (artpanel.cpp), the local API (api.cpp), settings over USB (usb_port.cpp)
site/                               the welcome page, the install page and Spotify's callback page; every word in site/text.md
scripts/                            the build (esphome.mjs), releases (release.mjs), the preview, OTA over the local network (send.py), USB (usb.py)
test/                               node --test; core.cpp compiles the component's code with g++
docs/                               ARCHITECTURE, SPOTIFY, UPDATES, USB, the OpenAPI description, and the pictures above
```

## More

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how it works, memory, and what is measured.
- [docs/SPOTIFY.md](docs/SPOTIFY.md): Spotify without Home Assistant: what to do on Spotify's side, how signing in works, certificates and memory.
- [docs/UPDATES.md](docs/UPDATES.md): releases on GitHub and Forgejo, updates, signing.
- [docs/USB.md](docs/USB.md): settings over the cable.
- [TODO.md](TODO.md): what is worth doing next.
- [NOTICE.md](NOTICE.md): code by others that the firmware is built with.

## Thanks and notes

**Tidepool.** Now Playing is the sister of [Tidepool](https://github.com/PhantomOffKanagawa/tidepool), a pool of fish for the same panel,
and shares the shape of its setup site, its workflows and its way of keeping every word of the site in one file. [SlideTag
Studio](https://github.com/PhantomOffKanagawa/slidetag-studio) is the third of the family.

**How this was made.** Most of this code was written by AI. I steered it, tested it on a panel and reviewed much of it, but I have not read
every line. It works on my panel; the tests say what has been checked.

## License

MIT license, see [LICENSE](LICENSE). One file is not ours: `firmware/components/artpanel/stack_thunk.cpp` is arduino-pico's `StackThunk.cpp`
(LGPL 2.1, Earle F. Philhower, III) with a larger, static stack; its header says why. The firmware files that `npm run esphome` builds also
contain ESPHome (GPLv3) and other code from third parties ([NOTICE.md](NOTICE.md)); if you pass such a file on, the GPLv3 applies to it as a
whole. Spotify is a trademark of Spotify AB.
