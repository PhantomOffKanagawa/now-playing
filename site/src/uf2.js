// What a firmware file has to be before it is copied to the panel: UF2 blocks of 512 bytes for the RP2040.

const MAGIC0 = 0x0a324655, MAGIC1 = 0x9e5d5157, END = 0x0ab16f30, RP2040 = 0xe48bff56, FAMILY = 0x2000;

/** null when the bytes are a UF2 file for the RP2040, else the key of the words in site/text.md that say why not. */
export function uf2Problem(bytes) {
  if (!bytes || bytes.length < 512) return 'uf2.small';
  if (bytes.length % 512) return 'uf2.partial';
  const v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength), blocks = bytes.length / 512;
  for (let b = 0; b < blocks; b++) {
    const o = b * 512;
    if (v.getUint32(o, true) !== MAGIC0 || v.getUint32(o + 4, true) !== MAGIC1 || v.getUint32(o + 508, true) !== END) return 'uf2.not';
    if (!(v.getUint32(o + 8, true) & FAMILY) || v.getUint32(o + 28, true) !== RP2040) return 'uf2.chip';
  }
  return null;
}
