# Now Playing Card

The Home Assistant card previews the 32×32 panel with the same C++ renderer as the firmware. Clock and display changes stay in the card until **Apply to panel**. Idle and Cover each have their own face and layout. Display settings such as 24-hour time apply to both. Cover uses an example sleeve and accent color.

**Daylight** reads the elevation and azimuth attributes of `sun.sun`. When these values are missing, the card and firmware approximate the sky from local time. The moon travels a decorative arc opposite the sun. **Lunar** and the night sky use the eight phases of `sensor.moon_phase` from Home Assistant's Moon integration. A missing phase gives a decorative crescent.

## Install through Home Assistant Marketplace

Add the panel via ESPHome. Version 0.5.0 supports Cosmic Unicorn (32 × 32) and MatrixPortal S3 (64 × 64). The card reads the display board, renders previews at its resolution and hides light sensor controls on the S3. Older Cosmic Unicorn firmware works from 0.4.0.

1. [Add Now Playing Card to Marketplace](https://my.home-assistant.io/redirect/marketplace_repository/?owner=PhantomOffKanagawa&repository=now-playing&category=plugin) and confirm the custom repository. You can also add `https://github.com/PhantomOffKanagawa/now-playing` under **Custom repositories** with the **Dashboard** category.
2. Download **Now Playing Card**. If switching from a manual installation, remove only the old `/local/now-playing-clock.js` resource (including any version query) from **Settings → Dashboards → Resources**. Keep the Marketplace resource and your existing dashboard card.
3. Refresh your browser. For a new card, edit your dashboard and choose **Add card → Now Playing Card**.
4. A single panel is detected automatically. For multiple panels, choose the desired panel’s **Clock face** entity. Optionally select a camera for live snapshots. Save the card.

## Manual installation

1. Install Now Playing 0.4.0 or later and add the panel to Home Assistant via ESPHome. [Download now-playing-clock.js](https://github.com/PhantomOffKanagawa/now-playing/releases/latest/download/now-playing-clock.js).
2. Copy `now-playing-clock.js` to Home Assistant's `www` directory. Under **Settings → Dashboards → Resources**, register `/local/now-playing-clock.js?v=0.4.2` as a JavaScript module. Enable Advanced mode in your profile if Resources is hidden. Change the version query when replacing a previous build and refresh the browser.
3. Add a manual card. Replace the prefix below with the part between `select.` and `_clock_face` in the panel's entity ID.

```yaml
type: custom:now-playing-clock
prefix: now_playing_example
camera: camera.now_playing_panel
grid_options:
  columns: 12
  rows: auto
```

The card expects the default ESPHome entity names, including Clock layout over the cover. Rebuild the card after changing the face list or renderer in the firmware.


## Panel snapshot and playback

Firmware 0.5.0 provides a **Panel** camera through ESPHome. The card looks for a camera on the selected panel. You can also choose the entity manually in the card editor. The native camera works with Local API disabled.

For older firmware, add the Generic Camera integration with `http://<panel-address>/api/frame.png` as the still image URL. Keep Local API enabled on the panel and set `camera` to the new entity ID. The card loads the snapshot through Home Assistant approximately every four seconds while visible. Tap the image to open the camera. The firmware sends a black frame for setup screens and when the LEDs are off. The snapshot represents pixel colors before global LED brightness is applied.

Track title, artist, album, playback state, duration and progress come from the panel's ESPHome sensors. The sample cover below the snapshot previews unsaved changes. Brightness zero turns the panel off. Under **Display settings → White balance**, each channel ranges from 50% to 100%. For a warm panel, start with red at 95%, green at 98% and blue at 100%. Choose Apply to save. All three at 100% clears the adjustment. This affects clocks, artwork and the panel camera. The controls stay hidden on older firmware.

Under **Display settings → Night mode**, choose **Schedule**, set the start and end in panel local time, then choose **Dim**, **Clock**, or **Dark**. Dim caps the brightness at the percentage you select. A schedule such as 22:00–07:00 runs overnight. Equal times disable the scheduled interval. Select **Apply to panel** to save.

Cosmic Unicorn also offers **Room light** and **Schedule or room light**. In the combined mode either trigger starts night mode. MatrixPortal S3 supports the schedule only.

Color saturation changes the cover preview and the cover fetched by the panel after Apply.

The Classic tile groups the original large, stacked, bar and corner designs. Both tabs retain their own layout and gallery position. Arrows select adjacent faces, wrapping between Classic and Daylight.

## Clock background

With firmware and card 0.4.6 or later, open **Display settings → Clock → Background player**. In card 0.4.7 or later, search by name or entity ID and optionally filter to **Music Assistant only**. Players with a current picture are marked **Artwork**. Pick one, choose **Preview**, then **Apply to panel**. Set **Playback → When idle** to **Clock**. Choose **None** to remove the background.

For a Frame TV in Art Mode, pick its media player even if its state is simply **on**. The panel follows the player’s `entity_picture` directly through Home Assistant. It keeps working when the dashboard is closed. The TV does not take a playback slot or receive playback controls from this setting. The panel uses your idle face and layout, plus the cover fit, saturation and clock backdrop settings. If artwork is missing or fails to load, the regular clock remains visible. The card preview depends on the browser being able to load the image.

## Players & Spotify

Open **Media players** to search by name or entity ID and choose up to four. **Music Assistant only** filters available players using Home Assistant integration metadata. Selected players stay visible even when filtered or unavailable. **Save** writes the list independently of clock changes. **Cancel** discards local edits.

**Playback source** changes immediately. Choose **Home Assistant**, **Spotify**, or **Both** for Spotify while it plays and Home Assistant otherwise. A Spotify player managed by Home Assistant can be selected like any other player.

For direct Spotify access, open **Spotify**, choose **Get a Spotify sign-in** and paste the complete sign-in from the [setup page](https://nowplaying.spooo.ky/install/#spotify). Signing in switches a Home Assistant-only panel to Both. The card clears the field and keeps the credential out of dashboard configuration. Home Assistant may retain action data. [USB setup](../docs/SPOTIFY.md) avoids sending the credential through Home Assistant. **Forget** removes the saved sign-in from the panel after confirmation.

## Build and test

The website and release use the checked-in `clock.wasm`. After changing the firmware renderer or `preview.cpp`, run `WASI_SDK_PATH=/path/to/wasi-sdk sh dashboard/build.sh` with WASI SDK 25 from the repository root. This refreshes the WebAssembly file and creates `build/now-playing-clock.js`.

From the project root after building the card, run the browser checks with a local Chromium installation managed by Playwright.

```sh
npm install --prefix .tools/dashboard-test playwright-core@1.52.0
.tools/dashboard-test/node_modules/.bin/playwright-core install chromium
node dashboard/test.cjs
```
