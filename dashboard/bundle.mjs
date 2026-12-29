// The site and releases ship the same self-contained module, including the panel renderer.
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

export function clockCard() {
  const renderer = readFileSync(new URL('clock.wasm', import.meta.url));
  const large = readFileSync(new URL('clock64.wasm', import.meta.url));
  if (!WebAssembly.validate(renderer) || !WebAssembly.validate(large)) throw new Error('Rebuild dashboard/clock.wasm with dashboard/build.sh');
  return readFileSync(new URL('card.js', import.meta.url), 'utf8').replace('__WASM__', renderer.toString('base64')).replace('__WASM64__', large.toString('base64'));
}
if (fileURLToPath(import.meta.url) === process.argv[1]) writeFileSync('build/now-playing-clock.js', clockCard());
