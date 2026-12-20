// What a release is made of besides the program: the signature of an update, the manifest that announces it, and the check that the
// program holds nothing that must not leave the house. Copied from the sister project Tidepool (scripts/native/esphome.mjs) and renamed.
import { createHash, createPrivateKey, createPublicKey, generateKeyPairSync, sign as signature, verify } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { homedir, userInfo } from 'node:os';
import { dirname, join } from 'node:path';
import { root, TITLE } from './project.mjs';

/** The checksum ESPHome wants beside an update. */
export const sumOf = gz => createHash('md5').update(gz).digest('hex');
/** What a panel reads at its Update address (ESPHome's http_request update): the version and where the file is, beside the manifest. */
export const manifest = (version, file, gz) => ({ name: TITLE, version, builds: [{ chipFamily: 'RP2040', ota: { path: file, md5: sumOf(gz), summary: `${TITLE} ${version}` } }] });

/** What must never be in a program that leaves the house: this computer's user and folders, which a compiler likes to write into messages,
 *  and every line of private/leaks.txt (a Wi-Fi name, a password). Returns what was found, as "line 3 of private/leaks.txt", never the thing itself. */
export function mustNotHold(program, listed = existsSync(join(root, 'private/leaks.txt')) ? readFileSync(join(root, 'private/leaks.txt'), 'utf8') : '') {
  const found = [], has = t => t.length > 2 && (program.includes(Buffer.from(t, 'utf8')) || program.includes(Buffer.from(t, 'utf16le')));
  let user = ''; try { user = userInfo().username; } catch { /* no user */ }
  for (const [what, t] of [["this computer's home folder", homedir()], ['the name of its user', user.length > 3 && user !== 'root' ? '/' + user + '/' : '']]) if (t && has(t)) found.push(what);
  listed.split('\n').forEach((l, i) => { const t = l.trim(); if (t && !t.startsWith('#') && has(t)) found.push(`line ${i + 1} of private/leaks.txt`); });
  return found;
}

/** The private key that signs updates. Whoever has it can put any program on every panel that holds its public half. */
export const KEY = join(root, 'private/update-key.pem');
/** Makes such a key, once: RSA with 3072 bits. Never replaces a file that is there. */
export function newKey(file = KEY) {
  if (existsSync(file)) throw new Error(`${file} is there already and is not replaced: panels that are out only take updates signed with it.`);
  mkdirSync(dirname(file), { recursive: true });
  writeFileSync(file, generateKeyPairSync('rsa', { modulusLength: 3072, publicExponent: 65537 }).privateKey.export({ type: 'pkcs8', format: 'pem' }), { flag: 'wx', mode: 0o600 });
  return file;
}
/** The public half as the panel holds it (verify.h): the modulus, highest byte first, and a short name for it. */
export function publicHalf(pem) {
  const half = createPublicKey(createPrivateKey(pem)), { kty, n, e } = half.export({ format: 'jwk' }), modulus = Buffer.from(n || '', 'base64url');
  if (kty !== 'RSA' || e !== 'AQAB' || modulus.length < 256 || modulus.length > 512 || modulus.length % 4) throw new Error('The key for updates has to be an RSA key of 2048 to 4096 bits with the exponent 65537: npm run esphome -- --new-key makes one.');
  return { half, modulus, name: createHash('sha256').update(modulus).digest('hex').slice(0, 8) };
}
/** The file a panel is offered: the compressed program, its signature, and the length of the signature in four bytes (Arduino's Updater.cpp). */
export function sign(gz, pem) { const s = signature('sha256', gz, createPrivateKey(pem)), length = Buffer.alloc(4); length.writeUInt32LE(s.length); return Buffer.concat([gz, s, length]); }
/** The compressed program in a published file, signed or not. */
export function programOf(file) { const n = file.length > 4 ? file.readUInt32LE(file.length - 4) : 0; return n >= 256 && n <= 512 && n % 4 === 0 && file.length > n + 4 ? file.subarray(0, file.length - 4 - n) : file; }
/** The program in a signed file, or null when the file is not signed with this key. The panel's own check is signedProgram() in verify.h. */
export function signedProgram(file, pem) {
  const { half, modulus } = publicHalf(pem), end = file.length - 4 - modulus.length; if (end < 1 || file.readUInt32LE(file.length - 4) !== modulus.length) return null;
  return verify('sha256', file.subarray(0, end), half, file.subarray(end, file.length - 4)) ? file.subarray(0, end) : null;
}
/** update_key.h for verify.cpp: the public key, or none. strict: also what comes over the local network has to be signed (a gift). */
export function keyHeader(pem, strict) {
  const { modulus, name } = pem ? publicHalf(pem) : { modulus: Buffer.alloc(0), name: '' };
  return `// Written by scripts/esphome.mjs: the public half of the key that signs updates.\n#pragma once\n#include <cstdint>\n#define UPDATE_KEY_BYTES ${modulus.length}\n#define UPDATE_KEY_NAME "${name}"\n#define SIGNED_ONLY ${strict ? 1 : 0}\nstatic const uint8_t UPDATE_KEY[] = {${[...modulus].join(',') || 0}};\n`;
}
