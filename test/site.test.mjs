// The setup site (site/): its build, its links, the callback page's logic, Improv's packets, the firmware check and the NP1 protocol.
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
import { LATEST, FILE } from '../scripts/project.mjs';

const N = '0123456789abcdef0123456789abcdef';

it('the site builds for its address, and every link and file it names is there', () => {
  const dir = mkdtempSync(join(tmpdir(), 'np-site-'));
  try {
    const r = build({ address: 'https://example.com/np/' }, dir), index = readFileSync(join(dir, 'index.html'), 'utf8'), cb = readFileSync(join(dir, 'callback/index.html'), 'utf8');
    assert.ok(!/\{\{\w+\}\}/.test(index + cb), 'a placeholder was left');
    assert.ok(index.includes('<code id="redirect">https://example.com/np/callback/</code>'), 'the redirect URI to register');
    assert.ok(index.includes(`href="${LATEST}${FILE}.uf2"`), 'the download of the newest release');
    assert.ok(index.includes('href="https://developer.spotify.com/dashboard"') && index.includes('BOOTSEL') && index.includes('RPI-RP2') && index.includes('User Management'));
    for (const id of ['install', 'wifi', 'spotify', 'ha', 'settings', 'log']) assert.ok(index.includes(`id="${id}"`) && index.includes(`href="#${id}"`), id);
    for (const [page, text] of [['', index], ['callback/', cb]])
      for (const m of text.matchAll(/(?:href|src)="([^"#:]+)"/g)) { const f = join(dir, page, m[1].endsWith('/') ? m[1] + 'index.html' : m[1]); assert.ok(existsSync(f), `${page || 'index'} names ${m[1]}, which is not there`); }
    for (const f of ['app.js', 'link.js', 'panel.js', 'improv.js', 'uf2.js', 'callback/callback.js', 'sw.js', 'manifest.webmanifest']) assert.ok(r.files.includes(f), f);
    const js = readFileSync(join(dir, 'app.js'), 'utf8'); for (const m of js.matchAll(/\$\('(\w+)'\)/g)) assert.ok(index.includes(`id="${m[1]}"`), 'app.js wants #' + m[1]);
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
  await assert.rejects(joinWifi(fake([packet(TYPE.ERROR, [3])]), 'a', 'b'), /could not join/);
  await assert.rejects(joinWifi(fake([]), 'a', 'b', { wait: 20 }), /no answer/);
});

it('only a UF2 file for the RP2040 is copied to the panel', () => {
  const block = (family = 0xe48bff56) => { const b = new Uint8Array(512), v = new DataView(b.buffer); v.setUint32(0, 0x0a324655, true); v.setUint32(4, 0x9e5d5157, true); v.setUint32(8, 0x2000, true); v.setUint32(28, family, true); v.setUint32(508, 0x0ab16f30, true); return b; };
  const two = new Uint8Array(1024); two.set(block()); two.set(block(), 512); assert.equal(uf2Problem(two), null);
  assert.match(uf2Problem(block(0xe48bff59)), /not for the RP2040/); assert.match(uf2Problem(new Uint8Array(600)), /multiple of 512/); assert.match(uf2Problem(new Uint8Array(512)), /not a UF2/); assert.match(uf2Problem(new Uint8Array(3)), /too small/);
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
