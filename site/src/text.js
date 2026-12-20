// The site's words in the browser: site/build.mjs puts the texts that the scripts use, from site/text.md, into globalThis.NP_TEXT as
// { key: [plain, html] }, placeholders still in braces. t() gives plain text, th() HTML; values filled in are escaped.
const T = globalThis.NP_TEXT ?? {};
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const fill = (s, vars, html) => s.replace(/\{([a-z][a-z0-9_]*)\}/g, (m, k) => vars && k in vars ? (html ? esc(vars[k]) : String(vars[k])) : m);
/** A text as plain text, for textContent and attributes. Without the build (in the tests) it is the key itself. */
export const t = (key, vars) => fill(T[key]?.[0] ?? key, vars, false);
/** A text as HTML, for innerHTML: its bold, links and code kept. */
export const th = (key, vars) => fill(T[key]?.[1] ?? key, vars, true);
