// What makes the setup site an installable app, after the sister project Tidepool's site/pwa.mjs: the mark and icons drawn here as PNG
// (no image files in the source), the web manifest and the service worker.
import { deflateSync } from 'node:zlib';
import { t } from './text.mjs';

export const THEME = '#040c0e'; // the page's ground (src/styles.css)

/* ---- PNG ---- */
const CRC = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
const crc = b => { let c = 0xffffffff; for (const x of b) c = CRC[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
const chunk = (type, data) => { const n = Buffer.from(type), len = Buffer.alloc(4), sum = Buffer.alloc(4); len.writeUInt32BE(data.length); sum.writeUInt32BE(crc(Buffer.concat([n, data]))); return Buffer.concat([len, n, data, sum]); };
/** An RGBA picture as a PNG file. */
export function png(w, h, rgba) {
  const head = Buffer.alloc(13); head.writeUInt32BE(w, 0); head.writeUInt32BE(h, 4); head[8] = 8; head[9] = 6; // 8 bits, RGBA
  const raw = Buffer.alloc((w * 4 + 1) * h); for (let y = 0; y < h; y++) raw.set(rgba.subarray(y * w * 4, (y + 1) * w * 4), y * (w * 4 + 1) + 1);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', head), chunk('IDAT', deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
}

/* ---- the mark: a cover of 6 x 6 LEDs, teal to amber, with a play sign cut out of it ---- */
const N = 6, TEAL = [69, 181, 196], AMBER = [242, 181, 68], GROUND = [4, 12, 14];
const mix = (a, b, f) => a.map((x, i) => Math.round(x + (b[i] - x) * f));
/** Whether LED (i, j) of the mark is part of the play sign. */
const play = (i, j) => i >= 2 && i <= 4 && Math.abs(j - 2.5) <= (4 - i) * .75 + .3;
/** The mark's LEDs: [{ x, y, rgb }] in a square of side 1, centers and color. */
export const leds = () => { const out = []; for (let j = 0; j < N; j++) for (let i = 0; i < N; i++) if (!play(i, j)) out.push({ x: (i + .5) / N, y: (j + .5) / N, rgb: mix(TEAL, AMBER, (i + j) / (2 * N - 2)) }); return out; };
/** The mark as SVG, for the page's corner and the icon that browsers scale. */
export const markSvg = (size = 32) => `<svg viewBox="0 0 ${N} ${N}" width="${size}" height="${size}" aria-hidden="true">${leds().map(l => `<rect x="${(l.x * N - .41).toFixed(2)}" y="${(l.y * N - .41).toFixed(2)}" width=".82" height=".82" rx=".2" fill="rgb(${l.rgb})"/>`).join('')}</svg>`;
/** The mark's pixels, smoothed by drawing each pixel from 4 x 4 samples. full: the ground fills the square (maskable, Apple). */
export function markPixels(size, { full = false, inner = .86 } = {}) {
  const px = new Uint8Array(size * size * 4), all = leds(), off = (1 - inner) / 2, half = .41 / N, S = 4;
  for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    let r = 0, g = 0, b = 0, a = 0;
    for (let sy = 0; sy < S; sy++) for (let sx = 0; sx < S; sx++) {
      const u = ((x + (sx + .5) / S) / size - off) / inner, v = ((y + (sy + .5) / S) / size - off) / inner;
      const led = all.find(l => Math.abs(u - l.x) <= half && Math.abs(v - l.y) <= half);
      const c = led ? led.rgb : full ? GROUND : null; if (c) { r += c[0]; g += c[1]; b += c[2]; a++; }
    }
    const o = (y * size + x) * 4; if (a) { px[o] = r / a; px[o + 1] = g / a; px[o + 2] = b / a; px[o + 3] = 255 * a / (S * S); }
  }
  return px;
}
export const icon = (size, options) => png(size, size, markPixels(size, options));
/** Every icon file: its path in the site and its bytes. */
export const icons = () => ({
  'icons/icon-16.png': icon(16, { inner: 1 }), 'icons/icon-32.png': icon(32, { inner: .98 }), 'icons/icon-192.png': icon(192), 'icons/icon-512.png': icon(512),
  'icons/maskable-512.png': icon(512, { full: true, inner: .62 }), 'icons/apple-touch-icon.png': icon(180, { full: true, inner: .7 }),
  'icons/icon.svg': markSvg().replace('<svg ', '<svg xmlns="http://www.w3.org/2000/svg" ').replace(' aria-hidden="true"', '')
});
export const manifest = () => JSON.stringify({
  name: t('name'), short_name: t('name'), description: t('app.description'), start_url: './', scope: './', display: 'standalone', background_color: THEME, theme_color: THEME,
  icons: [{ src: 'icons/icon-192.png', sizes: '192x192', type: 'image/png', purpose: 'any' }, { src: 'icons/icon-512.png', sizes: '512x512', type: 'image/png', purpose: 'any' }, { src: 'icons/maskable-512.png', sizes: '512x512', type: 'image/png', purpose: 'maskable' }]
}, null, 2);
/** Tags for the head of a page `up` folders below the site's root ('' or '../'). */
export const head = up => `<link rel="manifest" href="${up}manifest.webmanifest"><meta name="theme-color" content="${THEME}"><link rel="icon" type="image/svg+xml" href="${up}icons/icon.svg"><link rel="icon" type="image/png" sizes="32x32" href="${up}icons/icon-32.png"><link rel="apple-touch-icon" href="${up}icons/apple-touch-icon.png"><meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="${t('name').replace(/"/g, '&quot;')}">`;
/** The registration of the service worker; nothing when the page is opened from disk. */
export const tail = up => `<script>if('serviceWorker'in navigator&&location.protocol.startsWith('http'))addEventListener('load',()=>navigator.serviceWorker.register('${up}sw.js').catch(()=>{}))</script>`;
/** The service worker: keeps the setup page for offline use. Pages come from the network when there is one (so a new version shows at
 *  once), the rest from the cache first; a new version has a new cache name and removes the old one. The callback page is never kept. */
export const worker = (version, files) => `// Now Playing ${version}: written by site/build.mjs
const CACHE = 'now-playing-${version}', FILES = ${JSON.stringify(files)};
self.addEventListener('install', e => e.waitUntil(caches.open(CACHE).then(c => c.addAll(FILES)).then(() => self.skipWaiting())));
self.addEventListener('activate', e => e.waitUntil(caches.keys().then(keys => Promise.all(keys.filter(k => k.startsWith('now-playing-') && k !== CACHE).map(k => caches.delete(k)))).then(() => self.clients.claim())));
self.addEventListener('fetch', e => {
  const r = e.request, u = new URL(r.url); if (r.method !== 'GET' || u.origin !== location.origin || u.pathname.includes('/callback/')) return;
  // Give a slow setup navigation three seconds before using the offline page.
  // Keep the network request alive to refresh the next visit.
  if (r.mode === 'navigate' && u.pathname === new URL('install/', self.registration.scope).pathname) {
    const key = new URL('install/index.html', self.registration.scope).href;
    const network = fetch(r);
    e.waitUntil(network.then(res => {
      if (res.ok) { const copy = res.clone(); return caches.open(CACHE).then(c => c.put(key, copy)); }
    }).catch(() => {}));
    const fallback = async () => (await caches.match(key)) || network;
    e.respondWith(Promise.race([network.catch(fallback), new Promise(resolve => setTimeout(resolve, 3000)).then(fallback)]));
    return;
  }
  if (r.mode === 'navigate') {
    e.respondWith(fetch(r).then(res => { if (res.ok) { const copy = res.clone(); caches.open(CACHE).then(c => c.put(r, copy)); } return res; })
      .catch(() => caches.match(r, { ignoreSearch: true }).then(m => m || caches.match(new URL('./', location).href))));
    return;
  }
  // Every file from the network first, as the page is: a page of one version with the stylesheet or scripts of another falls apart.
  // The copies are only for when there is no network.
  e.respondWith(fetch(r).then(res => { if (res.ok) { const copy = res.clone(); caches.open(CACHE).then(c => c.put(r, copy)); } return res; }).catch(() => caches.match(r, { ignoreSearch: true })));
});
`;
