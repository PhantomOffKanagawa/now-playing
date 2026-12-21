// npm run preview -- --image <file> --out <file.png> [options]: what the panel would show, drawn by its own code (tools/preview.cpp) on this
// computer. Compiles the tool once into build/preview-tool (again when a source is newer). Options:
//   --image <jpg|png|gif>      the cover or picture; without it the idle clock
//   --state playing|paused|idle|pushed     --idle clock|picture|cover|dark     --paused cover|clock-over|dim|clock
//   --face large|stacked|ring|analog|'plain analog'|corner|bar|prism|sunset|disco|calendar|split|miami|arcade|vinyl|skyline|orbit|cassette|equalizer|lunar|daylight   --layout original|large|stacked|bar|'with date'   --over (the clock over the cover)   --backdrop plate|'dark plate'|outline|shadow|none   --time 21:07 [--12h]
//   --title "Title - Artist" --at <ms into the passing words>   --progress 0.4   --fit crop|fit|stretch   --saturation 120
//   --frame <n> (of a GIF)   --night   --color r,g,b|cover   --dot <pixels per LED, 12>   --flat (square LEDs)
import { execFileSync } from 'node:child_process';
import { existsSync, mkdirSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { compileCoreSources } from './sources.mjs';
import { root } from './project.mjs';

const to = join(root, 'build'), tool = join(to, 'preview-tool');
export function previewTool() {
  const sources = compileCoreSources(), newest = Math.max(...sources.map(s => statSync(s.file).mtimeMs), statSync(join(root, 'tools/preview.cpp')).mtimeMs, ...['screen.h', 'color.h', 'font.h', 'decode.h', 'media.h', 'stream.h'].map(f => statSync(join(root, 'firmware/components/artpanel', f)).mtimeMs));
  if (existsSync(tool) && statSync(tool).mtimeMs > newest) return tool;
  mkdirSync(join(to, 'preview-objects'), { recursive: true }); const objects = [];
  for (const s of sources) { const o = join(to, 'preview-objects', s.file.split('/').pop() + '.o'); execFileSync(s.compiler, [...s.flags, '-c', s.file, '-o', o], { stdio: ['ignore', 'pipe', 'inherit'] }); objects.push(o); }
  const flags = compileCoreSources.flags; execFileSync('g++', [...flags, '-O2', '-o', tool, join(root, 'tools/preview.cpp'), ...objects], { stdio: ['ignore', 'pipe', 'inherit'] });
  return tool;
}
if (import.meta.filename === process.argv[1]) try {
  execFileSync(previewTool(), process.argv.slice(2), { stdio: 'inherit' });
} catch (e) { console.error(e.message); process.exit(1); }
