// Signed updates: a panel only installs a program that was signed with the giver's private key (private/update-key.pem, scripts/native/esphome.mjs),
// and holds the public half. This file is the check itself, without any hardware, so that test/core.cpp runs it on a computer; verify.cpp
// hands it to Arduino's updater. The signature is RSA with SHA-256 (PKCS#1 v1.5, exponent 65537), which is what `openssl dgst -sha256 -sign` writes.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
namespace esphome { namespace artpanel {

/** SHA-256 of whatever is added, piece by piece. */
struct Sha256 {
  uint32_t state[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}; uint8_t block[64]; uint64_t size = 0;
  void add(const void *data, size_t count) { const uint8_t *d = (const uint8_t *) data; for (size_t i = 0; i < count; i++) { block[size++ & 63] = d[i]; if (!(size & 63)) mix(); } }
  void end(uint8_t out[32]) {
    const uint64_t bits = size * 8; const uint8_t one = 0x80, none = 0; add(&one, 1); while ((size & 63) != 56) add(&none, 1);
    for (int i = 7; i >= 0; i--) { const uint8_t b = (uint8_t) (bits >> (i * 8)); add(&b, 1); } for (int i = 0; i < 32; i++) out[i] = (uint8_t) (state[i / 4] >> (24 - 8 * (i % 4)));
  }
  void mix() {
    static const uint32_t K[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
      0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
      0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
      0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    const auto turn = [](uint32_t x, int by) { return x >> by | x << (32 - by); }; uint32_t w[64], v[8]; memcpy(v, state, sizeof v);
    for (int i = 0; i < 16; i++) w[i] = (uint32_t) block[i * 4] << 24 | (uint32_t) block[i * 4 + 1] << 16 | (uint32_t) block[i * 4 + 2] << 8 | block[i * 4 + 3];
    for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
    for (int i = 0; i < 64; i++) {
      const uint32_t a = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i], b = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
      for (int j = 7; j > 0; j--) v[j] = v[j - 1]; v[4] += a; v[0] = a + b;
    }
    for (int i = 0; i < 8; i++) state[i] += v[i];
  }
};

/** True when `signature` is what the owner of the key made for a file with this SHA-256. `key` is the modulus of an RSA key of 2048 to 4096 bits, and the signature is as long; both start
 * with their highest byte. The whole padded number is compared, byte for byte, so nothing in a signature is ever read as a length. Needs five numbers as long as the key for a moment. */
inline bool signedBy(const uint8_t *key, size_t keyBytes, const uint8_t hash[32], const uint8_t *signature, size_t bytes) {
  static const uint8_t SHA256_FOLLOWS[19] = {0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20};
  if (!key || !signature || bytes != keyBytes || bytes < 256 || bytes > 512 || bytes % 4 || !(key[0] & 0x80) || !(key[bytes - 1] & 1)) return false;
  const size_t n = bytes / 4; const std::unique_ptr<uint32_t[]> room(new (std::nothrow) uint32_t[5 * n + 2]); if (!room) return false;
  uint32_t *const N = room.get(), *const s = N + n, *const x = s + n, *const r = x + n, *const t = r + n; // the key, the signature, the result, 2^(64n) mod N, and n + 2 words to work in. Word 0 is the lowest
  const auto words = [n](uint32_t *to, const uint8_t *from) { for (size_t i = 0; i < n; i++) { const uint8_t *b = from + (n - 1 - i) * 4; to[i] = (uint32_t) b[0] << 24 | (uint32_t) b[1] << 16 | (uint32_t) b[2] << 8 | b[3]; } };
  const auto below = [n](const uint32_t *a, const uint32_t *b) { for (size_t i = n; i-- > 0;) if (a[i] != b[i]) return a[i] < b[i]; return false; };
  const auto less = [n](uint32_t *a, const uint32_t *b) { uint64_t borrow = 0; for (size_t i = 0; i < n; i++) { const uint64_t d = (uint64_t) a[i] - b[i] - borrow; a[i] = (uint32_t) d; borrow = d >> 63; } };
  words(N, key); words(s, signature); if (!below(s, N)) return false;
  uint32_t inverse = 1; for (int i = 0; i < 5; i++) inverse *= 2 - N[0] * inverse; const uint32_t low = 0u - inverse; // Montgomery's way of multiplying: low * N[0] is -1 in a word
  /** to = a * b / 2^(32n) mod N */
  const auto times = [&](uint32_t *to, const uint32_t *a, const uint32_t *b) {
    for (size_t i = 0; i < n + 2; i++) t[i] = 0;
    for (size_t i = 0; i < n; i++) {
      uint64_t carry = 0; for (size_t j = 0; j < n; j++) { const uint64_t v = (uint64_t) a[j] * b[i] + t[j] + carry; t[j] = (uint32_t) v; carry = v >> 32; }
      uint64_t top = (uint64_t) t[n] + carry; t[n] = (uint32_t) top; t[n + 1] = (uint32_t) (top >> 32);
      const uint32_t m = t[0] * low; carry = ((uint64_t) m * N[0] + t[0]) >> 32; for (size_t j = 1; j < n; j++) { const uint64_t v = (uint64_t) m * N[j] + t[j] + carry; t[j - 1] = (uint32_t) v; carry = v >> 32; }
      top = (uint64_t) t[n] + carry; t[n - 1] = (uint32_t) top; t[n] = t[n + 1] + (uint32_t) (top >> 32);
    }
    if (t[n] || !below(t, N)) less(t, N); memcpy(to, t, n * 4);
  };
  for (size_t i = 0; i < n; i++) r[i] = 0; r[0] = 1;
  for (size_t i = 0; i < 64 * n; i++) { uint32_t out = 0; for (size_t j = 0; j < n; j++) { const uint32_t next = r[j] >> 31; r[j] = r[j] << 1 | out; out = next; } if (out || !below(r, N)) less(r, N); }
  times(x, s, r); for (int i = 0; i < 16; i++) times(x, x, x); times(x, x, s); // the signature to the power of 65537
  uint8_t differs = 0;
  for (size_t at = 0; at < bytes; at++) {
    const uint8_t have = (uint8_t) (x[(bytes - 1 - at) / 4] >> ((bytes - 1 - at) % 4 * 8)), want = at == 0 ? 0 : at == 1 ? 1 : at < bytes - 52 ? 0xff : at == bytes - 52 ? 0 : at < bytes - 32 ? SHA256_FOLLOWS[at - (bytes - 51)] : hash[at - (bytes - 32)];
    differs |= have ^ want;
  }
  return !differs;
}

/** A file as it is published: the program, the signature, and the length of the signature in four bytes, lowest first. Arduino's updater takes it apart the same way (Updater.cpp, end()).
 * Returns how long the program in it is, or 0 when the file is not signed with this key. */
inline size_t signedProgram(const uint8_t *key, size_t keyBytes, const uint8_t *file, size_t size) {
  if (!file || size < keyBytes + 5) return 0; const uint8_t *end = file + size - 4; if (((uint32_t) end[0] | (uint32_t) end[1] << 8 | (uint32_t) end[2] << 16 | (uint32_t) end[3] << 24) != keyBytes) return 0;
  const size_t program = size - 4 - keyBytes; Sha256 sum; sum.add(file, program); uint8_t hash[32]; sum.end(hash); return signedBy(key, keyBytes, hash, file + program, keyBytes) ? program : 0;
}

/** For panel.yaml and the component. With no key in the program the first does nothing, and every update is taken as before. */
void guard_updates(); // once, at the start
void update_is_local(bool on); // a version is coming over the local network with ESPHome's own tool, and not from the update address
void update_failed(); // says why in the log, and keeps it for update_guard()
const char *update_guard(); // for Home Assistant: how updates are checked, or why the last one was refused
void update_refused(const char *why); // after a start: what update_guard() said before it, when that was a refusal
}}
