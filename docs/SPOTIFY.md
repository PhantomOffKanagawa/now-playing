# Spotify without Home Assistant (phase 2: designed, not built)

Phase 1 follows Spotify through Home Assistant's Spotify integration like any other player. This is the design for a panel that asks
Spotify itself, for a home without Home Assistant. Nothing of it is in the firmware yet; the numbers below say what is measured and what is
an estimate.

## What it would do

Every few seconds while something plays (less often when nothing does), the panel asks Spotify's Web API what the account is playing
(`GET https://api.spotify.com/v1/me/player/currently-playing`) and takes from the answer: `is_playing`, `progress_ms`, `item.name`,
`item.artists[].name`, `item.duration_ms`, and `item.album.images`, which lists the cover in about 640, 300 and 64 pixels (widest first).
It fetches the **64 pixel** image (2 to 4 KB): decoded at full size it is already twice the LEDs, and it fits in the download window before
decoding begins. The rest is phase 1 unchanged: the same `Media` state, the same `decide()`, the same screen.

Scopes: `user-read-currently-playing` (and `user-read-playback-state` for the device and volume). Play, pause and skip from the keys would
also need `user-modify-playback-state`, which only works for Premium accounts.

## The owner's own client ID

Each owner registers an app in Spotify's developer dashboard and enters its client ID on the panel. There is no shared client ID in the
firmware: an app in development mode serves only the users its owner adds to it, which suits one household and nothing larger, and a shared ID
would be one app for every panel, with one quota and one point of failure. The client ID is not a secret. There is no client secret at all:
the panel uses **PKCE** (Authorization Code with Proof Key for Code Exchange), the flow Spotify prescribes for clients that cannot keep a secret.

## Signing in: PKCE and the redirect rules

Spotify only accepts redirect URIs that are HTTPS, or HTTP to a loopback address given as an IP literal: `http://127.0.0.1:<port>/...` or
`http://[::1]:<port>/...`. `localhost` is not allowed, and neither is an address in the home network such as `http://192.168.1.50/`. The panel
has no certificate and is not the browser's loopback, so it cannot be the redirect target itself. The design uses the loopback rule on the
computer or phone where the owner signs in:

1. On the panel's page (`/spotify`), the owner enters the client ID. The panel makes a code verifier (64 random characters from the chip's
   random source), keeps it in RAM, and shows a link to `https://accounts.spotify.com/authorize?response_type=code&client_id=...&scope=...&
   redirect_uri=http://127.0.0.1:43117/callback&code_challenge_method=S256&code_challenge=<base64url(SHA-256(verifier))>&state=<random>`.
   The owner adds exactly that redirect URI to the app in the dashboard once.
2. The owner signs in. Spotify redirects the browser to `http://127.0.0.1:43117/callback?code=...&state=...`. Nothing listens there, so the
   browser shows an error page, but its address bar holds the code.
3. The owner copies that whole address into the field on the panel's page. The panel checks `state`, then exchanges the code
   (`POST https://accounts.spotify.com/api/token` with `grant_type=authorization_code`, the code, the same redirect URI, the client ID and the
   verifier) and receives an access token (valid one hour) and a refresh token.
4. Optionally, `npm run spotify-pair` (to be written) listens on 127.0.0.1:43117 itself and hands the address to the panel, so that nothing
   has to be copied.

The refresh token is kept in the settings file, like the hotspot password: never logged, never an entity, never in the API's state. With PKCE,
Spotify may return a new refresh token with each refresh; the panel keeps the newest. That is a flash write about once an hour, about 9,000 a
year, which LittleFS spreads over its blocks.

## Memory: the spike

Measured in this repository (the build and `npm test`):

| What | Bytes | How |
|---|---|---|
| TLS code (BearSSL) | already in the program (at least 37,856 bytes of `br_*` functions) | linked for HTTPS covers and ESPHome's update check; Spotify adds no new library |
| Decoding the 64 px cover | 37,408 | `npm test`, cover-64.jpg: the same fixed cost as any JPEG (Shrink 16 KB, frame 3 KB, JPEGDEC 18 KB) |
| Download window | 12,288 | `fetch.h`; a 64 px cover (1.4 KB in the test) is complete in it before decoding |
| RAM taken before the start | 153,688 of 262,144 | `build/size.json` |

Taken from the sister project Tidepool, measured on a Pico W with the same arduino-pico and BearSSL: **about 27.5 KB per TLS connection**.
Phase 1's own HTTPS covers ask BearSSL for a 16 KB receive and a 512 byte send buffer (`fetch.cpp`), which is most of that.

Not measured yet, because it needs a panel and an account: the handshake time on the RP2040 (ECDHE and RSA verification at 200 MHz; it does
not hold up the LEDs, which are on the other core, but it does hold up ESPHome's loop unless it is done in steps), and the size of a real
`currently-playing` answer (it carries the whole track, album and artist objects with their markets, typically several KB). Both are the first
things the spike on hardware has to measure.

### Budget

One connection at a time, never two:

1. Ask `api.spotify.com` (TLS: 27.5 KB). The answer is scanned as it arrives for the few fields above, with a scanner that keeps a path of
   keys and a 256 byte value buffer (under 1 KB), and never holds the whole JSON. Close the connection.
2. If the cover changed: fetch `i.scdn.co` (TLS again: 27.5 KB) into the 12 KB window, close, then decode (37.4 KB).

The peak is the TLS connection with the window, about 40 KB, or the decoder with the window, about 50 KB; never all three. Phase 1's check
before each download (`fetch.cpp`, 88 KB free for HTTPS) would be loosened for this order. Keeping the API connection open between polls
(HTTP keep-alive) would save a handshake every few seconds but hold 27.5 KB all the time; it is worth it only if the free memory measured on a
panel allows it.

### Token refresh

The access token lasts an hour. The panel refreshes it a few minutes before it runs out (`grant_type=refresh_token`, the refresh token and
the client ID, no secret), and again whenever an answer is 401. A 429 answer carries `Retry-After`, which the panel obeys.

### Polling

Every 3 s while playing and the track ends in more than 10 s; at the end of a track right after it ends; every 15 s when nothing plays;
every 60 s after 10 minutes of nothing. A `204 No Content` answer means nothing is playing. Spotify's rate limit is counted over 30 seconds per
app; with one panel per app these rates stay far below it.

## What it changes in the firmware

- `spotify.cpp`: the token exchange and refresh, the poll, the JSON scanner, and handing the fields to `Media` as if they came from Home Assistant.
- `fetch.cpp`: TLS through the same steps, with the memory check made per step.
- A source setting: Home Assistant, Spotify, or both (Home Assistant first, Spotify when no player is set or it is idle).
- A `/spotify` page and the settings `spotify-client` (the ID) and `spotify-token` (the refresh token, never shown).
