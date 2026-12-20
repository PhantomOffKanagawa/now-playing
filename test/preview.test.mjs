// The preview tool (npm run preview) draws with the panel's own code and writes a PNG.
import { it } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { root } from '../scripts/project.mjs';
import { previewTool } from '../scripts/preview.mjs';

it('draws a cover with a clock and progress bar, an idle clock and an animated GIF frame as PNG files', t => {
  let tool; try { tool = previewTool(); } catch (e) { return t.skip(e.message.split('\n')[0]); }
  const dir = mkdtempSync(join(tmpdir(), 'np-preview-'));
  try {
    for (const [name, args] of [['cover', ['--image', join(root, 'test/fixtures/cover-640.jpg'), '--state', 'paused', '--time', '21:07', '--progress', '0.4']], ['clock', ['--state', 'idle', '--time', '07:45']], ['gif', ['--image', join(root, 'test/fixtures/three.gif'), '--state', 'pushed', '--frame', '2', '--flat', '--dot', '4']]]) {
      const out = join(dir, name + '.png'); execFileSync(tool, [...args, '--out', out], { stdio: 'pipe' }); const png = readFileSync(out);
      assert.deepEqual([...png.subarray(0, 8)], [137, 80, 78, 71, 13, 10, 26, 10], name); const width = png.readUInt32BE(16); assert.equal(width, png.readUInt32BE(20)); assert.equal(width % 32, 0, name);
    }
  } finally { rmSync(dir, { recursive: true, force: true }); }
});
