// Builds the setup site from site/src into site/dist: static files with the Improv SDK bundled. The page's own address is a build option, because
// it is the redirect URI that every owner registers in their Spotify app (its callback/ page). Every word comes from site/text.md
// (text.mjs), which is checked first: a build with a missing or unused text stops and says which.
//
//   npm run site                                   build for http://localhost:8125/ (only for trying it out)
//   npm run site -- --address https://example.com/now-playing/    build for where it will be served (https, ending in /)
//   npm run site -- --downloads <address/>         where the firmware is downloaded (default: the newest release on Forgejo)
//   npm run site -- --public                       the repository is public: no note about signing in for the download
//   npm run site -- --serve [--port 8125]          build and serve it on this computer only
import { MATRIX_FILE } from '../scripts/project.mjs';
import { buildSync } from 'esbuild';
import { clockCard } from '../dashboard/bundle.mjs';
import { createHash } from 'node:crypto';
import { createServer } from 'node:http';
import { cpSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { dirname, extname, join, normalize, relative } from 'node:path';
import { pathToFileURL } from 'node:url';
import { FILE, FORGEJO, GITHUB, LATEST, REPOSITORY, root, version } from '../scripts/project.mjs';
import { check, forBrowser, place } from './text.mjs';
import { head, icons, manifest, markSvg, tail, worker } from './pwa.mjs';
import { BOOTSEL, DOWNLOAD, DRIVE, WIFI } from './figures.mjs';

export const SRC = join(root, 'site/src'), DIST = join(root, 'site/dist');
const TEXT = new Set(['.html', '.js', '.css', '.webmanifest', '.json']);

/** The values that replace {{name}} in the files. */
export function values({ public: isPublic = false, address = isPublic ? 'https://nowplaying.spooo.ky/' : 'http://localhost:8125/', downloads = LATEST } = {}) {
  if (!/^https?:\/\/[^\s"'<>]+\/$/.test(address)) throw new Error('--address wants the full address of the site, ending in /, such as https://example.com/now-playing/');
  if (!/^https:\/\/[^\s"'<>]+\/$/.test(downloads)) throw new Error('--downloads wants an https address ending in /');
  const forge = downloads.startsWith(GITHUB) ? GITHUB : FORGEJO;  // the links to the source and the releases go where the downloads come from
  return { public: isPublic, address, callback: address + 'callback/', matrixDownload: downloads + MATRIX_FILE + '.factory.bin', download: downloads + FILE + '.uf2', releases: `${forge}/${REPOSITORY}/releases`, repository: `${forge}/${REPOSITORY}`, version: version() };
}
export function fill(text, v) { return text.replace(/\{\{(\w+(?:\.\w+)?)\}\}/g, (all, k) => { if (!(k in v)) throw new Error('no value for ' + all); return v[k]; }); }
/** The texts that the browser's scripts use, as a script that sets globalThis.NP_TEXT; < is escaped so that no text can end the script. */
const textScript = (doc, used) => `<script>globalThis.NP_TEXT=${JSON.stringify(forBrowser(doc, used)).replace(/</g, '\\u003c')}</script>`;

// Use versioned filenames so a stalled query-string cache entry cannot block setup.
const asset = (path, mark) => path.replace(/\.(js|css)$/, `.${mark}.$1`);
const stamp = (text, f, mark) => !/\.(html|js)$/.test(f) ? text
  : text.replace(/((?:href|src)="|from ['"]|import\(['"])(\.{0,2}\/?[\w./-]+\.(?:css|js))(?=['"])/g, (all, lead, path) => /^(\/\/|https?:)/.test(path) ? all : `${lead}${asset(path, mark)}`);
// Setup must work even when secondary requests stall. Embed the static module
// tree as data URLs, keeping native module scopes and shared imports intact.
// Include the official Improv dialog and its lazy imports in the standalone install page.
function improvBundle() {
  return buildSync({ entryPoints:[join(SRC,'improv.js')], bundle:true, format:'esm', target:'es2022',
    write:false, minify:true, legalComments:'inline' }).outputFiles[0].text;
}
function inlineModule(file, improv) {
  if (file === join(SRC,'improv.js')) return improv;
  return readFileSync(file, 'utf8').replace(/^(import .*? from )['"](\.{1,2}\/[^'"]+\.js)['"]/gm, (_, prefix, path) => {
    const source = inlineModule(join(dirname(file), path), improv);
    return `${prefix}'data:text/javascript;base64,${Buffer.from(source).toString('base64')}'`;
  });
}

function standalone(html, file, improv) {
  return html.replace('<link rel="stylesheet" href="../styles.css">', () => `<style>${readFileSync(join(SRC, 'styles.css'), 'utf8')}</style>`)
    .replace(/<script type="module" src="([^"]+)"><\/script>/, (_, path) =>
      `<script type="module">${inlineModule(join(SRC, dirname(file), path), improv)}</script>`);
}

/** Every file under a folder, as paths relative to it. */
function files(dir, base = dir) { return readdirSync(dir).flatMap(f => { const p = join(dir, f); return statSync(p).isDirectory() ? files(p, base) : [relative(base, p)]; }); }

export function build(options = {}, to = DIST) {
  const { errors, doc, used } = check(); if (errors.length) throw new Error('site/text.md:\n  ' + errors.join('\n  '));
  const v = values(options); rmSync(to, { recursive: true, force: true }); mkdirSync(to, { recursive: true });
  const all = files(SRC), file = FILE + '.uf2', words = { version: v.version, file, releases: v.releases, repository: v.repository, callback: v.callback };
  const fig = { 'fig.download': DOWNLOAD(), 'fig.bootsel': BOOTSEL(), 'fig.drive': DRIVE(), 'fig.wifi': WIFI() };
  // The stamp is a hash of every source file, so that any change to the site, released or not, asks for new copies.
  const card = clockCard(), improv = improvBundle();
  writeFileSync(join(to, 'now-playing-clock.js'), card);
  const mark = createHash('sha256').update(card).update(improv).update(all.sort().map(f => f + readFileSync(join(SRC, f), 'utf8')).join('')).update(v.version).digest('hex').slice(0, 10);
  writeFileSync(join(to, asset('now-playing-clock.js', mark)), card);
  for (const f of all) {
    const out = join(to, f), up = f.includes('/') ? '../' : ''; mkdirSync(join(out, '..'), { recursive: true });
    if (!TEXT.has(extname(f))) { cpSync(join(SRC, f), out); continue; }
    let text = f === 'improv.js' ? improv : readFileSync(join(SRC, f), 'utf8');
    if (f.endsWith('.html')) {
      if (v.public) text = text.replace(/[ \t]*<p class="note">\{\{t:install\.private\}\}<\/p>\n?/, '');  // the download needs no signing in
      text = place(fill(text, { ...v, ...fig, head: head(up), tail: f.startsWith('callback/') ? '' : tail(up), mark: markSvg(26), text: textScript(doc, used) }), words);
      if (f === 'install/index.html' || f === 'callback/index.html') text = standalone(text, f, improv);
    } else text = fill(text, v);
    // Keep stable paths for previously cached pages and direct downloads.
    writeFileSync(out, f.endsWith('.html') ? stamp(text, f, mark) : text);
    if (asset(f, mark) !== f) writeFileSync(join(to, asset(f, mark)), stamp(text, f, mark));
  }
  for (const [f, bytes] of Object.entries(icons())) { mkdirSync(join(to, f, '..'), { recursive: true }); writeFileSync(join(to, f), bytes); }
  writeFileSync(join(to, 'manifest.webmanifest'), manifest());
  const cached = ['./', ...files(to).filter(f => !f.startsWith('callback/') && f !== 'index.html' && (!/\.(js|css)$/.test(f) || f.includes(`.${mark}.`)))].map(f => f.replace(/\\/g, '/'));
  writeFileSync(join(to, 'sw.js'), worker(v.version, cached));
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
  const port = +(word('--port') || 8125), address = word('--address') || (!args.includes('--public') || args.includes('--serve') ? `http://localhost:${port}/` : undefined);
  const r = build({ address, downloads: word('--downloads'), public: args.includes('--public') });
  console.log(`site/dist: ${r.files.length} files for ${r.values.address}; Spotify redirect URI ${r.values.callback}`);
  if (!r.values.address.startsWith('https://')) console.log('Spotify accepts only https redirect URIs (or http://127.0.0.1): build with --address https://... for real use.');
  if (args.includes('--serve')) { serve(r.to, port); console.log(`Serving on http://localhost:${port}/ (Ctrl+C stops it)`); }
}
