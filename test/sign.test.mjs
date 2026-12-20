// Signed updates: the check that runs on the panel (verify.h and verify.cpp, copied from the sister project Tidepool), compiled for this
// computer, against what the build writes (scripts/sign.mjs). The keys here are made for the test in a folder of its own and thrown away.
import { it, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { createHash, generateKeyPairSync, randomBytes } from 'node:crypto';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { gunzipSync, gzipSync } from 'node:zlib';
import { root } from '../scripts/project.mjs';
import { keyHeader, manifest, mustNotHold, newKey, programOf, publicHalf, sign, signedProgram } from '../scripts/sign.mjs';

const part = join(root, 'firmware/components/artpanel'), pem = bits => generateKeyPairSync('rsa', { modulusLength: bits }).privateKey.export({ type: 'pkcs8', format: 'pem' });
const mine = pem(3072), other = pem(3072), gz = gzipSync(randomBytes(30000)), signed = sign(gz, mine);
let dir, program, none = false, count = 0;
before(() => {
  dir = mkdtempSync(join(tmpdir(), 'np-sign-')); try { execFileSync('g++', ['--version'], { stdio: 'pipe' }); } catch { none = true; return; }
  writeFileSync(join(dir, 'update_key.h'), keyHeader(mine, true)); program = join(dir, 'sign');
  execFileSync('g++', ['-O1', '-std=c++17', '-Wall', '-Werror', '-Wno-misleading-indentation', '-I' + part, '-I' + dir, '-o', program, join(root, 'test/sign.cpp')], { stdio: 'pipe' });
});
after(() => { if (dir) rmSync(dir, { recursive: true, force: true }); });
const put = bytes => { const f = join(dir, 'f' + count++); writeFileSync(f, bytes); return f; }, ask = (...words) => spawnSync(program, words, { encoding: 'utf8' });
const panel = (file, key = mine) => { const r = ask('file', put(publicHalf(key).modulus), put(file)); assert.ok(r.status === 0 || r.status === 1, r.stdout + r.stderr); return Number(r.stdout); };
const changed = (file, at, by = 1) => { const b = Buffer.from(file); b[at] ^= by; return b; };

it('a file signed with the key is taken, and what is installed is the program without the signature', t => {
  if (none) return t.skip('no g++');
  assert.equal(panel(signed), gz.length); assert.equal(signed.length, gz.length + 384 + 4); assert.deepEqual(gunzipSync(signed.subarray(0, gz.length)), gunzipSync(gz));
});
it('one changed byte, a shorter file, another key or no signature is refused', t => {
  if (none) return t.skip('no g++');
  for (const at of [0, 5000, gz.length - 1, gz.length, gz.length + 200, signed.length - 4, signed.length - 1]) assert.equal(panel(changed(signed, at)), 0, 'byte ' + at);
  for (const n of [1, 4, 388, signed.length - 1]) assert.equal(panel(signed.subarray(0, signed.length - n)), 0, n + ' bytes shorter');
  assert.equal(panel(sign(gz, other)), 0); assert.equal(panel(signed, other), 0); assert.equal(panel(gz), 0);
});
it('a build without a key installs what it is sent; one with a key takes only signed files from an address; a gift takes nothing else at all', t => {
  if (none) return t.skip('no g++');
  const name = publicHalf(mine).name, plain = gz.length, files = { plain: gz, signed, 'signed by another': sign(gz, other) };
  const no = 'refused: no signature', wrong = 'refused: not signed with key ' + name, bare = 'refused: a signed file where none is checked', took = n => 'installed ' + n;
  for (const [build, head, expect] of [
    ['no key', keyHeader('', false), { local: { plain: took(plain), signed: bare }, fetched: { plain: took(plain), signed: bare } }],
    ['a key', keyHeader(mine, false), { local: { plain: took(plain), signed: bare }, fetched: { plain: no, signed: took(plain), 'signed by another': wrong } }],
    ['a gift', keyHeader(mine, true), { local: { plain: no, signed: took(plain), 'signed by another': wrong }, fetched: { plain: no, signed: took(plain), 'signed by another': wrong } }],
  ]) {
    const at = join(dir, 'device' + count++), device = join(at, 'device'); mkdirSync(at); writeFileSync(join(at, 'update_key.h'), head);
    execFileSync('g++', ['-O1', '-std=c++17', '-Wall', '-Werror', '-Wno-misleading-indentation', '-I' + part, '-I' + at, '-I' + join(root, 'test/sign-device'), '-o', device, join(root, 'test/sign-device.cpp')], { stdio: 'pipe' });
    for (const [way, cases] of Object.entries(expect)) for (const [file, want] of Object.entries(cases)) { const r = spawnSync(device, [way, put(files[file])], { encoding: 'utf8' }); assert.equal(r.stdout.trim(), want, `a build with ${build}, ${way}, ${file}: ${r.stderr}`); }
  }
});
it('the build signs what it publishes, and the manifest describes the signed file', () => {
  assert.deepEqual(signedProgram(signed, mine), signed.subarray(0, gz.length)); assert.equal(signedProgram(signed, other), null); assert.equal(signedProgram(gz, mine), null);
  assert.deepEqual(programOf(signed), gz); assert.deepEqual(programOf(gz), gz);
  const m = manifest('0.1.0', 'now-playing-cosmic-unicorn.bin.gz', signed); assert.equal(m.name, 'Now Playing'); assert.equal(m.builds[0].ota.md5, createHash('md5').update(signed).digest('hex'));
  assert.match(keyHeader(mine, true), /#define UPDATE_KEY_BYTES 384\n/); assert.doesNotMatch(keyHeader(mine, true), /PRIVATE|BEGIN/); assert.match(keyHeader('', false), /#define UPDATE_KEY_BYTES 0\n/);
});
it('a key is made once, readable only by its owner, and never replaced', () => {
  const file = join(dir, 'made/update-key.pem'); newKey(file); const made = readFileSync(file, 'utf8');
  assert.match(made, /BEGIN PRIVATE KEY/); assert.equal(statSync(file).mode & 0o077, 0); assert.throws(() => newKey(file), /not replaced/); assert.equal(readFileSync(file, 'utf8'), made);
});
it('a program that holds a line of the leak list or this computer\'s home folder is caught, and the finding never repeats the secret', () => {
  const found = mustNotHold(Buffer.from('xx my-wifi-password xx'), '# a comment\nmy-wifi-password\n'); assert.deepEqual(found, ['line 2 of private/leaks.txt']);
  assert.deepEqual(mustNotHold(Buffer.from('nothing here'), 'my-wifi-password\n'), []);
});
