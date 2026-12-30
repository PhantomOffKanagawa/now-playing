// The firmware's own code, compiled for this computer with the decoders it uses on the panel (test/core.cpp), and the agreements between
// files that no compiler checks: names of settings, choices in panel.yaml, the local API and its description.
import { it, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, readdirSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { root } from '../scripts/project.mjs';
import { compileCoreSources } from '../scripts/sources.mjs';

const part = join(root, 'firmware/components/artpanel'), lib = join(root, '.tools/pimoroni-pico/libraries'), read = f => readFileSync(join(part, f), 'utf8');
const yaml = readFileSync(join(root, 'firmware/panel.yaml'), 'utf8');
let dir, program, none = '';
/** Compiles test/core.cpp with the firmware's files and bitbank's decoders (scripts/sources.mjs). */
function compileCore(to, matrix = false) {
  const extra = matrix ? ['-DARTPANEL_SIDE=64'] : [];
  const objects = [], cc = (compiler, file, flags) => { const o = join(to, file.split('/').pop() + '.o'); execFileSync(compiler, [...extra, ...flags, '-c', file, '-o', o], { stdio: 'pipe' }); objects.push(o); };
  for (const s of compileCoreSources()) cc(s.compiler, s.file, s.flags);
  for (const f of [join(part, 'panel.cpp'), join(root, 'test/host_board.cpp'), join(root, 'test/core.cpp')]) cc('g++', f, [...compileCoreSources.flags, '-Wall', '-Wextra', '-Werror', '-Wno-misleading-indentation']);  // as the firmware is built (__init__.py)
  const out = join(to, 'core'); execFileSync('g++', ['-o', out, ...objects], { stdio: 'pipe' }); return out;
}
before(() => {
  try { execFileSync('g++', ['--version'], { stdio: 'pipe' }); } catch { none = 'no g++'; return; }
  try { readdirSync(join(lib, 'jpegdec')); } catch { none = "no Pimoroni repository in .tools: npm run esphome fetches it"; return; }
  dir = mkdtempSync(join(tmpdir(), 'np-core-')); program = compileCore(dir);
});
after(() => { if (dir) rmSync(dir, { recursive: true, force: true }); });

for (const [name, check] of [
  ["the player's attributes are taken as Home Assistant sends them, None included, and the progress runs on by the clock", 'media'],
  ['cover addresses: relative ones go to Home Assistant, Music Assistant is asked for 160 pixels, and a new token is the same cover', 'addresses'],
  ['the head of an answer, and a body in chunks split anywhere', 'http'],
  ['the window fills without waiting, slides over a file of any size, and says when the network failed', 'window'],
  ['JPEG (scaled while it decodes), PNG and GIF decode from the window; what they cannot read is refused with a reason', 'decode'],
  ['the shrink to 32x32 averages in linear light, crops, fits and enlarges', 'shrink'],
  ['what the screen shows playing, paused, idle, pushed and at night', 'decide'],
  ['settings are kept by name, read back, and erased only after the countdown', 'settings'],
  ['a cover goes from one core to the other, keys come back once, and the settings survive a restart', 'panel'],
  ['off Wi-Fi without the time the clock says so, and a panel never on Wi-Fi under this firmware shows how to set it up', 'offline'],
  ["Spotify: PKCE, the sign-in's address and state, its answers read in pieces of any size, the token, and when to ask next", 'spotify'],
]) it(name, t => {
  if (none) return t.skip(none);
  const r = spawnSync(program, [check, join(root, 'test/fixtures')], { encoding: 'utf8' }); if (r.stdout.trim()) t.diagnostic(r.stdout.trim()); assert.equal(r.status, 0, r.stdout + r.stderr);
});

it('media keys send a single displayed player ID even when several players are configured', () => {
  const actions = [...yaml.matchAll(/action: media_player\.(\w+), data: \{ entity_id: !lambda '([^']+)'/g)];
  assert.deepEqual(actions.map(m => m[1]).sort(), [
    'media_next_track', 'media_play_pause', 'media_previous_track', 'volume_down', 'volume_up',
  ]);
  for (const [, action, target] of actions) {
    assert.match(target, /id\(np\)\.shown_player\(\)/, action);
    assert.doesNotMatch(target, /kept_text\("player"\)/, action);
  }
});

it('every setting that the firmware or panel.yaml asks for by name exists', () => {
  const names = new Set([...read('settings.h').match(/SETTINGS\[\] = \{([^]*?)\n\};/)[1].matchAll(/\{"([a-z0-9-]+)"/g)].map(m => m[1])); assert.ok(names.size > 25);
  const asked = [];
  for (const [f, text] of [...['artpanel.cpp', 'artpanel.h', 'api.cpp', 'sources.cpp', 'panel.cpp', 'panel.h', 'spotify.cpp', 'fetch.cpp'].map(f => [f, read(f)]), ['panel.yaml', yaml]])
    for (const m of text.matchAll(/\b(?:keep|kept|kept_text|usually|n|s|w)\((?:id\(\w+\), )?"([a-z0-9-]+)"/g)) asked.push([f, m[1]]);
  assert.ok(asked.length > 60, 'found only ' + asked.length); assert.deepEqual(asked.filter(([, n]) => !names.has(n)), []);
});
it('the choices of each select in panel.yaml are the ones the firmware knows', () => {
  const options = id => { const m = new RegExp(`id: ${id}, [^\\n]*options: \\[([^\\]]*)\\]`).exec(yaml); assert.ok(m, id); return m[1].split(',').map(s => s.trim().replace(/^"|"$/g, '')); };
  const code = read('artpanel.cpp'); for (const [id, setting] of [['idle', 'idle'], ['paused', 'paused'], ['face', 'face'], ['over_face', 'over-face'], ['night', 'night'], ['night_does', 'night-does'], ['fit', 'fit']]) {
    const known = options(id); assert.ok(known.length >= 3, id);
    const compared = [...code.matchAll(new RegExp(`\\b(?:${setting.replace('-', '')}|${id.replace('_', '')}|by|nightBy|does|over|face|fit|idle|paused) == "([^"]+)"`, 'g'))].map(m => m[1]);
    for (const c of compared.filter(c => !['white'].includes(c))) assert.ok(Object.values({ idle: options('idle'), paused: options('paused'), face: options('face'), over: options('over_face'), night: options('night'), does: options('night_does'), fit: options('fit'), color: options('clock_color') }).some(l => l.includes(c)), `"${c}" is compared in artpanel.cpp and offered by no select`);
  }
  const colors = options('clock_color'); for (const c of colors.slice(1)) assert.match(code, new RegExp(`\\{"${c}", \\{`), `clock color ${c}`);
});
it('the local API answers every path of its description, and the description is valid JSON', () => {
  const api = JSON.parse(readFileSync(join(root, 'docs/openapi.json'), 'utf8')), code = read('api.cpp'); assert.equal(api.openapi, '3.1.0');
  for (const path of Object.keys(api.paths)) assert.ok(code.includes(`"${path}"`), path);
  for (const m of code.matchAll(/url == "(\/[^"]+)"/g)) assert.ok(api.paths[m[1]], `${m[1]} is answered and not described`);
});
it('the key event of panel.yaml has the types the blueprint listens for', () => {
  const types = /event_types: \[([^\]]*)\]/.exec(yaml)[1].split(',').map(s => s.trim()), blueprint = readFileSync(join(root, 'blueprints/now-playing-keys.yaml'), 'utf8');
  for (const m of blueprint.matchAll(/event_type == '(\w+)'/g)) assert.ok(types.includes(m[1]), m[1]);
  assert.ok(types.length >= 9); assert.equal([...blueprint.matchAll(/event_type == '(\w+)'/g)].length, types.length, 'one choice for every key');
});
it('a new panel follows nobody, looks for updates nowhere, and never writes a password to the log', () => {
  const start = Object.fromEntries([...yaml.split('\nesphome:')[0].matchAll(/^  (\w+): *("[^"]*"|[^#\n]*)/gm)].map(m => [m[1], m[2].trim()]));
  assert.equal(start.updates, '""'); assert.equal(start.player, '""'); assert.equal(start.hotspot_password, '""'); assert.equal(start.name, 'now-playing'); assert.equal(start.friendly_name, 'Now Playing');
  assert.match(yaml, /logs: \{ wifi: INFO, captive_portal: WARN, improv_serial: INFO \}/); assert.match(yaml, /homeassistant_states: true/);
  assert.match(yaml, /source: http:\/\/update\.invalid\/none\.json, update_interval: never/);
});
it('releases come from the workflows alone, with the four files of the build: through the API on Forgejo, with gh on GitHub', () => {
  const flow = readFileSync(join(root, '.forgejo/workflows/release.yml'), 'utf8');
  const hub = readFileSync(join(root, '.github/workflows/release.yml'), 'utf8');
  assert.match(hub, /gh release create "v\$VERSION"/); assert.match(hub, /releases\/latest\/download\/now-playing-cosmic-unicorn\.json/, 'panels from GitHub look at GitHub');
  for (const f of ['uf2', 'bin.gz', 'bin.gz.md5', 'json']) assert.ok(hub.includes(`now-playing-cosmic-unicorn.${f}"`), f);
  for (const use of hub.match(/uses: .*/g)) assert.match(use, /@[0-9a-f]{40} # v\d/, 'pinned to a commit: ' + use);
  const [check, publish] = hub.split('\n  release:\n');
  assert.match(check, /github.ref == 'refs\/heads\/main'/);
  assert.match(check, /npm test/);
  assert.doesNotMatch(check, /contents: write|secrets\.UPDATE_KEY|gh release create/);
  assert.match(publish, /needs: check[\s\S]+needs\.check\.outputs\.wanted == 'true'[\s\S]+environment: release/);
  assert.match(publish, /contents: write[\s\S]+secrets\.UPDATE_KEY/);
  assert.match(publish, /if \[ -z "\$KEY" \]; then .*exit 1;/);
  assert.match(publish, /VERSION: \$\{\{ needs\.check\.outputs\.version \}\}/);
  const pages = readFileSync(join(root, '.github/workflows/site.yml'), 'utf8');
  assert.match(pages, /node site\/build\.mjs --public --downloads/); assert.match(pages, /deploy-pages@[0-9a-f]{40}/);
  assert.match(flow, /runs-on: docker/); assert.match(flow, /image: node:22-bookworm/); assert.match(flow, /uses: https:\/\/code\.forgejo\.org\/actions\/checkout@v4/);
  assert.match(flow, /\$API\/releases\/\$id\/assets\?name=\$f/); assert.doesNotMatch(flow, /\bgh /);
  for (const f of ['uf2', 'bin.gz', 'bin.gz.md5', 'json']) assert.ok(flow.includes(`now-playing-cosmic-unicorn.${f} `) || flow.includes(`now-playing-cosmic-unicorn.${f};`), f);
  assert.match(flow, /No secret UPDATE_KEY: this release is built unsigned/);
});

it('MatrixPortal S3 renders every face and layout over native 64×64 artwork and exports full-resolution snapshots', t => {
  if (none) return t.skip(none);
  const out = join(dir, 'matrix');
  execFileSync('g++', ['-std=c++17', '-DARTPANEL_SIDE=64', '-I', part, join(root, 'test/matrix.cpp'), '-o', out]);
  execFileSync(out);
});

it('MatrixPortal decodes progressive JPEG thumbnails and baseline covers', t => {
  if (none) return t.skip(none);
  const executable = compileCore(mkdtempSync(join(dir,'s3-')), true);
  execFileSync(executable, ['decode',join(root,'test/fixtures')]);
});
