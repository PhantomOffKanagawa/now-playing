# Now Playing

The cover of whatever is playing, on a 32x32 LED panel. Now Playing is ESPHome firmware for the Pimoroni Cosmic Unicorn: it follows any
media player of Home Assistant, or Spotify directly, fetches the cover, shrinks it to 32x32 on the panel itself, and shows it with a crossfade. When nothing plays
it shows a clock, a picture or an animation of your own, or nothing.

- **Any player.** Spotify, Sonos, Music Assistant, Plex, a TV, a Cast device: anything Home Assistant shows as a `media_player` with a picture.
  Up to four players at once: the one that plays is shown. They are chosen while the panel runs, in Home Assistant or on the panel's own
  page; there is nothing to rebuild.
- **Spotify without Home Assistant.** Sign in once on the setup site with a Spotify app of your own, hand the panel the sign-in over USB or
  through Home Assistant, and the panel asks Spotify what plays; its keys control it ([docs/SPOTIFY.md](docs/SPOTIFY.md)). Or both: Spotify
  while it plays, Home Assistant's player otherwise.
- **Covers decoded on the panel.** JPEG (decoded at 1/2, 1/4 or 1/8 of its size while it is read), PNG and GIF, shrunk by area in linear
  light and tuned for LEDs (saturation, a floor for the dimmest steps, white balance). The LEDs keep moving while a cover loads.
- **Clock faces.** Large digits with the day, the hour over the minutes, a ring of sixty dots, an analog face with marks or plain, a small clock
  in the corner, or a bar: as the idle screen, when paused, or over the cover, where a plate, an outline or a shadow keeps it readable.
- **Idle screen.** The clock, a picture or animated GIF you upload (kept on the panel, up to 48 frames), the last cover dimmed, or dark.
- **Title and artist** pass once along the bottom when the track changes (optional), and a **progress bar** (optional).
- **Night mode** by the clock, by the room's light (the panel's own light sensor), or both: dim, a clock, or dark. **Auto brightness**
  follows the room.
- **The panel's keys.** A plays and pauses, B skips, C goes back, D shows the title; the volume keys change the player's volume and the
  brightness keys the panel's. Every key is also an event in Home Assistant, and a [blueprint](blueprints/now-playing-keys.yaml) maps them to anything.
- **A local API** to push a picture (now, or as the idle picture), show a picture from an address, set the brightness or choose the player,
  with an [OpenAPI description](docs/openapi.json) and a small upload page at `/image`.
- **A setup site** ([site/](site/), `npm run site`): install, Wi-Fi and every setting over USB, the log, and the steps for Spotify and Home Assistant.
- **No app.** Wi-Fi over USB from a browser, or with the panel's own network and a QR code on its LEDs. Every setting is an entity in Home
  Assistant and on the panel's own web page. Holding both brightness keys erases everything after a countdown.
- **Updates** over Wi-Fi from Home Assistant, signed with your own key when you have one ([docs/UPDATES.md](docs/UPDATES.md)).

## Hardware

- A [Pimoroni Cosmic Unicorn](https://shop.pimoroni.com/products/space-unicorns?variant=40842632953939) (32x32 RGB LEDs, Raspberry Pi Pico W,
  264 KB of RAM, 2 MB of flash, a light sensor and nine keys).
- A USB cable for the first install, and a 2.4 GHz Wi-Fi network with Home Assistant on it, or a Spotify account (Premium for the
  account that makes the Spotify app, see [docs/SPOTIFY.md](docs/SPOTIFY.md)).

## Setup

1. **Build** (Linux or macOS with Node 20.11 or newer, git, Python 3 and g++):

   ```sh
   npm run esphome          # build/now-playing-cosmic-unicorn.uf2 and the files of an update
   npm test                 # the firmware's own code on this computer
   ```

   The first build fetches ESPHome 2026.12.1 with its compilers (about 1.4 GB) into `.tools/`. To reuse a copy that is already on this
   computer, point `ESPHOME_TOOLS` at a folder with `venv/` and `pio/` in it: `ESPHOME_TOOLS=/path/to/esphome npm run esphome`. Or download the
   files of a release (see [docs/UPDATES.md](docs/UPDATES.md)).

2. **Install over USB.** Hold the BOOTSEL key on the back of the panel's Pico W while you plug in the cable. A drive called `RPI-RP2` appears;
   copy `now-playing-cosmic-unicorn.uf2` onto it. The panel restarts with Now Playing.

3. **Wi-Fi.** Either use the setup site (below) or https://web.esphome.io in Chrome or Edge, connect, and choose your network; or, with your phone, join the
   network **Now Playing** that the panel opens (its LEDs show the password and a QR code that joins it), and choose your network on the page that
   opens. The volume keys show the password again, and holding both turns the panel's own network off or on.

4. **Home Assistant** finds the panel by itself (Settings > Devices & services > Discovered: ESPHome). Add it; it asks which player to
   follow. **Or Spotify:** the setup site's Spotify step, or [docs/SPOTIFY.md](docs/SPOTIFY.md).

## The setup site

It is published by `.github/workflows/site.yml` on GitHub Pages at https://phantomoffkanagawa.github.io/now-playing/, and by `.forgejo/workflows/site.yml` to the cluster's git-pages at https://phantomoffkanagawa.pages.spooo.ky/now-playing/ (home network only). Its `callback/` page is the redirect URI of a Spotify app that signs in through it.fault Spotify redirect URI.

`site/` is a static site that walks an owner through all of the above in a browser, in numbered steps with drawings like the install page
of the sister project Tidepool: download and copy the firmware, connect over USB and see what the panel says about itself (its version and
whether a newer one is out, its address and Wi-Fi, its own network, what it follows, memory, Spotify's sign-in), Wi-Fi over USB (Improv)
or with a phone through the panel's own network, making a Spotify app, Home Assistant, every setting over USB as the panel lists it, and
the log (pause, clear, copy, save). It installs as an app and works on phones (without USB there). Signing in to Spotify happens on the
site: its `callback/` page is the redirect URI, and the site hands the panel the sign-in over USB or as a text to paste into Home Assistant.

Every word of the site is in [site/text.md](site/text.md), with notes on where each text shows. Change the words there; `npm run site`
checks the file first (`node site/text.mjs check` alone) and says by key what is missing, unused or lacks a placeholder.

```sh
npm run site                                              # site/dist for http://localhost:8125/ (to try it)
npm run site -- --serve                                   # and serve it on this computer
npm run site -- --address https://example.com/now-playing/   # for where it will be served: the redirect URI is <address>callback/
```

Serve `site/dist` from any https host. Nothing is deployed by this repository.

## Home Assistant

### Choose the players

The panel follows up to four `media_player` entities, written into one setting separated by spaces, and shows the one that plays: when two
play, the one that started last. Set it in any of these ways; all of them are the same setting and are kept on the panel:

- In Home Assistant, on the panel's device page: the text **Media player**, such as `media_player.living_room media_player.kitchen`. (When the
  panel is added, Home Assistant also asks for it on a page of its own.)
- On the panel's web page (its address in a browser), under Text.
- With the local API: `curl -X POST "http://<panel>/api/player?entity=media_player.living_room"`.
- In an automation, with the action `text.set_value` on `text.now_playing_media_player`.

The panel subscribes to each player's state and attributes as soon as it is set, and to new ones whenever they change, without restarting.

A voice assistant's own speaker (such as `media_player.kitchen_voice_assistant_media_player`) reports only whether it plays, without a title
or a cover. Follow the Music Assistant player for that speaker instead; the panel says so in **Now playing** when it meets such a player.

### The address of Home Assistant

Covers of most players are served by Home Assistant itself, at an address without the computer in it
(`/api/media_player_proxy/media_player.x?token=...`). The panel takes Home Assistant to be where it connects to the panel from, at its usual
port: `http://<that address>:8123`. When that is not where Home Assistant answers (a proxy, HTTPS, another port, or a cluster whose connections
come from a node), write the right one into the text **Home Assistant address**, such as `http://192.168.1.10:8123`. Plain HTTP on your own
network is what the panel is made for; HTTPS works when there is memory for it, without checking the certificate.

Covers from Music Assistant come from its image proxy, which the panel asks for 160 pixels as JPEG instead of the whole picture: a few KB, decoded at once.

### Let the keys control the player

For the keys A, B, C and the volume keys to act on the player, Home Assistant has to allow the panel to perform actions: Settings > Devices &
services > ESPHome > the panel > Configure > **Allow the device to perform Home Assistant actions**. The switch **Keys control the player** on the
panel turns this off; the keys then only send their events, for the [blueprint](blueprints/now-playing-keys.yaml) or your own automations.

### Entities

| Entity | What it does |
|---|---|
| Panel (light) | On, off and brightness. |
| Media player, Home Assistant address (text) | What the panel follows (up to four players), and how it reaches Home Assistant (empty: guessed from where it connects from). |
| Show picture from address, Idle picture from address (text) | Shows the picture at an address now, or keeps it for when nothing plays. |
| When nothing plays, When paused, Clock face, Clock face over the cover, Clock backdrop, Clock color, Cover fit (select) | What the LEDs show, and how; the backdrop (a plate, an outline, a shadow) keeps the clock readable over a cover. |
| Night mode, At night, Night begins, Night ends, Night brightness, Night below room light | Night by the clock and/or the room's light. |
| Auto brightness, Least brightness | Darker in a dark room. |
| Title and artist, Progress bar, Clock over the cover, 24-hour clock, Crossfade, Color saturation (switch, number) | Details. |
| Source (select), Spotify client ID, Spotify sign-in (text), Check Spotify certificates (switch), Forget Spotify (button), Spotify (sensor) | Spotify without Home Assistant ([docs/SPOTIFY.md](docs/SPOTIFY.md)). Signing in is on the panel's page `/spotify`. |
| Keys control the player, Local API (switch) | Whether the keys act on the player, and whether the panel answers the local API. |
| Key (event) | Every key of the panel: `play_pause`, `next`, `previous`, `show`, `sleep`, `brighter`, `darker`, `volume_up`, `volume_down`. |
| Now playing, Last picture, Room light, Memory free, Least memory free, Pictures per second, Wi-Fi signal (sensor) | What the panel is doing, including how much memory the last cover took. |
| Show title, Forget idle picture, Restart, Factory reset (button) | |
| Update | Newer firmware, when an Update address is set. |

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
curl -o frame.bmp http://<panel>/api/frame.bmp                                     # what the LEDs show, 32x32
```

Pictures: JPEG (baseline, not progressive), PNG (8 bits per channel, not interlaced) or GIF, at most 96 KB when sent, any size when fetched from
an address. The whole description is [docs/openapi.json](docs/openapi.json), served by the panel at `/api/openapi.json`; `http://<panel>/image` is
a page to send a picture from a phone.

## Preview

What the panel would show, drawn by its own code on this computer:

```sh
npm run preview -- --image cover.jpg --out preview.png --state paused --time 21:07 --progress 0.4 --title "Title - Artist"
npm run preview -- --state idle --face analog --time 10:10 --out clock.png
```

Options are listed at the top of [scripts/preview.mjs](scripts/preview.mjs).

## More

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how it works, memory, and what is measured.
- [docs/SPOTIFY.md](docs/SPOTIFY.md): Spotify without Home Assistant: what to do on Spotify's side, how signing in works, certificates and memory.
- [docs/UPDATES.md](docs/UPDATES.md): releases on GitHub and Forgejo, updates, signing.
- [docs/USB.md](docs/USB.md): settings over the cable.
- [NOTICE.md](NOTICE.md): code by others that the firmware is built with.

[TODO.md](TODO.md) lists what is worth doing next. MIT license, see [LICENSE](LICENSE). One file is not ours: `firmware/components/artpanel/stack_thunk.cpp` is arduino-pico's `StackThunk.cpp`
(LGPL 2.1, Earle F. Philhower, III) with a larger, static stack; its header says why.
