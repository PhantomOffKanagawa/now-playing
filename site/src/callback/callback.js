// The redirect URI's page. Spotify sends the browser here after the owner allowed the panel; the panel's address is in `state`
// (np1_<32 hex digits>_<host>), and this page sends the browser on to the panel with the code. Only to addresses in a home network:
// never a public address, so this page cannot be used to send someone elsewhere. The code is useless without the verifier, which
// never left the panel.

/** A host in a home network: 10.x, 172.16-31.x, 192.168.x, 169.254.x, or a name ending in .local, with a port or without. */
export function homeHost(host) {
  const m = /^([a-z0-9.-]+?)(?::(\d{1,5}))?$/i.exec(host || ''); if (!m) return false;
  const [, name, port] = m; if (port && (+port < 1 || +port > 65535)) return false;
  const ip = /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/.exec(name);
  if (ip) {
    const [a, b, c, d] = ip.slice(1).map(Number); if ([a, b, c, d].some(x => x > 255)) return false;
    return a === 10 || (a === 172 && b >= 16 && b <= 31) || (a === 192 && b === 168) || (a === 169 && b === 254);
  }
  return /^[a-z0-9]([a-z0-9-]{0,62})(\.[a-z0-9]([a-z0-9-]{0,62}))*\.local$/i.test(name);
}

/** Where to send the browser: { go } with the panel's address, or { problem } that says what is wrong. */
export function target(search) {
  const q = new URLSearchParams(search || ''), state = q.get('state') || '', code = q.get('code'), error = q.get('error');
  const m = /^np1_([0-9a-f]{32})_(.+)$/.exec(state);
  if (!m) return { problem: state ? 'This answer from Spotify is not for a Now Playing panel.' : 'This page is where Spotify sends you after you allow a Now Playing panel. Start on the panel\'s own page: http://<its address>/spotify.' };
  if (!homeHost(m[2])) return { problem: 'The panel\'s address in this answer is not in a home network, so this page does not go there.' };
  if (!code && !error) return { problem: 'Spotify sent neither a code nor an error.' };
  const p = new URLSearchParams(); if (code) p.set('code', code); if (error) p.set('error', error); p.set('state', state);
  return { go: `http://${m[2]}/spotify/callback?${p}`, host: m[2], error };
}
