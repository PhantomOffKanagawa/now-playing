# Now Playing: every word of the setup site

Every text a visitor reads on the setup site is here, in reading order: the setup page, then the page that Spotify sends the browser back to. Change a text here, then run `npm run site`; `node site/text.mjs check` says what is wrong, by key.

How this file is built, exactly (the same as the sister project Tidepool's):

- `## Page / Block` starts a block of texts. These headings are only for finding your way; they may be renamed or moved.
- `### key` starts a text. The key is how the code finds it: never change a key.
- Lines right under the key that start with `> ` are notes: where the text shows, or how long it may be ("fits 30" means about 30 characters). They are never shown on the site.
- Then one empty line, then the text, up to the next `###` or `##`. One empty line between paragraphs; a text shown as one line has no paragraphs.
- Inside a text: `**bold**`, `*italic*`, `[words](address)` for a link, and backquotes for `code`. A backslash before one of these marks shows the mark itself.
- Words in braces, such as {file}, are filled in by the page: keep each one, exactly as written, where it belongs in the sentence.
- One empty line between all of these parts, and the file ends with one empty line. `node site/text.mjs check` names any line that is not so.

## Everywhere

### name
> The project's name: the logo, the app's name.

Now Playing

### app.description
> When the page is installed as an app. Fits 120.

Set up a Now Playing panel: install, Wi-Fi, Spotify, Home Assistant and every setting.

### foot.source
> The footer. {repository} is the address of the source.

Now Playing {version}, MIT license. [The source]({repository}). To build the firmware yourself: `npm run esphome`.

### foot.trademark

Not made by or affiliated with Spotify. Spotify is a trademark of Spotify AB.

### foot.improv

Wi-Fi over USB speaks [Improv](https://www.improv-wifi.com/), the way ESPHome takes Wi-Fi over a cable. This page loads nothing from anywhere else.

## Setup / Page

### install.title
> The browser tab. Fits 60.

Now Playing: set up a panel

### install.description
> Search results and link previews. Fits 160.

Put Now Playing on a Cosmic Unicorn: download one file, hold BOOTSEL, drag it on, give it Wi-Fi, then Spotify or Home Assistant.

### install.heading

Put it on a panel

### install.intro

The cover of what plays, on 32 × 32 LEDs. Three steps put the firmware on the panel, then it needs Wi-Fi and something to follow: Spotify, Home Assistant, or both. All you need is a USB cable.

### board.name

Pimoroni Cosmic Unicorn

### board.about

32 × 32 RGB LEDs with a Raspberry Pi Pico W on board.

### usb.unsupported
> At the top when the browser cannot use USB serial ports.

This browser cannot talk to the panel over USB. Installing works in every browser; Wi-Fi, the panel's status, settings and the log over the cable need Chrome or Edge on a computer. Without them the panel sets up with a phone: see step 5.

## Setup / 1. Download

### step.download.title

Download the firmware

### install.download
> The download button. {file} is the file's name, {version} the version.

Download {file} ({version})

### step.download.text

One file for every Cosmic Unicorn: the newest release, version {version}.

### install.private
> Under the button. {releases} is the address of the releases page.

The project is private for now. If the button shows a sign-in page instead of a download, sign in to [its releases]({releases}) and download the file there, or use a file that you were given.

## Setup / 2. BOOTSEL

### step.bootsel.title

Hold BOOTSEL and plug it in

### step.bootsel.text

BOOTSEL is the small button on the Pico W, on the back of the panel in the bottom corner, right beside the USB socket at the side of the board. Hold it down while you plug the USB cable into the panel and your computer, then let go.

Your computer shows a new drive named `RPI-RP2`. If it does not, unplug and try again, holding the button a moment longer.

## Setup / 3. Copy

### step.drag.title

Drag the file onto RPI-RP2

### step.drag.text
> {file} is the firmware file's name.

Copy `{file}` onto the drive. The drive goes away by itself, the panel restarts, and Now Playing starts within a few seconds.

Your computer may complain that the drive was removed without ejecting it. That is normal here. A panel that runs Now Playing already updates itself over Wi-Fi: from Home Assistant, or from its own page.

### step.drag.page

Or let this page copy it (Chrome or Edge on a computer): choose the file, then the `RPI-RP2` drive. The page checks first that the file is firmware for this chip.

### copy.pick
> A button. Fits 24.

Choose the .uf2 file

### copy.go
> A button. Fits 24.

Copy it to RPI-RP2

### copy.ok
> {name} is the file's name, {kb} its size.

{name}: firmware for the RP2040, {kb} KB. Now copy it to the RPI-RP2 drive.

### copy.nowrite

{name}: firmware for the RP2040, {kb} KB. This browser cannot write to a drive: copy the file onto RPI-RP2 yourself.

### copy.notdrive
> Asked before copying to a folder that is not the drive.

This does not look like the RPI-RP2 drive: it has no INFO_UF2.TXT of the RP2040. Copy anyway?

### copy.busy

Copying…

### copy.done

Copied. The drive disappears and the panel starts with the new firmware.

### copy.fail
> {error} is the browser's own message.

Could not copy: {error}

### uf2.small

This is not a firmware file: it is too small.

### uf2.partial

This is not a whole UF2 file: its size is not a multiple of 512 bytes.

### uf2.not

This is not a UF2 file.

### uf2.chip

This UF2 file is not for the RP2040 chip of the Cosmic Unicorn.

## Setup / 4. Connect

### step.connect.title

Connect to it over USB

### step.connect.text

Leave the panel plugged in and showing Now Playing, not the RPI-RP2 drive. Press the button and choose the panel in the list your browser shows: a Pico, often named "Board CDC" or "ttyACM". The page then shows what the panel says about itself. The Wi-Fi, the settings and the log below use the same connection.

### usb.connect
> A button. Fits 24.

Connect to the panel

### usb.disconnect
> A button. Fits 24.

Disconnect

### usb.linux

On Linux the port needs permission: add yourself to the group `dialout` (or `uucp`), then log in again.

### status.asking

Asking the panel…

### status.idle

Not connected

### status.lost

The panel went away. Plug it in again and connect.

### status.noanswer

The port is open, but no Now Playing panel answers. Is it running Now Playing, and has it started?

### status.name
> The status table's labels. Each fits 20.

Panel

### status.version

Version

### status.address

Address

### status.wifi

Wi-Fi

### status.own

Its own network

### status.source

Shows covers from

### status.player

Home Assistant's player

### status.playing

Now playing

### status.memory

Memory free

### status.spotify

Spotify

### status.on
> {address} is the panel's address.

on Wi-Fi at {address}

### status.off

not on Wi-Fi

### status.page

open its page

### status.none
> For a value the panel does not report.

none

### status.signedin

signed in

### status.signedout

not signed in

### status.newer
> {site} is the newest version, {panel} the panel's.

Version {site} is available; the panel runs {panel}. Install it with steps 1 to 3, or with **Update** in Home Assistant.

### status.current

up to date

## Setup / The log

### log.show
> A button. Fits 16.

Show the log

### log.hide

Hide the log

### log.label
> Read aloud for the log.

The panel's log

### log.idle

Not connected

### log.open

Connected: the panel's log, live

### log.lost

The panel went away. Plug it in again and connect.

### log.pause
> The log's buttons. Each fits 12.

Pause

### log.goon

Go on

### log.clear

Clear

### log.copy

Copy

### log.copied
> {n} is a number.

Copied {n} lines

### log.nocopy

The browser did not allow copying

### log.save

Save as file

### log.close

Close

### log.never

The log never shows passwords or tokens.

### port.none

No port chosen.

### port.fail
> {error} is the browser's own message.

Could not open the port: {error}

## Setup / 5. Wi-Fi

### step.wifi.title

Give it your Wi-Fi

### step.wifi.text

The panel needs Wi-Fi for covers and the time. Two ways:

### step.wifi.usb

From this page, over the USB cable

### wifi.ssid
> A field's label. Fits 30.

Name of your Wi-Fi (2.4 GHz)

### wifi.password

Password

### wifi.send
> A button. Fits 20.

Send to the panel

### wifi.empty

Enter the name of the Wi-Fi first.

### wifi.sending

Sending…

### wifi.ready

The panel has it.

### wifi.connecting

The panel is joining your Wi-Fi…

### wifi.done
> {page} is the panel's address.

The panel is on your Wi-Fi, at {page}. Home Assistant will offer to add it.

### wifi.donenoaddr

The panel is on your Wi-Fi. Home Assistant will offer to add it.

### wifi.err.invalid

The panel did not understand the request. Reload this page and try again.

### wifi.err.unknown

The panel does not know that request: is it running Now Playing?

### wifi.err.join

The panel could not join that network: check its name and password. It joins 2.4 GHz networks with WPA2.

### wifi.err.other

Something went wrong on the panel. Its log says more.

### wifi.err.timeout

No answer. Is the panel plugged in and showing Now Playing, not the RPI-RP2 drive?

### wifi.note

The password goes to the panel and is not kept anywhere else.

### step.wifi.phone

With a phone, through the panel's own network

### hotspot.opens

While the panel has no Wi-Fi it opens a network of its own named **Now Playing**. A new panel shows NOW PLAYING and the password on its LEDs: twelve letters in two lines. Every panel makes its own password.

### hotspot.keys

The keys are on the back edge of the panel; a key acts when you let go of it. **Volume +** shows the password again for two minutes. **Volume −** shows a QR code that a phone's camera can scan to join, though bare LEDs are often too dotted for a camera; the password always works. While either shows, the brightness keys make it brighter or dimmer. A panel that had Wi-Fi and lost it keeps its picture and says NO WI-FI, PRESS VOL +.

### hotspot.page

Once joined, a phone opens the panel's page by itself, as in a hotel, or says "Sign in to Wi-Fi network". The page has two buttons. **Connect it to your Wi-Fi**: choose your Wi-Fi and type its password; the panel then leaves its own network and joins yours. **Change its settings**: every setting, without Home Assistant. If no page opens, go to `http://4.3.2.1` in the browser.

### hotspot.off

Rather keep the panel off Wi-Fi? Hold both volume keys for two seconds: HOTSPOT OFF shows, and the panel opens no network of its own, also after a power cut. A press of volume + or volume − opens it again.

## Setup / 6. Spotify

### step.spotify.title

Follow Spotify, straight from the panel

### step.spotify.text

The panel can ask Spotify itself what plays, with no Home Assistant. Spotify wants every such device to have an app of its owner's. Making one takes five minutes:

### spotify.s1

Open [Spotify's developer dashboard](https://developer.spotify.com/dashboard) and sign in. The account that makes the app needs **Spotify Premium**.

### spotify.s2

Press **Create app**. Any name and description will do, such as "Now Playing panel". Tick **Web API**.

### spotify.s3

Under **Redirect URIs**, add exactly this address, and save:

### spotify.s4

Open the app's **Settings** and copy its **Client ID**: 32 letters and digits. The app also has a client secret: the panel does not need it, keep it to yourself.

### spotify.s5

For other people's accounts only: add each person's name and Spotify e-mail under **User Management**, up to five. Your own account works without this.

### spotify.copy
> A button. Fits 10.

Copy

### spotify.copied

Copied

### spotify.give

Then give the panel the client ID:

### spotify.client
> A field's label.

Client ID

### spotify.source

Show covers from

### source.spotify
> The choices of Show covers from. Each fits 40.

Spotify

### source.both

Spotify when it plays, else Home Assistant

### source.ha

Home Assistant only

### spotify.send
> A button. Fits 20.

Send over USB

### spotify.bad

A client ID is 32 letters and digits: copy it from the app's settings.

### spotify.sending

Sending…

### spotify.sent

The panel has it. Now sign in on its page.

### spotify.nowifi

The panel has it, but no Wi-Fi yet: do step 5 first, then sign in on its page.

### spotify.signin
> {page} is a link to the panel's page, or words about where it is.

Then sign in on the panel's own page: {page}, in a browser in the same network, and press **Sign in with Spotify**. No cable? Enter the client ID on that page as well.

### spotify.where
> Instead of a link while the panel's address is not known.

`http://<the panel's address>/spotify`

### spotify.after

After you allow it, Spotify sends you to this site's [callback page](callback/), which sends you straight back to the panel in your home network. The panel keeps its sign-in to itself: it never leaves the panel, not even to Home Assistant. **Forget Spotify** on its page removes it.

### spotify.premium

Playing, pausing, skipping and the volume from the panel's keys need Premium on the account that listens; without it the panel shows NEEDS PREMIUM.

## Setup / 7. Home Assistant

### step.ha.title

Or follow Home Assistant

### ha.s1

Home Assistant finds the panel by itself: Settings, Devices & services, **Discovered**, ESPHome "Now Playing". Add it.

### ha.s2

On the device's page, write the media player to follow into **Media player**, such as `media_player.living_room`.

### ha.s3

The covers come from Home Assistant. The panel takes it to be where it connects from, at its usual port. If Home Assistant is behind a proxy, on HTTPS or another port, write how the panel reaches it into **Home Assistant address**, such as `http://192.168.1.10:8123`.

### ha.s4

In the ESPHome integration's options for the panel, allow it to perform Home Assistant actions, so that its keys can play, pause and skip.

### ha.both

Both at once: set **Source** to *both*, and the panel shows Spotify while it plays and Home Assistant's player otherwise.

## Setup / 8. Settings

### step.settings.title

Every setting over the cable, if you like

### step.settings.text

Every setting that Home Assistant has can also be read and changed here, over the USB cable, also on a panel without Wi-Fi. The page shows what this panel has, so newer settings appear by themselves. A change applies at once. The panel's own web page has them too, at its address on your Wi-Fi.

### set.open
> A button. Fits 20.

Open the settings

### set.again

Read them again

### set.first

Connect in step 4 first, then open the settings.

### set.unsupported

Settings over USB need Chrome or Edge on a computer. Without them: the panel's own page, or Home Assistant.

### set.asking

Asking the panel…

### set.connected
> {name}, {version} and {n} come from the panel.

{name} {version}: {n} settings, buttons and readings

### set.noanswer

No answer. Is the panel showing Now Playing, and has it started?

### set.said
> {error} is the panel's own word for what went wrong.

The panel said: {error}

### set.lost

The panel went away. Plug it in again and connect.

### set.group.main
> Headings over the settings, as Home Assistant sorts them.

The panel

### set.group.config

Setup

### set.group.diagnostic

Readings

### set.sending
> Under a setting while it is sent. Each fits 24.

sending…

### set.done

set

### set.pressed

done

### set.refused
> {error} is the panel's own word.

refused: {error}

### set.value.on
> A switch's value on its card. Fits 6.

on

### set.value.off

off

### set.on
> Beside a switch.

On

### set.save
> Beside a text field.

Save

### set.brightness
> Read aloud for a light's brightness slider; {name} is the light's name.

{name} brightness

### set.sure
> Asked before restart, reset or forget; {name} is the button's name.

{name}: are you sure?

## Setup / The keys

### keys.title

The keys, on the back of the panel along its edges (their names are printed on the front)

### keys.a

plays and pauses

### keys.b

skips to the next track

### keys.c

goes back a track

### keys.d

shows the title and the artist

### keys.sleep.name

Sleep

### keys.sleep

turns the LEDs off and on

### keys.vol.name

Volume + and −

### keys.vol

the player's volume; without Wi-Fi they show the password (+) or the QR code (−) of the panel's own network

### keys.bright.name

Brightness + and −

### keys.bright

brighter and dimmer

### keys.erase

To erase everything (Wi-Fi, Home Assistant's key, the Spotify sign-in and every setting), hold both brightness keys. After a second and a half the picture turns red, says ERASE and counts down from 10. Let go to stop. At the end the panel restarts as new, with its own network open again.

### keys.events

Every key is also an event in Home Assistant, for automations of your own.

## Setup / Drawings

### fig.download
> Read aloud for the drawing of the file.

A firmware file with the ending .uf2

### fig.bootsel
> Read aloud for the drawing of the back of the panel.

The back of the panel: the Pico W lies along the bottom edge in the right corner, its USB socket at the side of the board; hold its BOOTSEL button, beside the socket, while the USB cable goes in.

### fig.bootsel.hold
> Written under the drawing. Fits 22.

hold, then plug in

### fig.drive
> Read aloud for the drawing of the drive.

A drive named RPI-RP2: drag the file onto it

### fig.wifi
> Read aloud for the drawing of the two ways.

Two ways to give it Wi-Fi: over the USB cable from a computer, or with a phone through the panel's own network, whose name and password the panel shows on its LEDs (the password here is only an example)

### fig.wifi.usb
> Written under the computer. Fits 12.

over USB

### fig.wifi.leds
> Written under the panel. Fits 14.

on its LEDs

### fig.wifi.example
> Fits 20.

(example password)

## Callback

### cb.title
> The browser tab of the page Spotify sends the browser back to. Fits 60.

Now Playing: back to the panel

### cb.heading

Back to your panel

### cb.sending

Sending you back to the panel…

### cb.error
> {error} is Spotify's word for what went wrong.

Spotify says: {error}. Telling the panel…

### cb.manual
> {go} is the panel's address with Spotify's answer.

If nothing happens, [open the panel]({go}). If that does not open either, copy the whole address of this page from the address bar, open the panel's page `http://<its address>/spotify`, and paste it there.

### cb.keeps

This page only passes Spotify's answer on to the panel in your home network. It keeps nothing and sends nothing anywhere else.

### cb.none

This page is where Spotify sends you after you allow a Now Playing panel. Start on the panel's own page: `http://<its address>/spotify`.

### cb.foreign

This answer from Spotify is not for a Now Playing panel.

### cb.public

The panel's address in this answer is not in a home network, so this page does not go there.

### cb.nocode

Spotify sent neither a code nor an error.
