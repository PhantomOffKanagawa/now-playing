// The setup site (site/): its words (site/text.md), its build, its links, the Spotify sign-in (PKCE) and its callback page, Improv's packets,
// the panel's status and the NP1 protocol.
import { it } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { clockCard } from '../dashboard/bundle.mjs';
import { build, values } from '../site/build.mjs';
import { KEYS, SCOPE, authorizeUrl, challenge, exchange, isClient, outcome, signInText, tokenBody, verifier } from '../site/src/spotify.js';
import { packet, rpc, Reader, texts, TYPE, COMMAND, joinWifi } from '../site/src/improv.js';
import { Panel } from '../site/src/panel.js';
import { newer, statusRows } from '../site/src/status.js';
import { check, parse, write, render, fill as fillText } from '../site/text.mjs';
import { LATEST, FILE } from '../scripts/project.mjs';

const N = '0123456789abcdef0123456789abcdef';

it('the site builds for its address: a welcome page, the install page, the callback page, and every link and file they name is there', () => {
  const dir = mkdtempSync(join(tmpdir(), 'np-site-'));
  try {
    const r = build({ address: 'https://example.com/np/' }, dir), index = readFileSync(join(dir, 'install/index.html'), 'utf8'), cb = readFileSync(join(dir, 'callback/index.html'), 'utf8'), home = readFileSync(join(dir, 'index.html'), 'utf8');
    assert.ok(!/\{\{[\w:.-]+\}\}/.test(index + cb + home), 'a placeholder was left');
    assert.ok(home.includes('href="install/"') && home.includes('href="install/#spotify"') && home.includes('href="https://git.spooo.ky/PhantomOffKanagawa/now-playing"') && home.match(/<figure/g).length === 4 && home.includes('pictures/cover-title.png'), 'the welcome page: the way to the install page and its Spotify step, the source, four pictures');
    assert.ok(home.includes('<title>Now Playing: the cover of what plays') && /src="clocks\.[a-f0-9]{10}\.js"/.test(home) && !home.includes('src="app.js') && !home.includes('id="connect"'), 'the welcome page previews clocks and leaves USB to the install page');
    assert.ok(home.includes('download="now-playing-clock.js"') && home.includes('id="clock-demo"'));
    const card = readFileSync(join(dir, 'now-playing-clock.js'), 'utf8');
    assert.ok(card.includes("customElements.define('now-playing-clock'") && !card.includes('__WASM__'));
    assert.equal(card, clockCard(), 'the preview and card download must match the dashboard bundle');
    const modules = [...card.matchAll(/instantiate\('([^']+)'\)/g)];
    assert.equal(modules.length, 2);
    for (const [, encoded] of modules) assert.ok(WebAssembly.validate(Buffer.from(encoded,'base64')));
    assert.ok(home.includes('id="preview-board"') && home.includes('MatrixPortal S3'));
    assert.ok(index.includes('href="'+LATEST+'now-playing-matrix-portal-s3.factory.bin"') && index.includes('https://web.esphome.io/'));
    assert.ok(!/\{(version|file|releases|repository|callback|page)\}/.test(index.replace(/<script>globalThis\.NP_TEXT=.*?<\/script>/s, '')), 'a text placeholder was left');
    assert.ok(index.includes('<code id="redirect">https://example.com/np/callback/</code>'), 'the redirect URI to register');
    assert.ok(index.includes(`href="${LATEST}${FILE}.uf2"`) && index.includes(`${FILE}.uf2 (`), 'the download of the newest release, with its name and version');
    assert.ok(index.includes('href="https://developer.spotify.com/dashboard"') && index.includes('BOOTSEL') && index.includes('RPI-RP2') && index.includes('User Management') && index.includes('4.3.2.1') && index.includes('Music Assistant'));
    for (const branch of ['matrix-only','pico-only']) {
      const start = index.indexOf('class="'+branch+'"');
      const end = index.indexOf(branch==='matrix-only'?'class="pico-only"':'data-n="04"', start);
      const first = index.slice(start,end);
      assert.deepEqual([...first.matchAll(/data-n="(0\d)"/g)].map(m=>m[1]), ['01','02','03']);
      assert.equal(first.includes('BOOTSEL'), branch==='pico-only');
      assert.equal(first.includes('.factory.bin'), branch==='matrix-only');
    }
    assert.deepEqual([...index.matchAll(/data-n="(0[4-7])"/g)].map(m=>m[1]),['04','05','06','07']);
    assert.equal(index.match(/<svg class="fig"/g).length, 4, 'four drawings');
    for (const id of ['connect-step', 'spotify']) assert.ok(index.includes(`id="${id}"`) && index.includes(`href="#${id}"`), id);
    for (const id of ['ha', 'settings-step', 'signin', 'client', 'hand', 'paste', 'signintext', 'forget', 'wifi', 'status']) assert.ok(index.includes(`id="${id}"`), id);
    assert.ok(index.indexOf('id="connect-step"') < index.indexOf('id="ha"') && index.indexOf('id="ha"') < index.indexOf('id="spotify"') && index.indexOf('id="spotify"') < index.indexOf('id="settings-step"'), 'Wi-Fi, Home Assistant, Spotify, settings');
    assert.ok(index.indexOf('id="connect"') > index.indexOf('id="connect-step"') && index.indexOf('id="wifi"') < index.indexOf('<h4>With a phone'), 'the USB connection and the Wi-Fi form live in step 4');
    assert.ok(!/Tuneshine|\/spotify\b|127\.0\.0\.1|showDirectoryPicker|Choose the \.uf2/.test(index), 'nothing about the panel\'s own Spotify page, the old hop or the copy widget');
    assert.ok(cb.includes('data-callback="https://example.com/np/callback/"') && cb.includes('href="../install/#spotify"'), 'the callback page knows the redirect URI and the way back');
    assert.ok(index.includes('id="spotify-form"') && index.includes('href="../"'), 'the install page lives one folder down and finds its files and the welcome page');
    for (const [page, text] of [['', home], ['install/', index], ['callback/', cb]])
      for (const m of text.matchAll(/(?:href|src)="([^"#:]+)"/g)) { const f = join(dir, page, m[1].endsWith('/') ? m[1] + 'index.html' : m[1].split('?')[0]); assert.ok(existsSync(f), `${page || 'index'} names ${m[1]}, which is not there`); }
    for (const f of ['app.js', 'link.js', 'panel.js', 'improv.js', 'spotify.js', 'status.js', 'settings.js', 'text.js', 'callback/page.js', 'sw.js', 'manifest.webmanifest', 'icons/icon-192.png', 'icons/maskable-512.png', 'icons/icon.svg']) assert.ok(r.files.includes(f), f);
    const png = readFileSync(join(dir, 'icons/icon-512.png')); assert.equal(png.readUInt32BE(16), 512); assert.equal(png.subarray(1, 4).toString(), 'PNG');
    const m = JSON.parse(readFileSync(join(dir, 'manifest.webmanifest'), 'utf8')); assert.equal(m.name, 'Now Playing'); for (const i of m.icons) assert.ok(r.files.includes(i.src), i.src);
    const words = JSON.parse(/<script>globalThis\.NP_TEXT=(.*?)<\/script>/s.exec(index)[1]);
    assert.equal(words['wifi.err.join'][0].slice(0, 30), 'The panel could not join that ', 'the texts for the scripts are in the page');
    assert.ok(cb.includes('globalThis.NP_TEXT') && JSON.parse(/<script>globalThis\.NP_TEXT=(.*?)<\/script>/s.exec(cb)[1])['cb.state'], 'and in the callback page');
    for (const [file, html] of [['app.js', index], ['settings.js', index]]) for (const m of readFileSync(join(dir, file), 'utf8').matchAll(/\$\('(\w+)'\)/g)) assert.ok(html.includes(`id="${m[1]}"`), `${file} wants #${m[1]}`);
    const page = readFileSync(join(dir, 'callback/page.js'), 'utf8'), app = readFileSync(join(dir, 'app.js'), 'utf8');
    assert.ok(page.includes('../spotify.js') && page.includes("location.replace('../install/#spotify')") && !/http:\/\/\$\{|spotify\/callback|homeHost|console\./.test(page), 'the callback page trades the code and comes back here; it never sends the browser to the panel');
    assert.ok(app.includes("set('spotify_sign-in'") && !/console\.(log|info)/.test(app), 'the page hands the sign-in to the panel over USB');
    const sw = readFileSync(join(dir, 'sw.js'), 'utf8'); assert.ok(!sw.match(/FILES = .*callback/) && sw.includes('"install/index.html"') && sw.includes('"pictures/cover-title.png"'), 'the callback page is never cached; the install page and the pictures are');
    const pub = build({ downloads: 'https://github.com/PhantomOffKanagawa/now-playing/releases/latest/download/', public: true }, dir);
    const pubIndex = readFileSync(join(dir, 'install/index.html'), 'utf8'), pubHome = readFileSync(join(dir, 'index.html'), 'utf8');
    const pubCallback = readFileSync(join(dir, 'callback/index.html'), 'utf8');
    const redirect = 'https://nowplaying.spooo.ky/callback/';
    assert.ok(pubIndex.includes(`<code id="redirect">${redirect}</code>`));
    assert.ok(pubCallback.includes(`data-callback="${redirect}"`));
    assert.ok(card.includes('https://nowplaying.spooo.ky/install/#spotify'));
    assert.match(pubHome, /styles\.[a-f0-9]{10}\.css"/);
    for (const html of [pubIndex, pubCallback]) {
      assert.match(html, /<style>[^]*?<\/style>/);
      assert.match(html, /<script type="module">[^]*?data:text\/javascript;base64,/);
      assert.doesNotMatch(html, /rel="stylesheet"|<script[^>]+src=|^import .* from ['"]\./m);
    }
    assert.ok(!pubIndex.includes('private for now') && pubIndex.includes('href="https://github.com/PhantomOffKanagawa/now-playing/releases/latest/download/now-playing-cosmic-unicorn.uf2"') && pubHome.includes('href="https://github.com/PhantomOffKanagawa/now-playing"') && pub.values.repository.startsWith('https://github.com/'), 'built --public for GitHub: no note about signing in, and every link goes to GitHub');
  } finally { rmSync(dir, { recursive: true, force: true }); }
  assert.throws(() => values({ address: 'https://example.com/np' })); assert.throws(() => values({ address: 'javascript:alert(1)/' }));
});

it('the Spotify sign-in: PKCE as Spotify wants it, the state checked, and the token traded in the browser', async () => {
  assert.ok(isClient(N) && isClient(N.toUpperCase()) && !isClient(N.slice(1)) && !isClient(N + 'a') && !isClient(''));
  const v = verifier(); assert.match(v, /^[A-Za-z0-9_-]{64}$/); assert.notEqual(v, verifier());
  assert.equal(await challenge('dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk'), 'E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM', 'the S256 example of RFC 7636');
  const u = new URL(authorizeUrl({ client: N, redirect: 'https://example.com/np/callback/', challenge: 'abc', state: 'st' }));
  assert.equal(u.origin + u.pathname, 'https://accounts.spotify.com/authorize');
  assert.deepEqual(Object.fromEntries(u.searchParams), { response_type: 'code', client_id: N, scope: SCOPE, redirect_uri: 'https://example.com/np/callback/', code_challenge_method: 'S256', code_challenge: 'abc', state: 'st' });
  assert.equal(SCOPE, 'user-read-playback-state user-read-currently-playing user-modify-playback-state');
  const kept = { state: 'st', verifier: 'v'.repeat(64), client: N };
  assert.deepEqual(outcome('?code=AQB-x&state=st', kept), { code: 'AQB-x', client: N, verifier: kept.verifier });
  assert.deepEqual(outcome('?error=access_denied&state=st', kept), { problem: 'cb.denied', error: 'access_denied' });
  assert.equal(outcome('?code=c&state=other', kept).problem, 'cb.state'); assert.equal(outcome('?code=c&state=st', { ...kept, verifier: null }).problem, 'cb.state');
  assert.equal(outcome('?state=st', kept).problem, 'cb.nocode'); assert.equal(outcome('', kept).problem, 'cb.none'); assert.equal(outcome('?code=c', {}).problem, 'cb.state');
  assert.equal(tokenBody({ code: 'c d', redirect: 'https://example.com/np/callback/', client: N, verifier: 'v' }), `grant_type=authorization_code&code=c+d&redirect_uri=https%3A%2F%2Fexample.com%2Fnp%2Fcallback%2F&client_id=${N}&code_verifier=v`);
  const calls = [], fake = (ok, json) => async (url, init) => { calls.push({ url, init }); return { ok, status: ok ? 200 : 400, json: async () => json }; };
  assert.equal(await exchange({ code: 'c', redirect: 'r', client: N, verifier: 'v' }, fake(true, { access_token: 'a', refresh_token: 'R' })), 'R');
  assert.equal(calls[0].url, 'https://accounts.spotify.com/api/token'); assert.equal(calls[0].init.method, 'POST'); assert.equal(calls[0].init.headers['Content-Type'], 'application/x-www-form-urlencoded'); assert.ok(calls[0].init.body.includes('code_verifier=v'));
  await assert.rejects(exchange({ code: 'c', redirect: 'r', client: N, verifier: 'v' }, fake(false, { error: 'invalid_grant', error_description: 'Invalid authorization code' })), /Invalid authorization code/);
  await assert.rejects(exchange({ code: 'c', redirect: 'r', client: N, verifier: 'v' }, async () => { throw new TypeError('Failed to fetch'); }), /no connection/);
  assert.equal(signInText(N, 'R'), `${N}:R`); assert.deepEqual(Object.values(KEYS).sort(), ['np.spotify.client', 'np.spotify.signin', 'np.spotify.state', 'np.spotify.verifier']);
});

it("Improv's packets: Wi-Fi settings as ESPHome reads them, and answers found among the log's lines", () => {
  const p = rpc(COMMAND.WIFI, 'Home', 'pass');
  assert.deepEqual([...p], [73, 77, 80, 82, 79, 86, 1, 3, 12, 1, 10, 4, 72, 111, 109, 101, 4, 112, 97, 115, 115, (73 + 77 + 80 + 82 + 79 + 86 + 1 + 3 + 12 + 1 + 10 + 4 + 72 + 111 + 109 + 101 + 4 + 112 + 97 + 115 + 115) & 255, 10]);
  const result = packet(TYPE.RESULT, [1, 21, 20, ...new TextEncoder().encode('http://192.168.1.50/')]), state = packet(TYPE.STATE, [3]);
  const r = new Reader(), log = new TextEncoder().encode('[I][wifi]: connecting\r\nIMPROV junk\n'), all = [...log, ...state, ...log, ...result];
  const got = []; for (let i = 0; i < all.length; i += 5) got.push(...r.push(all.slice(i, i + 5)));
  assert.deepEqual(got.map(g => g.type), [TYPE.STATE, TYPE.RESULT]); assert.deepEqual(texts(got[1].data), ['http://192.168.1.50/']);
  const bad = [...state]; bad[10]++; assert.deepEqual(new Reader().push(bad), []);
  assert.throws(() => rpc(COMMAND.WIFI, 'x'.repeat(256), ''));
});

it('the panel joins the Wi-Fi through Improv, and a wrong password says so', async () => {
  const fake = answer => { const fns = new Set(); return { onBytes: f => { fns.add(f); return () => fns.delete(f); }, writeBytes: async () => setTimeout(() => { for (const f of fns) for (const p of answer) f(p); }, 1) }; };
  assert.equal(await joinWifi(fake([packet(TYPE.STATE, [3]), packet(TYPE.STATE, [4]), packet(TYPE.RESULT, [1, 9, 8, ...new TextEncoder().encode('http://x')])]), 'a', 'b'), 'http://x');
  await assert.rejects(joinWifi(fake([packet(TYPE.ERROR, [3])]), 'a', 'b'), { key: 'wifi.err.join' });
  await assert.rejects(joinWifi(fake([packet(TYPE.ERROR, [9])]), 'a', 'b'), { key: 'wifi.err.other' });
  await assert.rejects(joinWifi(fake([]), 'a', 'b', { wait: 20 }), { key: 'wifi.err.timeout' });
});

it('NP1 over the cable: a reply is gathered by its number, and a refusal is an error', async () => {
  const lines = new Set(), sent = [];
  const link = { onLine: f => lines.add(f), write: async l => { sent.push(l); const seq = +l.trim().split(' ')[1], cmd = l.trim().split(' ').slice(2).join(' ');
    setTimeout(() => { for (const f of lines) { f('[D][x]: a log line'); if (cmd === 'list') { f(`NP1 {"seq":${seq},"id":"source","kind":"select","value":"both","i":1}`); f(`NP1 {"seq":${seq},"id":"source","from":0,"options":["Home Assistant","Spotify","both"]}`); }
      f(cmd.startsWith('set nothing') ? `NP1 {"seq":${seq},"ok":false,"error":"no such thing"}` : `NP1 {"seq":${seq},"ok":true,"np":1}`); } }, 1); } };
  const p = new Panel(link);
  const things = await p.list(); assert.deepEqual(things[0].choices, ['Home Assistant', 'Spotify', 'both']);
  assert.equal((await p.set('spotify_client_id', N)).ok, true); assert.ok(sent.at(-1).endsWith(`set spotify_client_id ${N}`) && sent.at(-1).startsWith('\nNP1 '));
  await assert.rejects(p.set('nothing', 1), /no such thing/);
});

it('every word of the site is in site/text.md, used, with its placeholders, and the file is in its regular form', () => {
  const { errors, doc } = check(); assert.deepEqual(errors, []);
  const src = readFileSync(new URL('../site/text.md', import.meta.url), 'utf8'); assert.equal(write(parse(src)), src);
  assert.throws(() => parse('## A\n\n### Bad Key\n\ntext\n'), /line 3/);
  const r = render('A **b** and `c` [d](https://x.org) \\*e\\*.\n\nNext {n}.');
  assert.equal(r.plain, 'A b and c d *e*.\n\nNext {n}.'); assert.equal(r.paras, '<p>A <b>b</b> and <code>c</code> <a href="https://x.org" target="_blank" rel="noopener">d</a> *e*.</p><p>Next {n}.</p>');
  assert.equal(fillText('{n} <', { n: '<i>' }, true), '&lt;i&gt; <'); assert.ok(doc.sections.length > 10);
});

it("the panel's status: its Wi-Fi, its own network, Spotify, and a newer version when there is one", () => {
  assert.ok(newer('0.2.10', '0.2.9') && newer('1.0.0', '0.9.9') && !newer('0.2.2', '0.2.2') && !newer('0.2.1', '0.2.2') && !newer('dev', '0.2.2'));
  const rows = statusRows({ name: 'Now Playing', version: '0.2.1', board: 'cosmic-unicorn', address: '192.168.1.50', wifi: true, own_network: 'opens when Wi-Fi is lost' }, { source: 'both', spotify: 'signed in as x', memory_free: 40960, now_playing: 'Song - Artist', media_player: 'media_player.living_room  media_player.kitchen' }, '0.2.3');
  const by = k => rows.find(r => r.key === k);
  assert.deepEqual(by('status.version').note, { key: 'status.newer', vars: { site: '0.2.3', panel: '0.2.1' } });
  assert.deepEqual(by('status.wifi').value, { key: 'status.on', vars: { address: '192.168.1.50' } }); assert.equal(by('status.address').link, 'http://192.168.1.50/');
  assert.equal(by('status.own').value.text, 'opens when Wi-Fi is lost'); assert.deepEqual(by('status.spotify').value, { key: 'status.signedin' }); assert.equal(by('status.memory').value.text, '40 KB');
  assert.equal(by('status.board').value.text, 'cosmic-unicorn'); assert.equal(by('status.player').value.text, 'media_player.living_room, media_player.kitchen', 'several players, as the panel keeps them');
  assert.equal(statusRows({ board:'matrix_portal_s3' }).find(row=>row.key==='status.board').value.text, 'MatrixPortal S3 · 64×64');
  const old = statusRows({ name: 'Now Playing', version: '0.2.3', address: '' }, {}, '0.2.3');
  assert.deepEqual(old.find(r => r.key === 'status.wifi').value, { key: 'status.off' }, 'an older panel without `wifi`: no address, no Wi-Fi');
  assert.ok(!old.some(r => r.key === 'status.address' || r.key === 'status.own' || r.key === 'status.spotify' || r.key === 'status.board')); assert.deepEqual(old[1].tag, { key: 'status.current' });
});
