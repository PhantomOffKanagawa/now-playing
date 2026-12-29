# Now Playing: every word of the setup site

Every text a visitor reads on the setup site is here, in reading order: the welcome page, the install page, then the page that Spotify sends the browser back to. Change a text here, then run `npm run site`; `node site/text.mjs check` says what is wrong, by key.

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

Set up a Now Playing panel: install, Wi-Fi, Home Assistant, Spotify and every setting.

### foot.source
> The footer. {repository} is the address of the source.

Now Playing {version}, MIT license. [The source]({repository}). To build the firmware yourself: `npm run esphome`.

### foot.trademark

Not made by or affiliated with Spotify. Spotify is a trademark of Spotify AB.

### foot.improv

Wi-Fi over USB speaks [Improv](https://www.improv-wifi.com/), the way ESPHome takes Wi-Fi over a cable. This page loads nothing from anywhere else.

### foot.about
> The install page's footer: the link back to the welcome page. Fits 30.

About Now Playing

### foot.sister
> The welcome page's footer.

A sister of [Tidepool](https://phantomoffkanagawa.github.io/tidepool/welcome/), a pool of fish for the same panel: the two setup sites read as one family.

## Welcome / Top

### welcome.title
> The browser tab. Fits 60.

Now Playing: the cover of what plays, on an LED panel

### welcome.description
> Search results and link previews. Fits 160.

Album art and clocks for Cosmic Unicorn and MatrixPortal S3. Follow Home Assistant or Spotify and choose the clock that appears when playback stops.

### hero.title
> The large heading. Fits 50.

Album art in motion. A clock at rest.

### hero.lede
> Under the heading. Fits 300.

Bring your music to a 32 × 32 Cosmic Unicorn or a 64 × 64 MatrixPortal S3 display. Follow Home Assistant or Spotify, fade between covers, and choose a clock or a favorite picture for quiet moments.

### hero.install
> The main button, here and at the end of the page. Fits 20.

Put it on a panel

### hero.github
> The label of the GitHub button, read aloud. Fits 30.

The source on GitHub

### pic.title
> Under the first picture. Fits 60.

A cover, with the title passing once along the bottom.

### pic.title.alt
> The first picture, read aloud.

An LED panel showing a sun over violet dunes, with the word DUNES passing along the bottom.

### pic.paused
> Under the second picture. Fits 60.

Paused: the clock in the corner, over the cover.

### pic.paused.alt
> The second picture, read aloud.

The same cover, dimmer, with the time 21:07 in small amber digits at the bottom right.

### pic.clock
> Under the third picture. Fits 60.

Nothing playing: the time and the day.

### pic.clock.alt
> The third picture, read aloud.

A dark panel with 21:07 in large white digits and SUN 20 in grey under it.

### pic.analog
> Under the fourth picture. Fits 60.

Analog is one of 21 clock faces.

### pic.analog.alt
> The fourth picture, read aloud.

A dark panel with an analog clock face of dots showing 21:07.

### pic.note
> Under the four pictures.

Drawn by the panel's own code on this computer (`npm run preview`), from a picture made for this page. Real LEDs are brighter and rounder.

## Welcome / 01 What it is

### what.title

What it is

### what.players.title
> Fits 20.

Any player.

### what.players.text

Spotify, Sonos, Music Assistant, Plex, a TV, a Cast device: anything Home Assistant shows as a media player with a picture. Up to four at once; the one that plays is shown.

### what.spotify.title
> Fits 30.

Spotify without Home Assistant.

### what.spotify.text

Sign in once on the install page with a Spotify app of your own, hand the panel the sign-in, and it asks Spotify what plays. Its keys play, pause and skip.

### what.covers.title
> Fits 30.

Covers decoded on the panel.

### what.covers.text

The panel decodes JPEG, PNG and GIF at its own resolution and tunes the colors for LEDs. The clock keeps moving as the next cover loads.

### what.idle.title
> Fits 30.

A clock, or a picture of yours.

### what.idle.text

Twenty-one clock faces, as the idle screen, when paused, or over the cover. Or a picture or animated GIF you upload, kept on the panel. Night mode by the clock or by the room's light.

### what.keys.title
> Fits 20.

Playback controls.

### what.keys.text

Play, pause, skip and adjust volume on the active player. Cosmic Unicorn has nine keys. MatrixPortal S3 uses taps and holds on two buttons.

### what.updates.title
> Fits 20.

Updates by themselves.

### what.updates.text

The panel looks at the newest release every six hours and offers it in Home Assistant with an Install button. Updates are signed; the panel takes nothing else from the internet.

## Welcome / 02 Now Playing Card

### studio.title

Try a clock face

### studio.preview

Clock preview at the selected panel resolution

### studio.face

Clock face

### studio.layout

Layout

### studio.prev

Previous face

### studio.next

Next face

### studio.note

The preview runs the firmware’s drawing code using your local time. Daylight and Lunar use a sample sky here. On the panel they follow Home Assistant’s Sun and Moon entities.

### studio.description

The **Now Playing Card** works with both boards. Watch the ESPHome camera alongside the song, artist and album. Choose separate clock faces and layouts for idle time and covers, preview changes and tune brightness and saturation.

### studio.marketplace

Add to Home Assistant Marketplace

### studio.download

Download Now Playing Card

### studio.guide

Set up the card

## Welcome / 03 What you need

### needs.title

What you need

### needs.unicorn.name
> Fits 30.

Choose your display

### needs.unicorn.text

Use a Pimoroni Cosmic Unicorn (32 × 32) or an Adafruit MatrixPortal S3 with one 64 × 64 HUB75 RGB panel.

### needs.cable.name
> Fits 30.

A USB cable

### needs.cable.text

Use a USB data cable for setup. For the S3, connect the matrix power leads and use a supply rated for your panel.

### needs.follow.name
> Fits 30.

Something to follow

### needs.follow.text

Home Assistant on your Wi-Fi, or a Spotify account with a Spotify app of your own, made in a minute on Spotify's developer page. Or both.

## Welcome / 04 How it goes

### how.title

How it goes

### how.download

Select your board and download its firmware.

### how.copy

Copy the UF2 to the Cosmic Unicorn’s BOOTSEL drive, or flash the MatrixPortal S3 factory image with ESPHome Web.

### how.wifi

Give it your Wi-Fi: over the same cable from the install page, or from your phone on the network the panel opens.

### how.follow

Home Assistant finds the panel and asks which player to follow. Or sign in to Spotify on the install page.

### how.aside

From then on the panel keeps itself up to date: a newer version shows up in Home Assistant, and one click installs it. The install page also shows the panel's log and every setting over the cable.

### how.spotify
> A button beside the install button. Fits 20.

Spotify step

## Setup / Page

### install.title
> The browser tab. Fits 60.

Now Playing: set up a panel

### install.description
> Search results and link previews. Fits 160.

Install Now Playing on a Cosmic Unicorn or MatrixPortal S3, connect Wi-Fi and choose Home Assistant, Music Assistant or Spotify.

### install.heading

Put it on a panel

### install.intro

Choose your display for the right download, installation steps and button controls. Once it starts, connect Wi-Fi and pick a music source.

### studio.board

Display

### matrix.name

Adafruit MatrixPortal S3

### matrix.about

64 × 64 HUB75 RGB panel with an ESP32-S3.

### matrix.download

Download the S3 factory image ({version})

### matrix.warning

Use the factory image for a first install. Back up existing firmware and settings before switching from another project. For updates, use the panel’s firmware update entity.

### matrix.connect

Connect the panel

### matrix.hardware

With the power disconnected, plug the MatrixPortal into the panel’s **IN** connector. Connect the power leads and check that the address E jumper matches your 64 × 64 panel. Connect the board to your computer with a USB data cable.

### matrix.flash

Flash the factory image

### matrix.web

Open ESPHome Web

### matrix.instructions

In Chrome or Edge, choose **Connect**, select the Espressif USB port, then choose **Install** and open the downloaded `.factory.bin`. If the port does not appear, hold **Boot**, tap **Reset**, then release **Boot** and try again.

After installation, close the flasher and tap **Reset** before connecting below.

### matrix.buttons

**Tap Up** to play or pause. **Tap Down** to skip. Hold either button for about a second and release to adjust the volume. Use the card or USB settings for brightness. The S3 has no built-in light sensor.

### matrix.hotspot

When offline, hold **Up** for about a second and release to see the password. Hold **Down** and release for the QR code. Hold **both** for two seconds to turn off the hotspot. Hold either button again while offline to reopen it.

### ha.camera

Open the device in ESPHome and look for the **Panel** camera. In the Now Playing Card, choose the clock face entity for this device. The card can find its camera automatically. If needed, choose it in the card editor. Setup screens and passwords stay hidden.

### board.name

Pimoroni Cosmic Unicorn

### board.about

32 × 32 RGB LEDs with a Raspberry Pi Pico W on board.

### usb.unsupported
> At the top when the browser cannot use USB serial ports.

This browser cannot talk to the panel over USB. Installing works in every browser; Wi-Fi, the panel's status, settings and the log over the cable need Chrome or Edge on a computer. Without them the panel takes its Wi-Fi from a phone: see step 4.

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

## Setup / 4. Wi-Fi

### step.wifi.title

Give it your Wi-Fi

### step.wifi.text

The panel needs Wi-Fi for covers and the time. Two ways:

### step.wifi.usb

From this page, over the USB cable

### usb.note
> Under the buttons of the USB card.

Use Chrome or Edge on a computer. With Now Playing running, connect the USB cable and choose the Pico or Espressif serial port. You can use the same connection for Wi-Fi, settings and logs.

### usb.connect
> A button. Fits 32.

Connect to the panel over USB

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

### status.board

Board

### status.address

Address

### status.wifi

Wi-Fi

### status.own

Its own network

### status.source

Shows covers from

### status.player

Home Assistant's players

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

No answer. Check that Now Playing is running and close any other tab using the USB port.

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

## Setup / 5. Home Assistant

### step.ha.title

Add it to Home Assistant

### ha.find

Home Assistant finds the panel by itself: Settings, Devices & services, **Discovered**, ESPHome "Now Playing". Add it. If it is not offered, add the ESPHome integration by hand and enter the panel's address, which step 4 shows once the panel is on Wi-Fi.

### ha.add

Add panel to Home Assistant

### ha.player

When it is added, Home Assistant asks for the **Media player**: the entity IDs of up to four players, separated by spaces, such as `media_player.living_room media_player.kitchen`. The panel shows the one that plays; when two play, the one that started last. The setting is on the panel's device page too, for later.

### ha.voice

A voice assistant's own speaker, an entity like `media_player.kitchen_voice_assistant_media_player`, reports only whether it plays, without a title or a cover. Follow its **Music Assistant** player instead. The panel's **Now playing** sensor says so when it meets such a player.

### ha.address

The covers come from Home Assistant. The panel takes Home Assistant to be where it connects from, at port 8123, so there is nothing to enter. Only when no covers come (a proxy, HTTPS, another port), write how the panel reaches it into **Home Assistant address**, such as `http://192.168.1.10:8123`.

### ha.actions

In the ESPHome integration's options for the panel (Settings, Devices & services, ESPHome, the panel, Configure), allow it to perform Home Assistant actions, so that its keys can play, pause and skip.

### ha.source

**Source** chooses what the panel follows: *Home Assistant*, *Spotify*, or *both*: Spotify while it plays, Home Assistant's player otherwise.

## Setup / 6. Spotify

### step.spotify.title

Spotify, if you like

### step.spotify.text

The panel can ask Spotify itself what plays, with no Home Assistant. Spotify wants every such device to have an app of its owner's; making one takes five minutes. You sign in here, on this page: the browser never needs to reach the panel.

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

### spotify.then

Then sign in with the account that listens:

### spotify.client
> A field's label.

Client ID

### spotify.signin
> A button. Fits 24.

Sign in with Spotify

### spotify.bad

A client ID is 32 letters and digits: copy it from the app's settings.

### spotify.insecure

Signing in needs this page served over https; opened from a file or over plain http, the browser will not make the key.

### spotify.going

Going to Spotify…

### spotify.have
> Over the sign-in, after Spotify sent the browser back.

Spotify signed you in. The panel needs the result:

### spotify.sending

Handing it to the panel over USB…

### spotify.sent

The panel took the sign-in. Its LEDs say SPOTIFY OK, or SPOTIFY NO with the reason in the Spotify row of step 4.

### spotify.usbfail
> {error} is the panel's or the browser's own message.

The panel did not take it: {error}. Paste it in Home Assistant instead, or connect again and reload this page.

### spotify.paste

In Home Assistant, open the panel's device page and, under **Configuration**, paste this into **Spotify sign-in**. The panel takes it and shows SPOTIFY OK. Home Assistant keeps what is pasted there in its history for its retention period.

### spotify.signin.label
> Read aloud for the box with the sign-in text.

The Spotify sign-in, to paste into Home Assistant

### spotify.usbinstead
> A link to step 4. Fits 40.

Connect the panel over USB instead

### spotify.forget
> A button. Fits 16.

Forget it here

### spotify.forgotten

Forgotten. Sign in again whenever you like.

### spotify.keeps

This page keeps the sign-in only in this tab, until it is handed over or forgotten. Closing the tab forgets it too.

### spotify.premium

Playing, pausing, skipping and the volume from the panel's keys need Premium on the account that listens; without it the panel shows NEEDS PREMIUM. Reading what plays does not need Premium.

## Setup / 7. Settings

### step.settings.title

Settings over the cable, if you like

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

Panel controls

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

Now Playing: signing in to Spotify

### cb.heading

Signing in

### cb.working

Asking Spotify for the sign-in…

### cb.denied
> {error} is Spotify's word for what went wrong.

Spotify says: {error}. Nothing was signed in.

### cb.exchange
> {error} is Spotify's word for what went wrong.

Spotify did not give the sign-in: {error}.

### cb.state

This answer from Spotify is not for a sign-in that this browser started. Start again on the setup page, in the same tab.

### cb.none

This page is where Spotify sends you after you allow a Now Playing panel. Start on the setup page, under Spotify.

### cb.nocode

Spotify sent neither a code nor an error.

### cb.back
> A link to the setup page. Fits 30.

Back to the setup page

### cb.keeps

This page speaks only to Spotify, and keeps the sign-in only in this tab until the setup page hands it to the panel.
