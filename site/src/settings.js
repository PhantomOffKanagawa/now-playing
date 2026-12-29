// Every setting over the cable (docs/USB.md): the page asks the panel what it has (`list`) and draws a card for each, from the kind, range
// and options the panel reports, so that a new setting appears by itself. Adapted from the sister project Tidepool's settings panel.
import { t } from './text.js';
// texts: set.group.main set.group.config set.group.diagnostic

const GROUPS = [['', 'set.group.main'], ['config', 'set.group.config'], ['diagnostic', 'set.group.diagnostic']];
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
const unit = x => x.unit ? ' ' + x.unit : '';
/** A thing's value as its card shows it. */
export const shown = x => x.kind === 'number' ? `${x.value}${unit(x)}` : x.kind === 'sensor' ? (x.value === null || x.value === undefined ? '—' : `${x.value}${unit(x)}`) : x.kind === 'switch' || x.kind === 'light' ? (x.value ? t('set.value.on') : t('set.value.off')) : String(x.value ?? '');
/** Whether pressing a button needs a yes first. */
export const careful = id => /restart|reset|erase|forget|factory/.test(id);

/** The settings in `box`: an open button, then a card for each thing the panel lists. connect(): opens the cable when it is not open. */
export function settingsPanel(box, panel, connect) {
  const go = box.querySelector('.settings-open'), state = box.querySelector('.settings-state'), list = box.querySelector('.settings-list'), again = box.querySelector('.settings-again');
  if (!panel) { go.hidden = true; state.textContent = t('set.unsupported'); return; }
  let things = [];
  const say = text => { state.textContent = text; };
  async function load() {
    say(t('set.asking')); list.textContent = '';
    try { const h = await panel.hello(); things = await panel.list();
      if (h.board === 'matrix_portal_s3') {
        const unsupported = new Set(['auto_brightness','least_brightness','room_light','night_below_room_light','check_spotify_certificates']);
        things = things.filter(x => !unsupported.has(x.id));
      }
      say(t('set.connected', { name: h.name ?? '', version: h.version ?? '', n: things.length })); draw(); again.hidden = false; }
    catch (e) { say(e.message === 'no answer' ? t('set.noanswer') : t('set.said', { error: e.message })); }
  }
  function draw() {
    list.textContent = '';
    for (const [g, title] of GROUPS) {
      const mine = things.filter(x => (x.group ?? '') === g); if (!mine.length) continue;
      const sec = el('section', 'set-group'), grid = el('div', 'set-grid'); sec.append(el('h4', '', t(title)), grid); list.append(sec);
      for (const x of mine) grid.append(card(x));
    }
  }
  function card(x) {
    const c = el('div', `set-card ${x.kind}`), top = el('div', 'set-top'), val = el('span', 'set-value', shown(x)), note = el('span', 'set-note');
    note.setAttribute('role', 'status'); top.append(el('span', 'set-name', x.name), val); c.append(top);
    const tell = (text, kind = '') => { note.textContent = text; note.className = 'set-note ' + kind; };
    let sync = () => {};
    const send = async (value, show = value) => {
      tell(t('set.sending')); c.classList.add('busy');
      try { const r = await panel.set(x.id, value); x.value = 'value' in r ? r.value : show; val.textContent = shown(x); tell(t('set.done'), 'ok'); }
      catch (e) { tell(t('set.refused', { error: e.message }), 'no'); try { Object.assign(x, await panel.get(x.id)); val.textContent = shown(x); sync(); } catch {} }
      finally { c.classList.remove('busy'); }
    };
    if (x.kind === 'select') {
      const s = el('select'); s.setAttribute('aria-label', x.name); for (const o of x.choices ?? []) { const op = el('option', '', o); op.value = o; s.append(op); }
      sync = () => { s.value = x.value; }; sync(); s.addEventListener('change', () => send(s.value)); c.append(s);
    } else if (x.kind === 'number') {
      const r = el('input'); Object.assign(r, { type: 'range', min: x.min, max: x.max, step: x.step || 'any' }); r.setAttribute('aria-label', x.name);
      const ends = el('div', 'set-ends'); ends.append(el('span', '', `${x.min}${unit(x)}`), el('span', '', `${x.max}${unit(x)}`));
      sync = () => { r.value = x.value; }; sync();
      r.addEventListener('input', () => { val.textContent = `${r.value}${unit(x)}`; }); r.addEventListener('change', () => send(r.value, +r.value)); c.append(r, ends);
    } else if (x.kind === 'switch' || x.kind === 'light') {
      const lab = el('label', 'set-switch'), b = el('input'); b.type = 'checkbox'; b.setAttribute('role', 'switch'); lab.append(b, el('span', '', t('set.on')));
      sync = () => { b.checked = !!x.value; }; sync(); b.addEventListener('change', () => send(b.checked ? 'on' : 'off', b.checked)); c.append(lab);  // 'on' and 'off' are the protocol's words
      if (x.kind === 'light') {
        const r = el('input'); Object.assign(r, { type: 'range', min: 1, max: 100, step: 1, value: x.brightness ?? 100 }); r.setAttribute('aria-label', t('set.brightness', { name: x.name }));
        r.addEventListener('change', async () => { await send(r.value, true); x.brightness = +r.value; sync(); }); c.append(r);
      }
    } else if (x.kind === 'text') {
      const f = el('form', 'set-text'), i = el('input'); i.value = x.value ?? ''; if (x.max) i.maxLength = x.max; i.setAttribute('aria-label', x.name);
      f.append(i, el('button', '', t('set.save'))); f.addEventListener('submit', e => { e.preventDefault(); send(i.value); }); c.append(f);
    } else if (x.kind === 'button') {
      const b = el('button', 'set-press', x.name); b.type = 'button'; c.textContent = ''; c.append(b);
      b.addEventListener('click', async () => {
        if (careful(x.id) && !confirm(t('set.sure', { name: x.name }))) return;
        tell(t('set.sending')); try { await panel.press(x.id); tell(t('set.pressed'), 'ok'); } catch (e) { tell(t('set.refused', { error: e.message }), 'no'); }
      });
    } else c.classList.add('read');
    c.append(note); return c;
  }
  go.addEventListener('click', async () => { try { await connect(); await load(); } catch (e) { say(e.message); } });
  again.addEventListener('click', load);
  return { lost: () => say(t('set.lost')) };
}
