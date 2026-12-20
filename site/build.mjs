// Builds the setup site from site/src into site/dist: plain files, no dependencies. The page's own address is a build option, because
// it is the redirect URI that every owner registers in their Spotify app (its callback/ page).
//
//   npm run site                                   build for http://localhost:8125/ (only for trying it out)
//   npm run site -- --address https://example.com/now-playing/    build for where it will be served (https, ending in /)
//   npm run site -- --downloads <address/>         where the firmware is downloaded (default: the newest release on Forgejo)
//   npm run site -- --serve [--port 8125]          build and serve it on this computer only
import { createServer } from 'node:http';
import { cpSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { extname, join, normalize, relative } from 'node:path';
import { pathToFileURL } from 'node:url';
import { FILE, FORGEJO, LATEST, REPOSITORY, root, version } from '../scripts/project.mjs';

export const SRC = join(root, 'site/src'), DIST = join(root, 'site/dist');
const TEXT = new Set(['.html', '.js', '.css', '.webmanifest', '.json']);

/** The values that replace {{name}} in the files. */
export function values({ address = 'http://localhost:8125/', downloads = LATEST } = {}) {
  if (!/^https?:\/\/[^\s"'<>]+\/$/.test(address)) throw new Error('--address wants the full address of the site, ending in /, such as https://example.com/now-playing/');
  if (!/^https:\/\/[^\s"'<>]+\/$/.test(downloads)) throw new Error('--downloads wants an https address ending in /');
  return { address, callback: address + 'callback/', download: downloads + FILE + '.uf2', releases: `${FORGEJO}/${REPOSITORY}/releases`, repository: `${FORGEJO}/${REPOSITORY}`, version: version() };
}
export function fill(text, v) { return text.replace(/\{\{(\w+)\}\}/g, (all, k) => { if (!(k in v)) throw new Error('no value for ' + all); return v[k]; }); }

/** Every file under a folder, as paths relative to it. */
function files(dir, base = dir) { return readdirSync(dir).flatMap(f => { const p = join(dir, f); return statSync(p).isDirectory() ? files(p, base) : [relative(base, p)]; }); }

export function build(options = {}, to = DIST) {
  const v = values(options); rmSync(to, { recursive: true, force: true }); mkdirSync(to, { recursive: true });
  const all = files(SRC);
  for (const f of all) {
    const out = join(to, f); mkdirSync(join(out, '..'), { recursive: true });
    if (TEXT.has(extname(f))) writeFileSync(out, fill(readFileSync(join(SRC, f), 'utf8'), v)); else cpSync(join(SRC, f), out);
  }
  // Installable as an app: a manifest, and a worker that keeps the page for when the network is gone (the newest copy first).
  writeFileSync(join(to, 'manifest.webmanifest'), JSON.stringify({ name: 'Now Playing setup', short_name: 'Now Playing', start_url: './', scope: './', display: 'standalone', background_color: '#0d0e12', theme_color: '#0d0e12', icons: [{ src: 'icon.svg', sizes: 'any', type: 'image/svg+xml' }] }, null, 2));
  writeFileSync(join(to, 'icon.svg'), '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32"><rect width="32" height="32" rx="6" fill="#000"/><rect x="6" y="6" width="20" height="20" rx="2" fill="#f2b544"/><rect x="11" y="11" width="10" height="10" fill="#e0566f"/></svg>\n');
  const cached = ['./', ...all.filter(f => !f.startsWith('callback/')), 'manifest.webmanifest', 'icon.svg'].map(f => f.replace(/\\/g, '/'));
  writeFileSync(join(to, 'sw.js'), `// Keeps the setup page for when the network is gone. The callback page is never kept: it must always be the newest.
const NAME = 'now-playing-${v.version}', FILES = ${JSON.stringify(cached)};
self.addEventListener('install', e => e.waitUntil(caches.open(NAME).then(c => c.addAll(FILES))));
self.addEventListener('activate', e => e.waitUntil(caches.keys().then(k => Promise.all(k.filter(n => n !== NAME).map(n => caches.delete(n))))));
self.addEventListener('fetch', e => { const u = new URL(e.request.url); if (e.request.method !== 'GET' || u.origin !== location.origin || u.pathname.includes('/callback/')) return;
  e.respondWith(fetch(e.request).then(r => { const copy = r.clone(); caches.open(NAME).then(c => c.put(e.request, copy)); return r; }).catch(() => caches.match(e.request))); });
`);
  return { to, files: files(to), values: v };
}

const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.svg': 'image/svg+xml', '.webmanifest': 'application/manifest+json', '.json': 'application/json', '.png': 'image/png' };
/** Serves a folder on this computer only (127.0.0.1). */
export function serve(dir, port = 8125) {
  return createServer((req, res) => {
    let path = decodeURIComponent(new URL(req.url, 'http://x').pathname); if (path.endsWith('/')) path += 'index.html';
    const file = normalize(join(dir, path)); if (!file.startsWith(dir) || !existsSync(file) || statSync(file).isDirectory()) { res.writeHead(404); return res.end('not found'); }
    res.writeHead(200, { 'Content-Type': TYPES[extname(file)] || 'application/octet-stream', 'Cache-Control': 'no-store' }); res.end(readFileSync(file));
  }).listen(port, '127.0.0.1');
}

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const args = process.argv.slice(2), word = n => { const i = args.indexOf(n); return i >= 0 ? args[i + 1] : undefined; };
  const port = +(word('--port') || 8125), address = word('--address') || `http://localhost:${port}/`;
  const r = build({ address, downloads: word('--downloads') });
  console.log(`site/dist: ${r.files.length} files for ${address}; Spotify redirect URI ${r.values.callback}`);
  if (!address.startsWith('https://')) console.log('Spotify accepts only https redirect URIs (or http://127.0.0.1): build with --address https://... for real use.');
  if (args.includes('--serve')) { serve(r.to, port); console.log(`Serving on http://localhost:${port}/ (Ctrl+C stops it)`); }
}
