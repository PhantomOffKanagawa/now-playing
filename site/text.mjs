// Every word of the setup site lives in site/text.md. This file reads it, checks it against the code that uses it, and renders it.
// Adapted from the sister project Tidepool's site/text.mjs, without its parser dependency: the uses are found with patterns, which the
// code here keeps simple enough for (a key is always a string in single quotes, its values an object written in place).
//
//   node site/text.mjs check     says what is wrong with site/text.md, by key; exit code 1 when anything is
//   node site/text.mjs keys      lists every key with where it is used
//
// Where the code asks for a text:
//   in an HTML template or a string of the build   {{t:key}} inline, {{tp:key}} as paragraphs, {{ta:key}} plain, for an attribute
//   in a script                                     t('key', { name }) plain text, th('key', {...}) HTML, tp('key', {...}) paragraphs (build only)
//   a key the code passes along                    named in a comment: // texts: key key
import { readFileSync, readdirSync, statSync } from 'node:fs';
import { dirname, join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
export const FILE = join(here, 'text.md');
const KEY = /^[a-z0-9][a-z0-9_.-]*$/, HOLE = /\{([a-z][a-z0-9_]*)\}/g;
/** Placeholders that the build fills into every text it places, whether a use names them or not. */
export const ALWAYS = new Set(['version', 'file', 'releases', 'repository', 'callback']);

/* ---- the file ---- */

/** text.md as { head, sections: [{ title, entries: [{ key, notes, body, line }] }] }. Throws with the line number on a malformed file. */
export function parse(src) {
  const lines = src.replace(/\r\n/g, '\n').split('\n'), doc = { head: [], sections: [] }; let sec = null, ent = null, i = 0;
  const fail = m => { throw new Error(`site/text.md line ${i + 1}: ${m}`); };
  for (; i < lines.length; i++) {
    const l = lines[i];
    if (l.startsWith('## ')) { sec = { title: l.slice(3).trim(), entries: [] }; doc.sections.push(sec); ent = null; continue; }
    if (l.startsWith('### ')) {
      if (!sec) fail('a text before the first "## " heading');
      const key = l.slice(4).trim(); if (!KEY.test(key)) fail(`"${key}" is not a key: small letters, digits, dots, - and _`);
      ent = { key, notes: [], body: [], line: i + 1 }; sec.entries.push(ent); continue;
    }
    if (!sec) { doc.head.push(l); continue; }
    if (!ent) { if (l.trim()) fail(`text under "## ${sec.title}" before its first "### key"`); continue; }
    if (!ent.body.length && l.startsWith('> ')) { ent.notes.push(l.slice(2)); continue; }
    ent.body.push(l);
  }
  for (const s of doc.sections) for (const e of s.entries) { while (e.body.length && !e.body[0].trim()) e.body.shift(); while (e.body.length && !e.body.at(-1).trim()) e.body.pop(); e.body = e.body.join('\n'); }
  while (doc.head.length && !doc.head.at(-1).trim()) doc.head.pop();
  return doc;
}
/** The file again, in its one regular form: reading and writing a file in that form changes nothing. */
export function write(doc) {
  const out = [...doc.head, ''];
  for (const s of doc.sections) { out.push(`## ${s.title}`, ''); for (const e of s.entries) out.push(`### ${e.key}`, ...e.notes.map(n => `> ${n}`), '', e.body, ''); }
  return out.join('\n');
}
export const load = (file = FILE) => parse(readFileSync(file, 'utf8'));
/** key -> entry */
export function entries(doc) { const m = new Map(); for (const s of doc.sections) for (const e of s.entries) m.set(e.key, e); return m; }

/* ---- rendering ---- */
const escHtml = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
/** One paragraph of plain Markdown as HTML; placeholders stay as they are. A link to another site opens in a new tab. */
function inline(md) {
  const parts = []; const s = escHtml(md).replace(/\\([*`[\]\\{}])/g, (_, c) => { parts.push(c === '{' ? '&#123;' : c === '}' ? '&#125;' : c); return `\u0000${parts.length - 1}\u0000`; })
    .replace(/`([^`]+)`/g, (_, c) => `<code>${c}</code>`)
    .replace(/\[([^\]]+)\]\(([^)\s]+)\)/g, (_, t, u) => /^https?:/.test(u) ? `<a href="${u}" target="_blank" rel="noopener">${t}</a>` : `<a href="${u}">${t}</a>`)
    .replace(/\*\*([^*]+)\*\*/g, '<b>$1</b>').replace(/\*([^*]+)\*/g, '<i>$1</i>');
  return s.replace(/\u0000(\d+)\u0000/g, (_, n) => parts[n]);
}
function plainOf(md) {
  const kept = [];
  return md.replace(/\\([*`[\]\\{}])/g, (_, c) => { kept.push(c); return `\u0000${kept.length - 1}\u0000`; }).replace(/`([^`]+)`/g, '$1').replace(/\[([^\]]+)\]\([^)\s]+\)/g, '$1')
    .replace(/\*\*([^*]+)\*\*/g, '$1').replace(/\*([^*]+)\*/g, '$1').replace(/\u0000(\d+)\u0000/g, (_, n) => kept[n]);
}
export const paras = body => body.split(/\n\s*\n/).map(p => p.replace(/\s*\n\s*/g, ' ').trim()).filter(Boolean);
/** An entry rendered: plain text, inline HTML, and HTML paragraphs; placeholders still in braces. */
export function render(body) { const ps = paras(body); return { plain: ps.map(plainOf).join('\n\n'), html: ps.map(inline).join(' '), paras: ps.map(p => `<p>${inline(p)}</p>`).join('') }; }
/** Fills {name} placeholders; in HTML the values are escaped unless they are given as { html: '...' }. */
export function fill(s, vars = {}, html = false) {
  return s.replace(HOLE, (m, k) => { if (!(k in vars)) return m; const v = vars[k]; return v && typeof v === 'object' && 'html' in v ? (html ? v.html : v.html.replace(/<[^>]*>/g, '')) : html ? escHtml(v) : String(v); });
}

/* ---- the code that uses the texts ---- */
const SOURCES = ['build.mjs', 'figures.mjs', 'pwa.mjs', 'src'];
export const sourceFiles = () => SOURCES.flatMap(function walk(p) { const a = join(here, p); return statSync(a).isDirectory() ? readdirSync(a).flatMap(f => walk(join(p, f))) : /\.(m?js|html)$/.test(p) ? [p] : []; });
/** Every use of a text: { key, file, line, holes: Set of placeholders the code passes, how: 't' | 'th' | 'tp' | 'ta', fixed: placed by the build }. */
export function uses() {
  const out = [];
  for (const f of sourceFiles()) {
    const src = readFileSync(join(here, f), 'utf8'), lineOf = at => src.slice(0, at).split('\n').length;
    for (const m of src.matchAll(/\{\{(t|tp|ta):([a-z0-9_.-]+)\}\}/g)) out.push({ key: m[2], file: f, line: lineOf(m.index), holes: new Set(), how: m[1], fixed: true });
    if (f.endsWith('.html')) continue;
    // Texts whose key the code makes or passes along (a key returned by a function, then shown with t(key)) are named in a comment:
    // `// texts: uf2.small uf2.partial`. They go to the browser like the others; what such a use fills in is not checked.
    for (const m of src.matchAll(/\/\/ texts: ([a-z0-9_. -]+)/g)) for (const key of m[1].trim().split(/\s+/)) out.push({ key, file: f, line: lineOf(m.index), holes: new Set(), how: 'th', fixed: false, loose: true });
    for (const m of src.matchAll(/(?<![\w.$])(t|th|tp)\('([a-z0-9_.-]+)'(?:,\s*\{([^{}]*)\})?/g)) {
      const holes = new Set((m[3] || '').split(',').map(p => p.split(':')[0].trim()).filter(p => /^[a-z][a-z0-9_]*$/.test(p)));
      out.push({ key: m[2], file: f, line: lineOf(m.index), holes, how: m[1], fixed: f === 'build.mjs' || f.endsWith('.mjs') });
    }
  }
  return out;
}

/** What is wrong: { errors, warnings, doc, used }, each a sentence that names the key. */
export function check(file = FILE) {
  const errors = [], warnings = [], src = readFileSync(file, 'utf8'); let doc;
  try { doc = parse(src); } catch (e) { return { errors: [e.message], warnings }; }
  if (write(doc) !== src) {
    const a = src.split('\n'), b = write(doc).split('\n'), i = a.findIndex((l, k) => l !== b[k]);
    errors.push(`site/text.md is not in its regular form from line ${i + 1}: expected ${JSON.stringify(b[i] ?? '(end of file)')}, found ${JSON.stringify(a[i] ?? '(end of file)')} (one empty line between the parts; notes right under the key)`);
  }
  const all = entries(doc), seen = new Map(), used = uses();
  for (const s of doc.sections) for (const e of s.entries) { if (seen.has(e.key)) errors.push(`${e.key}: twice, at lines ${seen.get(e.key)} and ${e.line}`); seen.set(e.key, e.line); }
  const byKey = new Map(); for (const u of used) { if (!byKey.has(u.key)) byKey.set(u.key, []); byKey.get(u.key).push(u); }
  for (const [key, us] of byKey) {
    const e = all.get(key), where = us.map(u => `${u.file}:${u.line}`).join(', ');
    if (!e) { errors.push(`${key}: used in ${where} but missing from site/text.md`); continue; }
    if (!e.body.trim()) errors.push(`${key}: empty`);
    const has = new Set([...e.body.matchAll(HOLE)].map(m => m[1])), passed = new Set(us.flatMap(u => [...u.holes]));
    for (const u of us) for (const h of u.holes) if (!has.has(h)) errors.push(`${key}: {${h}} is missing from the text; ${u.file}:${u.line} fills it in`);
    for (const h of has) if (!passed.has(h) && !us.some(u => u.loose) && !(ALWAYS.has(h) && us.every(u => u.fixed))) errors.push(`${key}: {${h}} is not filled in by the code (${where})`);
    if (us.some(u => u.how === 't' || u.how === 'ta') && paras(e.body).length > 1) errors.push(`${key}: has paragraphs, but is shown as one line (${where})`);
    const fits = /fits\s+(\d+)/i.exec(e.notes.join(' '))?.[1], len = render(e.body).plain.replace(HOLE, 'xxxxxx').length;
    if (fits && len > +fits * 1.25) warnings.push(`${key}: ${len} characters, its note says it fits ${fits}`);
  }
  for (const [key, e] of all) if (!byKey.has(key)) errors.push(`${key} (line ${e.line}): not used anywhere; remove it, or the code lost it`);
  return { errors, warnings, doc, used };
}

/** The texts that the browser's scripts use, rendered: { key: [plain, html] }, for src/text.js. */
export function forBrowser(doc, used) {
  const all = entries(doc), out = {};
  for (const u of used) if (!u.fixed && all.has(u.key)) { const r = render(all.get(u.key).body); out[u.key] = [r.plain, r.html]; }
  return out;
}

/* ---- for the build, in node ---- */
let cache = null;
const texts = () => { if (!cache) { cache = new Map(); for (const [k, e] of entries(load())) cache.set(k, render(e.body)); } return cache; };
const get = k => { const r = texts().get(k); if (!r) throw new Error(`site/text.md has no text "${k}"`); return r; };
export const t = (k, vars) => fill(get(k).plain, vars);
export const th = (k, vars) => fill(get(k).html, vars, true);
export const tp = (k, vars) => fill(get(k).paras, vars, true);
/** A template's {{t:key}}, {{tp:key}} and {{ta:key}} in place, with the placeholders given. */
export const place = (html, vars = {}) => html.replace(/\{\{(t|tp|ta):([a-z0-9_.-]+)\}\}/g, (_, how, k) => { const r = get(k); return how === 'ta' ? escHtml(fill(r.plain, vars)) : fill(how === 'tp' ? r.paras : r.html, vars, true); });

/* ---- the command ---- */
if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const cmd = process.argv[2];
  if (cmd === 'check') {
    const { errors, warnings, doc } = check();
    for (const w of warnings) console.warn('warning: ' + w);
    for (const e of errors) console.error(e);
    if (errors.length) process.exit(1);
    console.log(`site/text.md: ${entries(doc).size} texts, all used, all placeholders in place${warnings.length ? `, ${warnings.length} warnings` : ''}.`);
  } else if (cmd === 'keys') {
    for (const u of uses()) console.log(`${u.key}\t${relative(here, join(here, u.file))}:${u.line}`);
  } else { console.log('node site/text.mjs check | keys'); process.exit(cmd ? 1 : 0); }
}
