// What a firmware file has to be before it is copied to the panel: UF2 blocks of 512 bytes for the RP2040.

const MAGIC0 = 0x0a324655, MAGIC1 = 0x9e5d5157, END = 0x0ab16f30, RP2040 = 0xe48bff56, FAMILY = 0x2000;

/** null when the bytes are a UF2 file for the RP2040, else why not. */
export function uf2Problem(bytes) {
  if (!bytes || bytes.length < 512) return 'This is not a firmware file: it is too small.';
  if (bytes.length % 512) return 'This is not a whole UF2 file: its size is not a multiple of 512 bytes.';
  const v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength), blocks = bytes.length / 512;
  for (let b = 0; b < blocks; b++) {
    const o = b * 512;
    if (v.getUint32(o, true) !== MAGIC0 || v.getUint32(o + 4, true) !== MAGIC1 || v.getUint32(o + 508, true) !== END) return 'This is not a UF2 file.';
    if (!(v.getUint32(o + 8, true) & FAMILY) || v.getUint32(o + 28, true) !== RP2040) return 'This UF2 file is not for the RP2040 chip of the Cosmic Unicorn.';
  }
  return null;
}
