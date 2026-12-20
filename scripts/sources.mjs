// The files of the firmware that also compile on a computer, with the decoders from Pimoroni's repository (npm run esphome fetches it into
// .tools): for the tests and the preview tool.
import { existsSync } from 'node:fs';
import { join } from 'node:path';
import { root } from './project.mjs';

const part = join(root, 'firmware/components/artpanel'), lib = join(root, '.tools/pimoroni-pico/libraries');
const flags = ['-O1', '-std=c++17', '-D__LINUX__', '-DZ_PREFIX', '-I' + part, '-I' + join(lib, 'jpegdec'), '-I' + join(lib, 'pngdec')];
/** Each source with its compiler and flags. Throws when Pimoroni's repository is not there. */
export function compileCoreSources() {
  if (!existsSync(join(lib, 'jpegdec/JPEGDEC.cpp'))) throw new Error("Pimoroni's repository is not in .tools yet: npm run esphome -- --check fetches it (and ESPHome).");
  return [
    ...['adler32', 'crc32', 'infback', 'inffast', 'inflate', 'inftrees', 'zutil'].map(f => ({ compiler: 'gcc', file: join(lib, 'pngdec', f + '.c'), flags: ['-O2', '-w', '-DZ_PREFIX', '-I' + join(lib, 'pngdec')] })),
    { compiler: 'g++', file: join(lib, 'jpegdec/JPEGDEC.cpp'), flags: [...flags, '-O2', '-w'] }, { compiler: 'g++', file: join(lib, 'pngdec/PNGdec.cpp'), flags: [...flags, '-O2', '-w'] },
    { compiler: 'g++', file: join(part, 'decode.cpp'), flags: [...flags, '-Wall', '-Wextra', '-Werror'] },
  ];
}
compileCoreSources.flags = flags;
