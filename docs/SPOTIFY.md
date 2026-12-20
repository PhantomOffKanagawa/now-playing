# Spotify on the panel

Since 0.2.0 the panel can ask Spotify itself what plays, with no Home Assistant. The owner makes a Spotify "app" of their own (Spotify's rule
for every such device), gives the panel its client ID, and signs in once on the panel's page. The panel then keeps a refresh token in its
settings, asks Spotify what plays every few seconds, and shows the cover through the same pipeline as Home Assistant's covers: crossfade,
title, progress bar, paused and idle screens. The keys play, pause, skip and change the volume through Spotify.

Home Assistant's own Spotify integration still works as before: choose its `media_player` as for any other player.

## What the owner does on Spotify's side

1. Open [Spotify's developer dashboard](https://developer.spotify.com/dashboard) and sign in. **The account that makes the app needs Spotify
   Premium** (since February 2026). Apps start in the *Personal* tier, which is all a panel needs.
2. **Create app**: any name and description, tick **Web API**.
3. Under **Redirect URIs**, add the redirect URI exactly, with the trailing slash where there is one:
   - with the setup site: `<the site's address>callback/`, such as `https://example.com/now-playing/callback/` (the site shows it with a Copy button), or
   - without the site: `http://127.0.0.1:43117/callback`.
   Both can be registered at once.
4. Copy the app's **Client ID** (32 hex digits) from its settings. The client secret is not needed: the panel uses PKCE.
5. Other people's accounts (up to five in the Personal tier): add each under **User Management** with their name and Spotify e-mail. The
   owner's own account works without this.
6. Playing, pausing, skipping and the volume through the Web API need Premium on the account that listens. Reading what plays does not.

Sources (as read in December 2026):
[Redirect URIs](https://developer.spotify.com/documentation/web-api/concepts/redirect_uri) (HTTPS, or HTTP only on 127.0.0.1 or [::1]
with a port; `localhost` is not allowed; the match is exact),
[Access tiers](https://developer.spotify.com/documentation/web-api/concepts/access-tiers) (Personal tier: the owner and up to five users;
the owner needs Premium),
[Update on developer access, 6 February 2026](https://developer.spotify.com/blog/2026-02-06-update-on-developer-access-and-platform-security)
and [its migration guide](https://developer.spotify.com/documentation/web-api/tutorials/february-2026-migration-guide),
[Web API changes, December 2026](https://developer.spotify.com/documentation/web-api/references/changes/december-2026) (Development Mode
renamed to the Personal tier),
[Authorization code with PKCE](https://developer.spotify.com/documentation/web-api/tutorials/code-pkce-flow),
[Get playback state](https://developer.spotify.com/documentation/web-api/reference/get-information-about-the-users-current-playback),
[Rate limits](https://developer.spotify.com/documentation/web-api/concepts/rate-limits).

## Signing in

The panel cannot show a browser, and Spotify sends the browser back only to an https address or to 127.0.0.1. So:

1. On the panel's page `http://<panel>/spotify`, the owner enters the client ID (or sends it over USB from the setup site) and presses
   **Sign in with Spotify**. The page posts `/api/spotify/login?host=<location.host>`.
2. The panel makes a code verifier (48 random bytes from the RP2040's `get_rand_32`, as base64url), its S256 challenge, and a `state` of
   `np1_<32 random hex digits>_<host>`. The verifier and the hex digits stay on the panel. The page then opens
   `https://accounts.spotify.com/authorize?...` with the scopes `user-read-playback-state user-read-currently-playing user-modify-playback-state`.
3. Spotify sends the browser to the redirect URI with `code` and `state`.
   - **The site's callback page** (`site/src/callback/`) reads the host from `state` and sends the whole page to
     `http://<host>/spotify/callback?code=...&state=...` with `location.replace`. A top-level navigation from https to http is allowed; a
     fetch would be blocked as mixed content. It goes only to addresses of a home network (10/8, 172.16/12, 192.168/16, 169.254/16, or a
     name ending in `.local`, with a port or without), so it cannot be used to send anyone elsewhere. It keeps nothing, and is never cached.
   - **With 127.0.0.1**, the browser shows an error page (nothing listens there). The owner copies the address from the address bar and
     pastes it into the panel's page, which posts it to `/api/spotify/answer`. The same works when a browser refuses the hop from the
     callback page to the panel.
4. The panel takes the answer only with its own hex digits (compared in constant time), within 15 minutes of starting, and once. It posts
   the code with the verifier to `https://accounts.spotify.com/api/token` and keeps the refresh token in its settings (`spotify-token`). The
   access token lives only in memory, for its hour less two minutes. When Spotify sends a new refresh token, the panel keeps the new one.

The refresh token is never written to the log, never an entity, never in `/api/state`, never sent over USB (it is no entity, so `list`
cannot show it), and never sent to Home Assistant. **Forget Spotify** (a button in Home Assistant, over USB, and on the panel's page)
erases it. Erasing the panel (both brightness keys) erases it too. The client ID is not a secret.

## Asking what plays

`GET https://api.spotify.com/v1/me/player?additional_types=episode`, one request on its own TLS connection, closed after it:

| What Spotify said | Next request in |
|---|---|
| A track or episode playing | 3 s, or right after it ends (remaining + 0.7 s, at least 1 s) |
| Paused | 8 s |
| Nothing (204, or no item, such as during an ad) | 15 s; 60 s after 10 minutes of nothing |
| An error or no connection | 5 s, doubling up to 5 minutes |
| 429 Too Many Requests | `Retry-After` seconds (30 s without one, at most an hour) |
| 401 | refreshes the token, then asks again |
| 400 `invalid_grant` on a refresh | forgets the token and says "sign in again" |

It asks only while Spotify is a source (Source: *Spotify* or *both*). From the answer (`spotify.h`, `Playback`) it takes `is_playing`, `progress_ms`,
`item.name`, the first two `item.artists[].name`, `item.album.name` (for an episode: the show's name), `item.duration_ms`,
`device.volume_percent`, and the smallest of `item.album.images[]` that is at least 64 pixels wide (Spotify sends 640, 300 and 64). These
become the same player state that Home Assistant sends, so everything after it is shared. The JSON is read as it arrives, a byte at a time,
keeping only the value being read (at most 600 letters): an answer of any length takes the same few hundred bytes.

The cover (`https://i.scdn.co/image/...`) is fetched by the usual cover fetcher (`fetch.cpp`).

## Which source

The select **Source**: *Home Assistant* (the default), *Spotify*, or *both*. With *both*: Spotify while it plays; otherwise Home
Assistant's player when it is playing or paused; otherwise Spotify when it is paused. `GET /api/state` says which one is shown now (`source`).

## The keys

With Spotify as the source, A is `PUT /v1/me/player/play` or `/pause`, B `POST /next`, C `POST /previous`, and the volume keys
`PUT /volume?volume_percent=` in steps of 10. One request at a time, in that order. A 403 (an account without Premium) shows
NEEDS PREMIUM on the LEDs and says so in the sensor "Spotify"; a 404 (no active device) shows NO DEVICE. The key events for Home Assistant
fire either way, and the scripts that tell Home Assistant's player are not run.

## One connection at a time

A TLS connection takes about 27.5 KB of heap (BearSSL with a 16 KB receive buffer: none of Spotify's servers negotiates a smaller
maximum fragment length, checked with `openssl s_client`). So there is never more than one: Spotify's requests wait while a cover is
fetched, and a cover waits while Spotify answers. Before each connection the panel needs 30 KB + 12 KB free; otherwise it says "Waiting for
memory" and tries again in 10 s. Each request logs the free heap before, the least while it ran, and after (`[D][spotify]`); the first
answer after a start is logged at INFO.

The handshake is blocking (BearSSL in the Arduino core) and takes the first core for a moment. The LEDs are drawn by the second core, so
the picture does not stand still. ESPHome's watchdog is fed before it.

## Certificates

With **Check Spotify certificates** on (the default), the panel checks the certificates of `accounts.spotify.com`, `api.spotify.com` and
the covers' `i.scdn.co` against the roots in `firmware/components/artpanel/roots.h`:

| Server | Chain seen in December 2026 | Root |
|---|---|---|
| api.spotify.com | DigiCert Global G2 TLS RSA SHA256 2020 CA1 | DigiCert Global Root G2 |
| accounts.spotify.com | Certainly Intermediate R1 | Starfield Root Certificate Authority - G2 |
| i.scdn.co | DigiCert G5 TLS ECC SHA384 2021 CA1, DigiCert TLS ECC P384 Root G5 (cross-signed) | DigiCert Global Root G3 |

Spares: DigiCert TLS ECC P384 Root G5, DigiCert TLS RSA4096 Root G5, Certainly Root R1 and E1. The roots take 11 KB of flash and are parsed
for each connection (about 3 KB of heap while it lasts). The check needs the time: until the clock is set (SNTP, or Home Assistant), the
panel waits. When Spotify moves to a root that is not in the list, the sensor "Spotify" says "No connection to ...: ... certificate ...".
Then turn the switch off (the connection is still encrypted, but no longer checked) until a release adds the root. Covers from other https
addresses are fetched without a check, as before.

## Files

| Where | What |
|---|---|
| `firmware/components/artpanel/spotify.h` | PKCE, the sign-in's address and state, the JSON reader, the answers, the schedule: tested on a computer (`npm test`, check `spotify`, with answers shaped like Spotify's in `test/fixtures/spotify/`) |
| `spotify_link.h`, `spotify.cpp` | The requests, on the chip |
| `roots.h` | The roots, as PEM |
| `api.cpp` | `/spotify`, `/spotify/callback`, `/api/spotify*` |
| `site/src/callback/` | The redirect URI's page |

## Not done

- Signing in does not work from the panel's own network (the hotspot), because it needs the internet. Enter the client ID there or over
  USB, and sign in once the panel is on the home's Wi-Fi.
- None of this has run against Spotify yet: there was no account to try it with while it was written. The parts that need no network
  are tested. The requests, and the memory they take, have to be watched on a panel the first time (the log says it all).
