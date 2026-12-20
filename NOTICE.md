# Code by others in the firmware

The firmware is built with code that `npm run esphome` fetches and compiles in; none of it is kept in this repository.

| What | From | License |
|---|---|---|
| ESPHome 2026.12.1 and its components | esphome.io | MIT and GPLv3 (see ESPHome) |
| The Cosmic Unicorn driver and its synthesizer | pimoroni/pimoroni-pico, commit 536ba404 | MIT |
| JPEGDEC and PNGdec (bitbank2), as vendored by Pimoroni | pimoroni/pimoroni-pico/libraries/jpegdec, pngdec | Apache 2.0 |
| zlib's inflate, as vendored in PNGdec | same | zlib license |
| arduino-pico, its BearSSL and LittleFS | earlephilhower/arduino-pico | LGPL 2.1 and others |

The portal, the panel's own network, the cable protocol and the update signatures (`portal.*`, `hotspot.h`, `usb.h`, `usb_port.cpp`,
`verify.*`, parts of `panel.cpp` and `board_cosmic_unicorn.cpp`) are copied from the sister project Tidepool by the same author, under the same license.
