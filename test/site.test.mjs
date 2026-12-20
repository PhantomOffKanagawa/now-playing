// The setup site (site/): its words (site/text.md), its build, its links, the callback page's logic, Improv's packets, the firmware check,
// the panel's status and the NP1 protocol.
import { it } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { build, values } from '../site/build.mjs';
import { homeHost, target } from '../site/src/callback/callback.js';
import { packet, rpc, Reader, texts, TYPE, COMMAND, joinWifi } from '../site/src/improv.js';
import { uf2Problem } from '../site/src/uf2.js';
import { Panel } from '../site/src/panel.js';
import { newer, statusRows } from '../site/src/status.js';
import { check, parse, write, render, fill as fillText } from '../site/text.mjs';
import { LATEST, FILE } from '../scripts/project.mjs';

const N = '0123456789abcdef0123456789abcdef';

it('the site builds for its address, and every link and file it names is there', () => {
  const dir = mkdtempSync(join(tmpdir(), 'np-site-'));
  try {
    const r = build({ address: 'https://example.com/np/' }, dir), index = readFileSync(join(dir, 'index.html'), 'utf8'), cb = readFileSync(join(dir, 'callback/index.html'), 'utf8');
    assert.ok(!/\{\{[\w:.-]+\}\}/.test(index + cb), 'a placeholder was left');
    assert.ok(!/\{(version|file|releases|repository|callback|page)\}/.test(index.replace(/<script>globalThis\.NP_TEXT=.*?<\/script>/s, '')), 'a text placeholder was left');
    assert.ok(index.includes('<code id="redirect">https://example.com/np/callback/</code>'), 'the redirect URI to register');
    assert.ok(index.includes(`href="${LATEST}${FILE}.uf2"`) && index.includes(`${FILE}.uf2 (`), 'the download of the newest release, with its name and version');
    assert.ok(index.includes('href="https://developer.spotify.com/dashboard"') && index.includes('BOOTSEL') && index.includes('RPI-RP2') && index.includes('User Management') && index.includes('4.3.2.1'));
    assert.equal(index.match(/class="step" data-n="0\d"/g).length, 8, 'eight numbered steps');
    assert.equal(index.match(/<svg class="fig"/g).length, 4, 'four drawings');
    for (const id of ['connect-step', 'spotify']) assert.ok(index.includes(`id="${id}"`) && index.includes(`href="#${id}"`), id);
    for (const [page, text] of [['', index], ['callback/', cb]])
      for (const m of text.matchAll(/(?:href|src)="([^"#:]+)"/g)) { const f = join(dir, page, m[1].endsWith('/') ? m[1] + 'index.html' : m[1].split('?')[0]); assert.ok(existsSync(f), `${page || 'index'} names ${m[1]}, which is not there`); }
    for (const f of ['app.js', 'link.js', 'panel.js', 'improv.js', 'uf2.js', 'status.js', 'settings.js', 'text.js', 'callback/callback.js', 'callback/page.js', 'sw.js', 'manifest.webmanifest', 'icons/icon-192.png', 'icons/maskable-512.png', 'icons/icon.svg']) assert.ok(r.files.includes(f), f);
    const png = readFileSync(join(dir, 'icons/icon-512.png')); assert.equal(png.readUInt32BE(16), 512); assert.equal(png.subarray(1, 4).toString(), 'PNG');
    const m = JSON.parse(readFileSync(join(dir, 'manifest.webmanifest'), 'utf8')); assert.equal(m.name, 'Now Playing'); for (const i of m.icons) assert.ok(r.files.includes(i.src), i.src);
    const words = JSON.parse(/<script>globalThis\.NP_TEXT=(.*?)<\/script>/s.exec(index)[1]);
    assert.equal(words['wifi.err.join'][0].slice(0, 30), 'The panel could not join that ', 'the texts for the scripts are in the page');
    assert.ok(cb.includes('globalThis.NP_TEXT') && JSON.parse(/<script>globalThis\.NP_TEXT=(.*?)<\/script>/s.exec(cb)[1])['cb.public'], 'and in the callback page');
    for (const [file, html] of [['app.js', index], ['settings.js', index]]) for (const m of readFileSync(join(dir, file), 'utf8').matchAll(/\$\('(\w+)'\)/g)) assert.ok(html.includes(`id="${m[1]}"`), `${file} wants #${m[1]}`);
    assert.ok(!readFileSync(join(dir, 'sw.js'), 'utf8').match(/FILES = .*callback/), 'the callback page is never cached');
  } finally { rmSync(dir, { recursive: true, force: true }); }
  assert.throws(() => values({ address: 'https://example.com/np' })); assert.throws(() => values({ address: 'javascript:alert(1)/' }));
});

it("the callback page sends the browser on to the panel in the home's network, and nowhere else", () => {
  assert.deepEqual(target(`?code=AQB-x_y&state=np1_${N}_192.168.1.50`), { go: `http://192.168.1.50/spotify/callback?code=AQB-x_y&state=np1_${N}_192.168.1.50`, host: '192.168.1.50', error: null });
  assert.equal(target(`?code=c&state=np1_${N}_now-playing.local:8080`).go, `http://now-playing.local:8080/spotify/callback?code=c&state=np1_${N}_now-playing.local%3A8080`);
  assert.equal(target(`?error=access_denied&state=np1_${N}_10.0.0.7`).go, `http://10.0.0.7/spotify/callback?error=access_denied&state=np1_${N}_10.0.0.7`);
  for (const host of ['evil.example.com', '8.8.8.8', '172.32.0.1', '192.169.1.1', 'a.local@evil.com', 'x.local/evil', '192.168.1.1:99999', '', '[::1]', 'local', '192.168.1.256'])
    assert.ok(target(`?code=c&state=np1_${N}_${encodeURIComponent(host)}`).problem, host);
  for (const host of ['10.1.2.3', '172.16.0.1', '172.31.255.254', '169.254.10.20', 'kitchen-panel.local', 'np.home.local:80']) assert.ok(homeHost(host), host);
  assert.ok(target('').problem); assert.ok(target(`?code=c&state=np1_short_192.168.1.2`).problem); assert.ok(target(`?state=np1_${N}_192.168.1.2`).problem);
  assert.ok(target(`?code=c&state=np1_${N.toUpperCase()}_192.168.1.2`).problem, 'the panel writes small hex digits');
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

it('only a UF2 file for the RP2040 is copied to the panel', () => {
  const block = (family = 0xe48bff56) => { const b = new Uint8Array(512), v = new DataView(b.buffer); v.setUint32(0, 0x0a324655, true); v.setUint32(4, 0x9e5d5157, true); v.setUint32(8, 0x2000, true); v.setUint32(28, family, true); v.setUint32(508, 0x0ab16f30, true); return b; };
  const two = new Uint8Array(1024); two.set(block()); two.set(block(), 512); assert.equal(uf2Problem(two), null);
  assert.equal(uf2Problem(block(0xe48bff59)), 'uf2.chip'); assert.equal(uf2Problem(new Uint8Array(600)), 'uf2.partial'); assert.equal(uf2Problem(new Uint8Array(512)), 'uf2.not'); assert.equal(uf2Problem(new Uint8Array(3)), 'uf2.small');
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
  const rows = statusRows({ name: 'Now Playing', version: '0.2.1', address: '192.168.1.50', wifi: true, own_network: 'opens when Wi-Fi is lost' }, { source: 'both', spotify: 'signed in as x', memory_free: 40960, now_playing: 'Song - Artist' }, '0.2.3');
  const by = k => rows.find(r => r.key === k);
  assert.deepEqual(by('status.version').note, { key: 'status.newer', vars: { site: '0.2.3', panel: '0.2.1' } });
  assert.deepEqual(by('status.wifi').value, { key: 'status.on', vars: { address: '192.168.1.50' } }); assert.equal(by('status.address').link, 'http://192.168.1.50/');
  assert.equal(by('status.own').value.text, 'opens when Wi-Fi is lost'); assert.deepEqual(by('status.spotify').value, { key: 'status.signedin' }); assert.equal(by('status.memory').value.text, '40 KB');
  const old = statusRows({ name: 'Now Playing', version: '0.2.3', address: '' }, {}, '0.2.3');
  assert.deepEqual(old.find(r => r.key === 'status.wifi').value, { key: 'status.off' }, 'an older panel without `wifi`: no address, no Wi-Fi');
  assert.ok(!old.some(r => r.key === 'status.address' || r.key === 'status.own' || r.key === 'status.spotify')); assert.deepEqual(old[1].tag, { key: 'status.current' });
});
