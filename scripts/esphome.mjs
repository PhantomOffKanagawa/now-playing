// npm run esphome: the firmware for a Cosmic Unicorn -> build/now-playing-cosmic-unicorn.uf2 (USB), .bin.gz (updates), .bin.gz.md5 and .json
// (the manifest that announces an update). The version is the one of package.json.
//
// Options:
//   --updates <address>          the address of a manifest a panel looks at for newer versions; without it: none (docs/UPDATES.md)
//   --player <entity>            the media player a new panel follows, such as media_player.living_room
//   --home-assistant <address>   how a new panel reaches Home Assistant for covers, such as http://192.168.1.10:8123
//   --hotspot-password <words>   one password for the panel's own network for every panel with this program (otherwise each makes its own)
//   --new-key                    makes private/update-key.pem, which signs updates; --key <file> names another one
//   --gift                       refuses to build without a key, and the panel then takes only signed programs, also over the local network
//   --version 1.2.3              calls the build another version, to try an update on a panel of your own
//   --check                      only checks panel.yaml with ESPHome, without compiling
//
// The first build fetches ESPHome (about 1.4 GB with its compilers) into .tools/esphome and Pimoroni's driver into .tools/pimoroni-pico, both
// in fixed versions. ESPHOME_TOOLS=<folder> uses a folder of the same layout that is there already (venv/, pio/), such as the one of a sister
// project; what is built goes to .tools/esphome-data either way. The program holds no Wi-Fi and no password: mustNotHold() looks.
// Flashing is not done here: put the .uf2 on the panel by hand (README.md) or send an update from Home Assistant.
import { execFileSync } from 'node:child_process';
import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, realpathSync, rmSync, symlinkSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { gzipSync } from 'node:zlib';
import { FILE, NAME, root, version } from './project.mjs';
import { KEY, keyHeader, manifest, mustNotHold, newKey, publicHalf, sign, signedProgram, sumOf } from './sign.mjs';

/** The versions this is built with. After changing one, build, put it on a panel and look. */
export const ESPHOME = '2026.12.1', PIMORONI = '536ba404f6f576cd177ffbda295e01af839d9e7a';
/** Flash: the program, then the store, where the settings, the idle picture and a compressed new version are kept. Never move ROOM once panels
 *  are out: a store that begins elsewhere is an empty one. SPARE is what the store keeps beside an update: the idle picture twice while it is
 *  replaced (48 frames of 3 KB each, 147 KB), the settings twice, and the blocks LittleFS needs for itself. */
export const FLASH = 2093056, ROOM = 1024 * 1024, SPARE = 320 * 1024;

const matrix = process.argv.includes('--matrix-s3');
const tools = join(root, '.tools'), home = process.env.ESPHOME_TOOLS || join(tools, 'esphome'), program = join(home, 'venv/bin/esphome'), data = join(tools, matrix ? 'esphome-s3' : 'esphome-data');
const pimoroni = join(tools, 'pimoroni-pico'), stage = join(root, matrix ? 'firmware/gen/s3' : 'firmware/gen/pico'), part = join(stage, 'components/artpanel'), source = join(root, 'firmware');
/** What of Pimoroni's repository the firmware uses: the panel's driver and bitbank's decoders (Apache 2.0 for JPEGDEC and PNGdec, zlib's license for zlib). */
const PIMORONI_FILES = ['cosmic_unicorn/cosmic_unicorn.cpp', 'pico_synth/pico_synth.cpp', 'jpegdec/JPEGDEC.cpp', 'pngdec/PNGdec.cpp',
  ...['adler32', 'crc32', 'infback', 'inffast', 'inflate', 'inftrees', 'zutil'].map(f => `pngdec/${f}.c`)];
/** Made faster than ESPHome's usual -Os: what decodes. */
const FAST = { 'JPEGDEC.cpp': 'O2', 'PNGdec.cpp': 'O2', 'decode.cpp': 'O2', 'inflate.c': 'O2', 'inffast.c': 'O2' };

/** ESPHome and Pimoroni's driver, in the versions above. */
function fetchTools() {
  const quiet = { stdio: ['ignore', 'pipe', 'pipe'], encoding: 'utf8' }, git = (...a) => execFileSync('git', ['-C', pimoroni, ...a], quiet).trim();
  if (!existsSync(program)) {
    if (process.env.ESPHOME_TOOLS) throw new Error(`ESPHOME_TOOLS names ${home}, and there is no venv/bin/esphome in it.`);
    console.log('Fetching ESPHome'); mkdirSync(home, { recursive: true });
    try { execFileSync('uv', ['venv', '-q', '--python', '3.13', join(home, 'venv')], { stdio: 'inherit' }); execFileSync('uv', ['pip', 'install', '-q', '--python', join(home, 'venv/bin/python'), 'esphome==' + ESPHOME], { stdio: 'inherit' }); }
    catch { execFileSync('python3', ['-m', 'venv', join(home, 'venv')], { stdio: 'inherit' }); execFileSync(join(home, 'venv/bin/pip'), ['install', '-q', 'esphome==' + ESPHOME], { stdio: 'inherit' }); }
  }
  const has = execFileSync(program, ['version'], quiet).replace(/^Version:\s*/, '').trim();
  if (has !== ESPHOME) throw new Error(`${home} holds ESPHome ${has}, and this is built with ${ESPHOME}. Delete that folder; the next build fetches the right one.`);
  let at = ''; try { at = git('rev-parse', 'HEAD'); } catch { /* not there yet */ }
  if (at !== PIMORONI) {
    console.log("Fetching Pimoroni's driver"); rmSync(pimoroni, { recursive: true, force: true }); mkdirSync(pimoroni, { recursive: true });
    git('init', '-q'); git('fetch', '-q', '--depth', '1', 'https://github.com/pimoroni/pimoroni-pico', PIMORONI); git('checkout', '-q', 'FETCH_HEAD');
  }
}

/** Everything ESPHome needs, in firmware/gen. Arduino has a HIGH of its own, and Pimoroni's driver includes its synthesizer by a relative path. */
function gather(pem, strict, keyFile) {
  rmSync(stage, { recursive: true, force: true }); mkdirSync(part, { recursive: true });
  const put = (from, name) => writeFileSync(join(part, name), (FAST[name] ? `#pragma GCC optimize("${FAST[name]}")\n` : '') + readFileSync(from, 'utf8')
    .replace('"../pico_synth/', '"pico_synth/').replace('#include "pico_synth.hpp"', '#include "pico_synth/pico_synth.hpp"'));
  const own = join(source, 'components/artpanel');
  for (const f of readdirSync(own)) if (/\.(py|h|cpp)$/.test(f)) {
    if (matrix && ['board_cosmic_unicorn.cpp','stack_thunk.cpp','verify.cpp','cosmic_unicorn.pio.h','audio_i2s.pio.h'].includes(f)) continue;
    put(join(own, f), f);
  }
  for (const f of PIMORONI_FILES) if (!matrix || /^(jpegdec|pngdec)/.test(f)) put(join(pimoroni, 'libraries', f), f.split('/').pop());
  if (matrix) {
    // IDF builds C sources separately from C++ flags. Keep decoder-only
    // headers private so ESPHome doesn't include zlib internals in main.cpp.
    const headers = new Map();
    for (const decoder of ['jpegdec','pngdec']) {
      const dir = join(pimoroni,'libraries',decoder);
      for (const f of readdirSync(dir)) if (/\.(h|inl)$/.test(f)) headers.set(f, join(dir,f));
    }
    for (const f of readdirSync(part).filter(f => /\.(c|cpp)$/.test(f))) {
      const file = join(part,f);
      const src = readFileSync(file,'utf8').replace(/(#\s*include )"([^"]+)"/g, (line, prefix, header) =>
        headers.has(header) ? prefix + JSON.stringify(headers.get(header)) : line);
      writeFileSync(file, (f.endsWith('.c') ? '#define Z_PREFIX\n' : ['JPEGDEC.cpp','PNGdec.cpp'].includes(f) ? '#define memcpy_P memcpy\n' : '') + src);
    }
  }
  const openapi = JSON.stringify(JSON.parse(readFileSync(join(root, 'docs/openapi.json'), 'utf8')));
  writeFileSync(join(part, 'openapi.h'), `// Written by scripts/esphome.mjs from docs/openapi.json.\n#pragma once\nstatic const char OPENAPI[] = ${JSON.stringify(openapi)};\n`);
  writeFileSync(join(part, 'update_key.h'), keyHeader(pem, strict));
  const real = p => { try { return realpathSync(p); } catch { return p; } };
  const lib = join(pimoroni, 'libraries');
  writeFileSync(join(part, 'places.json'), JSON.stringify({ include: [pimoroni, lib, join(lib, 'pico_graphics'), join(lib, 'jpegdec'), join(lib, 'pngdec'), join(lib, 'cosmic_unicorn')], hide: [...new Set([homedir(), root, real(root), tools, real(tools), home, real(home)])] }));
  if (matrix) {
    const board = join(source,'boards/matrix_portal_s3');
    cpSync(join(board,'matrix.csv'),join(stage,'matrix.csv'));
    for (const f of readdirSync(board)) if (/\.(cpp|h)$/.test(f)) put(join(board,f), f);
  }
  if (matrix) {
    // ESP-IDF reads the console directly. Route Improv through the same TP1
    // demultiplexer as Arduino without modifying the installed ESPHome.
    const source = execFileSync(join(home, 'venv/bin/python'), ['-c', 'import esphome.components.improv_serial as m; print(m.__file__)'], {encoding:'utf8'}).trim();
    const dest = join(stage, 'components/improv_serial');
    cpSync(dirname(source), dest, {recursive:true});
    const header = join(dest, 'improv_serial_component.h');
    const original = readFileSync(header,'utf8');
    const patched = original.replace('logger::global_logger->console_read(byte)', 'esphome::artpanel::read_improv(byte)');
    if (patched === original) throw new Error('ESPHome Improv console hook changed');
    writeFileSync(header, '#include <cstdint>\nnamespace esphome::artpanel { bool read_improv(uint8_t &); }\n' + patched);
  }
  let hardware = readFileSync(join(source, 'boards', matrix ? 'matrix_portal_s3/panel.yaml' : 'cosmic_unicorn.yaml'), 'utf8');
  if (matrix && pem) {
    if (publicHalf(pem).modulus.length !== 384) throw new Error('MatrixPortal requires an RSA-3072 signing key');
    hardware = hardware.replace('    advanced:', `
      CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT: y
      CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT: y
      CONFIG_SECURE_BOOT_BUILD_SIGNED_BINARIES: y
      CONFIG_SECURE_BOOT_SIGNING_KEY: '${JSON.stringify(realpathSync(keyFile))}'
    advanced:`);
  }
  writeFileSync(join(stage, 'hardware.yaml'), hardware);
  cpSync(join(source, 'panel.yaml'), join(stage, 'panel.yaml'));
}

/** The program, compressed as small as this computer can: zopfli (`pigz -11`) where pigz is installed. */
function small(bin) {
  try { const gz = execFileSync('pigz', ['-11', '-n', '-c'], { input: bin, maxBuffer: 1 << 27, stdio: ['pipe', 'pipe', 'ignore'] }); if (gz.length > 18 && gz.length < bin.length) return gz; } catch { /* no pigz here */ }
  return gzipSync(bin, { level: 9 });
}

/** PlatformIO's folder. With ESPHOME_TOOLS it is one of this project (.tools/pio), which starts with links to the compilers and frameworks
 *  there, so that the other project's folder is only ever read. ESPHome checks its packages on the first build and may replace the links
 *  with copies of its own (about 1.1 GB); the other project's files are not touched either way. */
function pio() {
  if (!process.env.ESPHOME_TOOLS) return join(home, 'pio');
  const own = join(tools, 'pio');
  for (const kind of ['packages', 'platforms']) {
    const from = join(home, 'pio', kind), to = join(own, kind); mkdirSync(to, { recursive: true });
    if (existsSync(from)) for (const f of readdirSync(from)) if (!existsSync(join(to, f))) symlinkSync(join(from, f), join(to, f));
  }
  return own;
}

function esphome(command, more) {
  const env = { ...process.env, ...(matrix ? {} : {PLATFORMIO_CORE_DIR: pio()}), ESPHOME_DATA_DIR: data };
  const args = ['-s', 'update_room', String(ROOM), ...Object.entries(more).flatMap(([k, v]) => ['-s', k, v]), command, join(stage, 'panel.yaml')];
  try { return execFileSync(program, args, { env, encoding: 'utf8', stdio: matrix ? 'inherit' : ['ignore', 'pipe', 'pipe'], maxBuffer: 1 << 27 }); }
  catch (e) {
    const text = (e.stdout || '') + (e.stderr || ''); if (process.env.VERBOSE) console.error(text);
    throw new Error('ESPHome did not build it:\n' + (text.split('\n').filter(l => /error|overflow|invalid|will not fit|\[source|undefined reference/i.test(l) && !/Compiling/.test(l)).slice(0, 30).join('\n') || text.slice(-3000)));
  }
}

if (import.meta.filename === process.argv[1]) try {
  const args = process.argv.slice(2), word = name => { const i = args.indexOf(name); return i < 0 ? '' : args[i + 1] || ''; };
  const gift = args.includes('--gift'), updates = word('--updates'), secret = word('--hotspot-password'), player = word('--player'), ha = word('--home-assistant');
  const keyFile = word('--key') || KEY, called = word('--version') || version();
  if (args.includes('--new-key')) { console.log(`${newKey(keyFile)} signs updates from now on. Keep a copy somewhere safe and outside this computer: a panel that holds its public half takes only updates signed with it. It is never in git. The next build puts the public half into the program.`); process.exit(0); }
  const pem = existsSync(keyFile) ? readFileSync(keyFile, 'utf8') : '';
  if (gift && !pem) throw new Error(`A gift is not built without the key that signs its updates. There is no ${keyFile}: npm run esphome -- --new-key makes it.`);
  if (args.includes('--version') && (gift || !/^\d+\.\d+\.\d+$/.test(called))) throw new Error(gift ? 'A gift has the version of package.json.' : '--version wants three numbers, such as 0.0.1');
  if (updates && !/^https?:\/\/[^\s"\\]+$/.test(updates)) throw new Error('--updates wants the address of a manifest, such as https://example.com/now-playing-cosmic-unicorn.json');
  if (player && !/^media_player\.[a-z0-9_]+$/.test(player)) throw new Error('--player wants the entity ID of a media player, such as media_player.living_room');
  if (ha && !/^https?:\/\/[^\s"\\/]+\/?$/.test(ha)) throw new Error('--home-assistant wants an address such as http://192.168.1.10:8123');
  if ((args.includes('--hotspot-password') && !/^[\x21-\x7e]{8,63}$/.test(secret)) || /["\\$]/.test(secret)) throw new Error('--hotspot-password wants 8 to 63 letters and digits without spaces, quotes, $ or \\');
  fetchTools(); gather(pem, gift, keyFile);
  const more = { version: called, updates, ...(secret ? { hotspot_password: secret } : {}), ...(player ? { player } : {}), ...(ha ? { home_assistant: ha.replace(/\/$/, '') } : {}) };
  if (args.includes('--check')) { esphome('config', more); console.log('panel.yaml is fine'); process.exit(0); }
  const out = join(data, 'build', NAME, '.pioenvs', NAME); for (const f of ['firmware.elf', 'firmware.bin']) rmSync(join(out, f), { force: true });
  esphome('compile', more);
  if (matrix) {
    const path = join(data,'build',NAME,'build'), dir = join(root,'build'), name = NAME + '-matrix-portal-s3';
    const app = readFileSync(join(path,'firmware.ota.bin')), factory = readFileSync(join(path,'firmware.factory.bin'));
    if (factory.readUInt16LE(12)!==9 || app.readUInt16LE(12)!==9 || app.length>0x300000 || !factory.subarray(65536,65536+app.length).equals(app) || mustNotHold(factory).length) throw new Error('Invalid S3 images or private data');
    if (pem) execFileSync(join(home,'venv/bin/espsecure'),['verify-signature','--version','2','--keyfile',keyFile,join(path,'firmware.ota.bin')],{stdio:'inherit'});
    mkdirSync(dir,{recursive:true});
    writeFileSync(join(dir,name+'.factory.bin'),factory);
    writeFileSync(join(dir,name+'.ota.bin'),app);
    const info = manifest(called,name+'.ota.bin',app);
    info.builds[0].chipFamily='ESP32-S3';
    writeFileSync(join(dir,name+'.json'),JSON.stringify(info,null,2)+'\n');
    process.exit(0);
  }
  const bin = readFileSync(join(out, 'firmware.bin')), plain = small(bin), gz = pem ? sign(plain, pem) : plain, kb = n => (n / 1024).toFixed(0), to = join(root, 'build');
  if (pem && !signedProgram(gz, pem)) throw new Error('The signature that was just made is not right. Nothing was written to build/.');
  const leaks = mustNotHold(bin); if (leaks.length) throw new Error(`The program holds what must not leave the house (${leaks.join(', ')}). Nothing was written to build/.`);
  if (bin.length > FLASH - ROOM || gz.length > ROOM - SPARE) throw new Error(`Too big to update over Wi-Fi: the program is ${kb(bin.length)} of ${kb(FLASH - ROOM)} KB, an update ${kb(gz.length)} of ${kb(ROOM - SPARE)} KB.`);
  mkdirSync(to, { recursive: true });
  cpSync(join(out, 'firmware.uf2'), join(to, FILE + '.uf2')); writeFileSync(join(to, FILE + '.bin.gz'), gz); writeFileSync(join(to, FILE + '.bin.gz.md5'), sumOf(gz) + '\n');
  writeFileSync(join(to, FILE + '.json'), JSON.stringify(manifest(called, FILE + '.bin.gz', gz), null, 1) + '\n');
  const size = execFileSync(join(pio(), 'packages/toolchain-rp2040-earlephilhower/bin/arm-none-eabi-size'), [join(out, 'firmware.elf')], { encoding: 'utf8' }).split('\n')[1].trim().split(/\s+/).map(Number);
  const report = { version: called, program: bin.length, programRoom: FLASH - ROOM, update: gz.length, updateRoom: ROOM - SPARE, text: size[0], data: size[1], bss: size[2], ram: size[1] + size[2], signedWith: pem ? publicHalf(pem).name : null, gift };
  writeFileSync(join(to, 'size.json'), JSON.stringify(report, null, 1) + '\n');
  console.log(`build/${FILE}.uf2, version ${called}: program ${kb(bin.length)} of ${kb(FLASH - ROOM)} KB, an update ${kb(gz.length)} of ${kb(ROOM - SPARE)} KB, memory taken before the start ${kb(size[1] + size[2])} of 256 KB (data ${kb(size[1])}, bss ${kb(size[2])})`);
  console.log(pem ? `Updates are signed with the key ${publicHalf(pem).name}; ${gift ? 'the panel takes nothing else, also not over the local network' : 'the panel takes only signed ones from an update address, and unsigned ones over the local network'}.` : `Updates are NOT signed: there is no ${keyFile} (npm run esphome -- --new-key). Such a panel installs whatever its update address offers.`);
  console.log(updates ? `It looks for newer versions at ${updates}.` : 'It looks for newer versions nowhere until somebody writes an address into Update address (docs/UPDATES.md).');
} catch (e) { console.error(e.message); process.exit(1); }
