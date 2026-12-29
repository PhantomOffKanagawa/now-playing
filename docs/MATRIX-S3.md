# Now Playing on MatrixPortal S3

This build uses the Adafruit MatrixPortal S3 with one 64 × 64 HUB75 panel. It shares the Cosmic Unicorn player, clock faces, artwork decoders, settings and Home Assistant entities. Album art, idle pictures and snapshots use all 64 × 64 pixels. Clock lettering uses 2 × 2 LED blocks so the same layouts fill the panel.

## Install and preview

Choose [MatrixPortal S3 on the install page](https://nowplaying.spooo.ky/install/?board=matrix_portal_s3). After adding the device through ESPHome, the **Display board** diagnostic identifies it to the [Now Playing Card](../dashboard/README.md). Its **Panel** camera shows the LED colors before global dimming. The card can also preview a face at 64 × 64 without changing the running display.

## Build

Use the project's Node and Python prerequisites. To create a local signing key, run the first command only once. Keep that key private and reuse it for subsequent updates.

```sh
npm run esphome -- --new-key
npm run matrix-s3 -- --gift
```

The initial USB image is `build/now-playing-matrix-portal-s3.factory.bin` at offset 0. Back up any existing firmware and data before changing applications. Now Playing uses a different partition layout from Tidepool. The two applications cannot be switched by OTA.

For subsequent updates, use `build/now-playing-matrix-portal-s3.ota.bin` signed by the same key. The adjacent JSON manifest is for hosting those updates. Local builds have no update feed unless given `--updates` with the URL of the S3 manifest. A locally signed installation needs a USB flash to switch to a different signing key.

## Controls

| Gesture | On Wi-Fi | Off Wi-Fi |
| --- | --- | --- |
| Tap Up | Play or pause | — |
| Tap Down | Next track | — |
| Hold Up for 0.8 seconds and release | Volume up | Show hotspot password |
| Hold Down for 0.8 seconds and release | Volume down | Show hotspot QR code |
| Hold both for two seconds | Disable hotspot | Disable hotspot |

The two holds act as the volume keys in the Cosmic Unicorn instructions. Turning off the hotspot leaves an existing Wi-Fi connection active. Use Home Assistant or [USB](USB.md) for brightness and the remaining controls. This adapter has no ambient light sensor. HTTPS uses the ESP-IDF certificate bundle.
