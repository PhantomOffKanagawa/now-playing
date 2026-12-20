// Signing in to Spotify on the site itself (docs/SPOTIFY.md, "Signing in"): authorization code with PKCE, no client secret. The setup
// page starts it (beginSignIn), the callback page finishes it (outcome, exchange) and leaves `<client ID>:<refresh token>` in the tab's
// session storage for the setup page to hand to the panel. The pure parts take their storage and fetch as arguments, for the tests.

export const KEYS = { client: 'np.spotify.client', verifier: 'np.spotify.verifier', state: 'np.spotify.state', signin: 'np.spotify.signin' };
export const SCOPE = 'user-read-playback-state user-read-currently-playing user-modify-playback-state';
export const AUTHORIZE = 'https://accounts.spotify.com/authorize', TOKEN = 'https://accounts.spotify.com/api/token';
const ALPHABET = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_';

export const isClient = s => /^[0-9a-zA-Z]{32}$/.test(s || '');
export const base64url = bytes => btoa(String.fromCharCode(...bytes)).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
export const hex = bytes => [...bytes].map(b => b.toString(16).padStart(2, '0')).join('');
/** 64 letters of the base64url alphabet, from the browser's random numbers. */
export const verifier = (random = crypto) => [...random.getRandomValues(new Uint8Array(64))].map(b => ALPHABET[b & 63]).join('');
/** The S256 challenge of a verifier: base64url of its SHA-256, without padding. */
export async function challenge(v, subtle = crypto.subtle) { return base64url(new Uint8Array(await subtle.digest('SHA-256', new TextEncoder().encode(v)))); }
/** Spotify's authorize address for a client, a redirect URI, a challenge and a state. */
export function authorizeUrl({ client, redirect, challenge: c, state }) {
  return AUTHORIZE + '?' + new URLSearchParams({ response_type: 'code', client_id: client, scope: SCOPE, redirect_uri: redirect, code_challenge_method: 'S256', code_challenge: c, state });
}
/** Starts the sign-in: keeps the verifier, state and client in the session, then goes to Spotify. */
export async function beginSignIn(client, redirect, { storage = sessionStorage, go = u => location.assign(u) } = {}) {
  const v = verifier(), state = hex(crypto.getRandomValues(new Uint8Array(16))), c = await challenge(v);
  storage.setItem(KEYS.verifier, v); storage.setItem(KEYS.state, state); storage.setItem(KEYS.client, client);
  go(authorizeUrl({ client, redirect, challenge: c, state }));
}

/** What Spotify's answer (the callback page's query) means, against what the session kept: { code, client, verifier } to go on with, or
 *  { problem } naming the words in site/text.md, with Spotify's { error } for cb.denied. */
export function outcome(search, kept) {
  const q = new URLSearchParams(search || ''), code = q.get('code'), error = q.get('error'), state = q.get('state');
  if (!code && !error && !state) return { problem: 'cb.none' };
  if (error) return { problem: 'cb.denied', error };
  if (!kept.state || !kept.verifier || !kept.client || state !== kept.state) return { problem: 'cb.state' };
  if (!code) return { problem: 'cb.nocode' };
  return { code, client: kept.client, verifier: kept.verifier };
}
/** The body of the token request, as Spotify wants it. */
export const tokenBody = ({ code, redirect, client, verifier: v }) => new URLSearchParams({ grant_type: 'authorization_code', code, redirect_uri: redirect, client_id: client, code_verifier: v }).toString();
/** Trades the code for the refresh token. Throws with Spotify's word for what went wrong. */
export async function exchange({ code, redirect, client, verifier: v }, fetchFn = fetch) {
  let r; try { r = await fetchFn(TOKEN, { method: 'POST', headers: { 'Content-Type': 'application/x-www-form-urlencoded' }, body: tokenBody({ code, redirect, client, verifier: v }) }); }
  catch { throw new Error('no connection'); }
  let json = {}; try { json = await r.json(); } catch { /* an answer without JSON */ }
  if (!r.ok || !json.refresh_token) throw new Error(json.error_description || json.error || `HTTP ${r.status}`);
  return json.refresh_token;
}
/** The sign-in as the panel takes it (docs/USB.md: `set spotify_sign-in <client ID>:<refresh token>`). */
export const signInText = (client, token) => `${client}:${token}`;
