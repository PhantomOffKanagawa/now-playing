// npm run release: firmware files and dashboard card, built and checked, in build/release-<version>. It publishes nothing; the workflows
// (.github/workflows/release.yml, .forgejo/workflows/release.yml) publish them, or by hand they are uploaded to a release (docs/UPDATES.md).
//   npm run release                    builds (signed when private/update-key.pem is there, unsigned otherwise), checks, copies
//   npm run release -- --check         builds nothing: checks the files that are in build/
//   npm run release -- --signed        refuses to make a release without the key
// Words after -- that are not these go on to npm run esphome (such as --updates <address>).
import { clockCard } from '../dashboard/bundle.mjs';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { cpSync, existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { gunzipSync } from 'node:zlib';
import { FLASH, ROOM, SPARE } from './esphome.mjs';
import { FILE, root, TITLE, version } from './project.mjs';
import { KEY, mustNotHold, programOf, publicHalf, signedProgram } from './sign.mjs';

/** The names of the four files. */
export const releaseNames = () => ({ usb: FILE + '.uf2', update: FILE + '.bin.gz', sum: FILE + '.bin.gz.md5', manifest: FILE + '.json' });

/** What is wrong with the files of a release in `dir`, as sentences; none: they can go out. `pem`: the key that has to have signed the update,
 *  or empty for an unsigned release. `wanted`: the version they have to be. */
export function releaseProblems(dir, pem, wanted, names = releaseNames()) {
  const wrong = [], at = f => join(dir, f);
  for (const f of Object.values(names)) if (!existsSync(at(f))) wrong.push(`${f} is missing`);
  if (wrong.length) return wrong;
  const usb = readFileSync(at(names.usb)), update = readFileSync(at(names.update)); let manifest;
  try { manifest = JSON.parse(readFileSync(at(names.manifest), 'utf8')); } catch { return [`${names.manifest} is not JSON`]; }
  const build = manifest.builds?.[0], ota = build?.ota, md5 = createHash('md5').update(update).digest('hex');
  if (manifest.version !== wanted) wrong.push(`${names.manifest} announces version ${manifest.version}, and package.json says ${wanted}`);
  if (!/^\d+\.\d+\.\d+$/.test(String(manifest.version))) wrong.push(`${manifest.version} is no version of three numbers`);
  if (build?.chipFamily !== 'RP2040') wrong.push(`${names.manifest} is not for this chip`);
  if (ota?.path !== names.update) wrong.push(`${names.manifest} names ${ota?.path} as the update, not ${names.update}: the panel looks for it beside the manifest`);
  if (readFileSync(at(names.sum), 'utf8').trim() !== md5) wrong.push(`${names.sum} is not the checksum of ${names.update}`);
  if (ota?.md5 !== md5) wrong.push(`${names.manifest} holds another checksum than ${names.update} has: they are not from the same build`);
  if (pem && !signedProgram(update, pem)) wrong.push(`${names.update} is not signed with the key ${publicHalf(pem).name}`);
  if (update.length > ROOM - SPARE) wrong.push(`${names.update} has ${update.length >> 10} KB, and a panel has room for ${(ROOM - SPARE) >> 10}`);
  let program = null; try { program = gunzipSync(programOf(update)); } catch { wrong.push(`${names.update} does not unpack`); }
  if (program) {
    if (program.length > FLASH - ROOM) wrong.push(`the program has ${program.length >> 10} KB, and a panel has room for ${(FLASH - ROOM) >> 10}`);
    if (!program.includes(Buffer.from(wanted + '\0'))) wrong.push(`the program does not say that it is version ${wanted}`);
    const leaks = mustNotHold(program); if (leaks.length) wrong.push(`the program holds what must not leave the house (${leaks.join(', ')})`);
  }
  if (usb.length % 512 || usb.length < 512 || usb.readUInt32LE(0) !== 0x0A324655) wrong.push(`${names.usb} is no UF2 file`);
  return wrong;
}

/** The text of a release. */
export function releaseNotes(now, signedWith) {
  const n = releaseNames();
  return [
    `${TITLE} ${now} for the Pimoroni Cosmic Unicorn.`, '',
    ...(now === '0.4.8' ? [
      '## Artwork and Spotify', '',
      'Fix a stall when a clock background or album cover changes during a Spotify request. The panel now finishes the request before downloading artwork. Existing card settings are preserved.', '',
    ] : []),
    ...(now === '0.4.7' ? [
      '## Now Playing Card', '',
      'Search for a clock background by player name or entity ID, filter to Music Assistant, and preview artwork before applying it. Works with firmware 0.4.6.', '',
    ] : []),
    ...(now === '0.4.6' ? [
      '## Idle clock artwork', '',
      'Update both firmware and Now Playing Card. Under **Display settings → Clock → Background player**, choose a media player such as a Frame TV in Art Mode. Preview its artwork and apply it to the idle clock without adding a playback source.', '',
    ] : []),
    ...(now === '0.4.5' ? [
      '## Spotify', '',
      '- Open Players & Spotify → Spotify to read the full panel status. The setup link goes directly to nowplaying.spooo.ky.',
      '- The panel reports DNS failures separately and starts a fresh TLS session after a failed connection.', '',
    ] : []),
    ...(now === '0.4.4' ? [
      '## Now Playing Card', '',
      'Find **Now Playing Card** in Home Assistant Marketplace and the dashboard card picker. Existing dashboards keep their settings and resource URL.', '',
    ] : []),
    ...(now === '0.4.2' ? [
      '## Clock Studio', '',
      '- Choose up to four Home Assistant players with search and a Music Assistant filter.',
      '- Switch playback sources and manage direct Spotify sign-in from the card.',
      '- Expand Brightness, Clock, Playback or Cover art to adjust display settings.',
      '- Update Clock Studio in Marketplace and refresh your browser. Firmware 0.4.0 and later already support these controls.', '',
    ] : []),
    ...(now === '0.4.1' ? [
      '## Clock Studio', '',
      '- [Add Clock Studio to Home Assistant Marketplace](https://my.home-assistant.io/redirect/marketplace_repository/?owner=PhantomOffKanagawa&repository=now-playing&category=plugin) for installation and updates.',
      '- Find the card in the dashboard picker. A single panel is detected automatically. Choose a panel and optional camera in the visual editor.',
      '- Firmware 0.4.0 already supports this card. Existing manual configurations still work.', '',
    ] : []),
    ...(now === '0.4.0' ? [
      '## What’s new', '',
      '- Choose from 21 clock faces, each with five layouts. Set idle and cover clocks independently.',
      '- Daylight follows the sun. Lunar displays the phase reported by Home Assistant’s Moon integration.',
      '- Clock Studio previews changes, shows a panel snapshot and track details, and controls brightness, saturation and playback overlays.',
      '- Playback and volume keys now target the displayed player when several sources are configured.',
      '- The new PNG snapshot endpoint works with Home Assistant Generic Camera. Wi-Fi setup details stay off the snapshot.', '',
    ] : []),
    '## Downloads', '',
    '- **now-playing-clock.js** is the optional Home Assistant card. [Installation guide](https://github.com/PhantomOffKanagawa/now-playing/tree/main/dashboard).',
    `- **${n.usb}**: the first install, over USB. Hold BOOTSEL on the back of the panel while you plug it in, and copy this file onto the drive that appears.`,
    `- **${n.update}**: an update over Wi-Fi from Home Assistant (ESPHome dashboard: Install > Manual download is not needed; see docs/UPDATES.md).`,
    `- **${n.manifest}** and **${n.sum}**: what a panel reads when its Update address points at this release.`, '',
    signedWith ? `The update is signed with the key \`${signedWith}\`: a panel that holds that key takes only files signed with it.`
      : '**This release is not signed.** The repository had no signing key (secret UPDATE_KEY), so a panel built from it installs any update it is offered. Do not give such a panel away.',
  ].join('\n');
}

if (import.meta.filename === process.argv[1]) try {
  const args = process.argv.slice(2), only = args.includes('--check'), needKey = args.includes('--signed'), more = args.filter(a => a !== '--check' && a !== '--signed');
  const built = join(root, 'build'), names = releaseNames(), now = version(), keyFile = more.includes('--key') ? more[more.indexOf('--key') + 1] : KEY, pem = existsSync(keyFile) ? readFileSync(keyFile, 'utf8') : '';
  for (const no of ['--hotspot-password', '--player', '--home-assistant', '--new-key', '--version', '--gift']) if (more.includes(no)) throw new Error(`A release is not built with ${no}.`);
  if (needKey && !pem) throw new Error(`--signed: there is no ${keyFile}.`);
  if (!only) { const r = spawnSync(process.execPath, [join(root, 'scripts/esphome.mjs'), ...more], { stdio: 'inherit' }); if (r.status !== 0) throw new Error('Nothing was built, so there is no release.'); }
  const wrong = releaseProblems(built, pem, now);
  if (wrong.length) throw new Error(`These files are no release:\n- ${wrong.join('\n- ')}`);
  const to = join(built, 'release-' + now); mkdirSync(to, { recursive: true }); for (const f of Object.values(names)) cpSync(join(built, f), join(to, f));
  writeFileSync(join(to, 'now-playing-clock.js'), clockCard());
  writeFileSync(join(to, 'notes.md'), releaseNotes(now, pem ? publicHalf(pem).name : '') + '\n');
  const sum = f => createHash('sha256').update(readFileSync(join(to, f))).digest('hex').slice(0, 16);
  console.log(`\nVersion ${now}, in build/release-${now}:`); for (const f of Object.values(names)) console.log(`  ${f.padEnd(36)} ${String(readFileSync(join(to, f)).length >> 10).padStart(5)} KB  sha256 ${sum(f)}...`);
  console.log(pem ? `Signed with the key ${publicHalf(pem).name}.` : 'NOT signed: there is no key. The release notes say so.');
  console.log('Nothing is published. The workflow of the forge publishes a release when the version in package.json rises on main (docs/UPDATES.md).');
} catch (e) { console.error(e.message); process.exit(1); }
