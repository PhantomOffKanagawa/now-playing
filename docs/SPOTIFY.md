# Spotify on the panel

Since 0.2.0 the panel can ask Spotify itself what plays, with no Home Assistant. The owner makes a Spotify "app" of their own (Spotify's rule
for every such device) and signs in once on the setup site, which hands the panel the sign-in: over USB, or as a text to paste into Home
Assistant. The panel then keeps a refresh token in its settings, asks Spotify what plays every few seconds, and shows the cover through the
same pipeline as Home Assistant's covers: crossfade, title, progress bar, paused and idle screens. The keys play, pause, skip and change the
volume through Spotify.

Home Assistant's own Spotify integration still works as before: choose its `media_player` as for any other player.

## What the owner does on Spotify's side

1. Open [Spotify's developer dashboard](https://developer.spotify.com/dashboard) and sign in. **The account that makes the app needs Spotify
   Premium** (since February 2026). Apps start in the *Personal* tier, which is all a panel needs.
2. **Create app**: any name and description, tick **Web API**.
3. Under **Redirect URIs**, add `https://nowplaying.spooo.ky/callback/` including the trailing slash.
   If you registered the old GitHub Pages URL, add the new one before signing in again.
   For a self-hosted setup, copy the redirect URI shown on your own install page.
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

The panel cannot show a browser, and Spotify sends the browser back only to an https address. So the setup site signs in, and the panel
only gets the result:

1. On the site's Spotify step, the owner enters the client ID and presses **Sign in with Spotify**. The site makes a code verifier (64
   random letters) and its S256 challenge, keeps them in the tab's session storage with a random `state`, and opens
   `https://accounts.spotify.com/authorize?...` with the scopes `user-read-playback-state user-read-currently-playing user-modify-playback-state`.
2. Spotify sends the browser to the redirect URI, the site's `callback/` page, with `code` and `state`. The page checks the state, posts
   the code with the verifier to `https://accounts.spotify.com/api/token` (Spotify allows that from a browser: PKCE, no client secret), and
   goes back to the site's Spotify step with the refresh token in session storage. It keeps nothing else and is never cached.
3. The site hands the panel the sign-in as one text, `<client ID>:<refresh token>`:
   - **over USB**, when the panel is connected: into the text entity **Spotify sign-in**, as any setting; or
   - **through Home Assistant**: the site shows the text with a Copy button, and the owner pastes it into **Spotify sign-in** on the panel's
     device page (under Configuration). Home Assistant keeps the paste in its history for its retention period, as it does any action.
   The site forgets the text once it is handed over, or when the tab closes.
4. The panel keeps the client ID and the token (`spotify-client`, `spotify-token`), asks Spotify for an access token at once, and shows
   SPOTIFY OK on the LEDs, or SPOTIFY NO with the reason in the sensor **Spotify**. The access token lives only in memory, for its hour less
   two minutes. When Spotify sends a new refresh token, the panel keeps the new one.

The entity **Spotify sign-in** never has a state: it takes the text and publishes an empty one. The refresh token is never written to the
log, never an entity's state, never in `/api/state`, never readable over USB (`list` and `get` show the entity empty), and never sent to Home
Assistant by the panel. **Forget Spotify** (a button in Home Assistant and over USB) erases it. Erasing the panel (both brightness keys)
erases it too. The client ID is not a secret.

The browser then needs no way to reach the panel: not its address, not the home network. A panel without Home Assistant takes the sign-in
over USB.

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
panel waits. Keep certificate checks enabled.

Open **Players & Spotify → Spotify** in the card for the full panel status. The panel retries connection failures automatically.

- **DNS failed** means the panel could not resolve the hostname to a usable address. Check the DNS server and filtering on its Wi-Fi network.
- **Could not reach** means the panel resolved the name but could not establish a secure connection. Check outbound HTTPS access from the panel.
- **TLS error** includes the library code and detail. For a certificate error, check the panel clock and firmware version.

Older firmware appended a certificate hint to every connection failure. That hint alone does not identify a certificate problem.

## Files

| Where | What |
|---|---|
| `firmware/components/artpanel/spotify.h` | The JSON reader, the answers, the schedule: tested on a computer (`npm test`, check `spotify`, with answers shaped like Spotify's in `test/fixtures/spotify/`) |
| `spotify_link.h`, `spotify.cpp` | The requests, on the chip |
| `roots.h` | The roots, as PEM |
| `api.cpp` | `/api/spotify` (client ID and source) and `/api/spotify/forget`, for automations |
| `site/src/` | The sign-in itself (PKCE, the token request) and `callback/`, the redirect URI's page |

## Not done

- The sign-in reaches a panel without Home Assistant only over USB.
- None of this has run against Spotify yet: there was no account to try it with while it was written. The parts that need no network
  are tested. The requests, and the memory they take, have to be watched on a panel the first time (the log says it all).
