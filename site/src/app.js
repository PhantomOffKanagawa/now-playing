// The setup page: copying the firmware to the panel's drive, Wi-Fi through Improv, every setting through NP1, Spotify's client ID, and
// the log. One USB link (link.js) serves them all.
import { Link, colors } from './link.js';
import { Panel } from './panel.js';
import { joinWifi } from './improv.js';
import { uf2Problem } from './uf2.js';

const $ = id => document.getElementById(id);
const link = new Link(), panel = link.supported ? new Panel(link) : null;
if (!link.supported) $('noserial').hidden = false;
const usb = async () => { if (!link.supported) throw new Error('This browser has no USB serial: use Chrome or Edge on a computer.'); await link.connect(); };
const portError = e => e.name === 'NotFoundError' ? 'No port was chosen.' : e.message;

// ---- Copy buttons
for (const b of document.querySelectorAll('[data-copy]')) b.addEventListener('click', async () => {
  try { await navigator.clipboard.writeText($(b.dataset.copy).textContent); b.textContent = 'Copied'; } catch { b.textContent = 'Select it and copy'; }
  setTimeout(() => { b.textContent = 'Copy'; }, 2000);
});

// ---- Install: the chosen file onto the RPI-RP2 drive
let firmware = null; const isay = (t, cls = '') => { $('installsay').textContent = t; $('installsay').className = 'say ' + cls; };
$('pick').addEventListener('click', () => {
  const i = document.createElement('input'); i.type = 'file'; i.accept = '.uf2';
  i.addEventListener('change', async () => {
    const f = i.files[0]; if (!f) return; const bytes = new Uint8Array(await f.arrayBuffer()), problem = uf2Problem(bytes);
    if (problem) { firmware = null; $('copy').disabled = true; return isay(problem, 'no'); }
    firmware = { name: f.name.replace(/[^\w.-]/g, '_'), bytes }; $('copy').disabled = !('showDirectoryPicker' in window);
    isay(`${f.name}: firmware for the RP2040, ${Math.round(bytes.length / 1024)} KB.` + ('showDirectoryPicker' in window ? ' Now copy it to the RPI-RP2 drive.' : ' This browser cannot write to a drive: copy the file onto RPI-RP2 yourself.'), 'ok');
  });
  i.click();
});
$('copy').addEventListener('click', async () => {
  try {
    const dir = await window.showDirectoryPicker({ mode: 'readwrite' }); let info = '';
    try { info = await (await (await dir.getFileHandle('INFO_UF2.TXT')).getFile()).text(); } catch {}
    if (!/RP2040|RPI-RP2/.test(info) && !confirm('This does not look like the RPI-RP2 drive (it has no INFO_UF2.TXT of the RP2040). Copy anyway?')) return;
    isay('Copying…');
    const w = await (await dir.getFileHandle(firmware.name, { create: true })).createWritable(); await w.write(firmware.bytes);
    try { await w.close(); } catch { /* the drive goes away as soon as the chip has the whole file */ }
    isay('Copied. The drive disappears and the panel starts with the new firmware.', 'ok');
  } catch (e) { if (e.name !== 'AbortError') isay('Could not copy: ' + e.message, 'no'); }
});

// ---- Wi-Fi through Improv
$('join').addEventListener('click', async () => {
  const say = (t, cls = '') => { $('wifisay').textContent = t; $('wifisay').className = 'say ' + cls; };
  const ssid = $('ssid').value.trim(); if (!ssid) return say('Enter the name of the Wi-Fi.', 'no');
  $('join').disabled = true;
  try {
    await usb(); say('Sending…');
    const page = await joinWifi(link, ssid, $('password').value, { said: s => say(s === 'connecting' ? 'The panel is joining the network…' : 'The panel is ' + s + '.') });
    $('password').value = ''; say('The panel joined the network' + (page ? ': its page is ' + page : '.'), 'ok'); if (page) showPanel(page);
  } catch (e) { say(portError(e), 'no'); } finally { $('join').disabled = false; }
});

/** Where the panel's own page is, once known (from Improv or from hello). */
function showPanel(address) {
  const base = /^https?:\/\//.test(address) ? address.replace(/\/$/, '') : 'http://' + address; const a = document.createElement('a');
  a.href = base + '/spotify'; a.textContent = base + '/spotify'; a.target = '_blank'; $('panellink').textContent = 'open '; $('panellink').append(a);
}

// ---- Spotify: the client ID, the redirect address and the source over USB
$('sendspotify').addEventListener('click', async () => {
  const say = (t, cls = '') => { $('spotifysay').textContent = t; $('spotifysay').className = 'say ' + cls; };
  const client = $('client').value.trim(); if (!/^[0-9a-f]{32}$/i.test(client)) return say('A client ID is 32 letters and digits: copy it from the app\'s settings.', 'no');
  try {
    await usb(); say('Sending…');
    const hello = await panel.hello();
    await panel.set('spotify_client_id', client); await panel.set('spotify_redirect_uri', $('redirect').textContent.trim()); await panel.set('source', $('source').value);
    say('The panel has it. Now sign in on its page.', 'ok'); if (hello.address) showPanel(hello.address);
    else say('The panel has it, but no Wi-Fi yet: do step 2 first, then sign in on its page.', 'ok');
  } catch (e) { say(e.message === 'no answer' ? 'The panel does not answer: is it running Now Playing 0.2 or newer?' : portError(e), 'no'); }
});

// ---- Every setting
(function settings(box) {
  const go = box.querySelector('.settings-open'), state = box.querySelector('.settings-state'), list = box.querySelector('.settings-list'), again = box.querySelector('.settings-again');
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
  const unit = x => x.unit ? ' ' + x.unit : '';
  const shown = x => x.kind === 'number' ? `${x.value}${unit(x)}` : x.kind === 'sensor' ? (x.value == null ? '—' : `${x.value}${unit(x)}`) : x.kind === 'switch' || x.kind === 'light' ? (x.value ? 'on' : 'off') : String(x.value ?? '');
  let things = [];
  async function load() {
    state.textContent = 'Asking the panel…'; list.textContent = '';
    try { const h = await panel.hello(); things = await panel.list(); state.textContent = `${h.name ?? ''} ${h.version ?? ''}: ${things.length} settings, buttons and readings.` + (h.address ? ` Its address: ${h.address}` : ''); draw(); again.hidden = false; if (h.address) showPanel(h.address); }
    catch (e) { state.textContent = e.message === 'no answer' ? 'The panel does not answer. Is it running Now Playing, and has it started?' : 'The panel said: ' + e.message; }
  }
  function draw() {
    list.textContent = '';
    for (const [g, title] of [['', 'Main'], ['config', 'Setup'], ['diagnostic', 'Readings']]) {
      const mine = things.filter(x => (x.group ?? '') === g); if (!mine.length) continue;
      const sec = el('section', 'set-group'), grid = el('div', 'set-grid'); sec.append(el('h4', '', title), grid); list.append(sec);
      for (const x of mine) grid.append(card(x));
    }
  }
  function card(x) {
    const c = el('div', `set-card ${x.kind}`), top = el('div', 'set-top'), val = el('span', 'set-value', shown(x)), note = el('span', 'set-note');
    note.setAttribute('role', 'status'); top.append(el('span', 'set-name', x.name), val); c.append(top);
    const tell = (text, kind = '') => { note.textContent = text; note.className = 'set-note ' + kind; };
    let sync = () => {};
    const send = async (value, show = value) => {
      tell('Sending…'); c.classList.add('busy');
      try { const r = await panel.set(x.id, value); x.value = 'value' in r ? r.value : show; val.textContent = shown(x); tell('Done', 'ok'); }
      catch (e) { tell('Not taken: ' + e.message, 'no'); try { Object.assign(x, await panel.get(x.id)); val.textContent = shown(x); sync(); } catch {} }
      finally { c.classList.remove('busy'); }
    };
    if (x.kind === 'select') {
      const s = el('select'); s.setAttribute('aria-label', x.name); for (const o of x.choices ?? []) { const op = el('option', '', o); op.value = o; s.append(op); }
      sync = () => { s.value = x.value; }; sync(); s.addEventListener('change', () => send(s.value)); c.append(s);
    } else if (x.kind === 'number') {
      const r = el('input'); Object.assign(r, { type: 'range', min: x.min, max: x.max, step: x.step || 'any' }); r.setAttribute('aria-label', x.name);
      sync = () => { r.value = x.value; }; sync(); r.addEventListener('input', () => { val.textContent = `${r.value}${unit(x)}`; }); r.addEventListener('change', () => send(r.value, +r.value)); c.append(r);
    } else if (x.kind === 'switch' || x.kind === 'light') {
      const lab = el('label', 'row'), b = el('input'); b.type = 'checkbox'; b.style.width = 'auto'; b.setAttribute('role', 'switch'); lab.append(b, el('span', '', 'On'));
      sync = () => { b.checked = !!x.value; }; sync(); b.addEventListener('change', () => send(b.checked ? 'on' : 'off', b.checked)); c.append(lab);
    } else if (x.kind === 'text') {
      const f = el('form', 'set-text'), i = el('input'); i.value = x.value ?? ''; if (x.max) i.maxLength = x.max; i.setAttribute('aria-label', x.name);
      f.append(i, el('button', '', 'Save')); f.addEventListener('submit', e => { e.preventDefault(); send(i.value); }); c.append(f);
    } else if (x.kind === 'button') {
      const b = el('button', 'set-press', x.name); c.textContent = ''; c.append(b);
      b.addEventListener('click', async () => {
        if (/restart|erase|forget|factory/.test(x.id) && !confirm(`${x.name}: sure?`)) return;
        tell('Sending…'); try { await panel.press(x.id); tell('Done', 'ok'); } catch (e) { tell('Not taken: ' + e.message, 'no'); }
      });
    } else c.classList.add('read');
    c.append(note); return c;
  }
  if (!link.supported) { go.disabled = true; return; }
  go.addEventListener('click', async () => { try { await usb(); await load(); } catch (e) { state.textContent = portError(e); } });
  again.addEventListener('click', load);
  link.onState(s => { if (s === 'lost') state.textContent = 'The cable was unplugged.'; });
})($('settings'));

// ---- Log
const logText = $('logtext'); let logging = false; const kept = [];
link.onLine(line => {
  if (!logging || line.startsWith('NP1 ')) return; kept.push(line.replace(/\x1b\[[0-9;]*m/g, '')); if (kept.length > 5000) kept.shift();
  const div = document.createElement('div'); for (const p of colors(line)) { const s = document.createElement('span'); if (p.cls) s.className = p.cls; s.textContent = p.text; div.append(s); }
  const end = logText.scrollTop + logText.clientHeight >= logText.scrollHeight - 30; logText.append(div); while (logText.childNodes.length > 2000) logText.firstChild.remove(); if (end) logText.scrollTop = logText.scrollHeight;
});
$('logopen').addEventListener('click', async () => { try { await usb(); logging = true; $('logopen').disabled = true; } catch (e) { logText.textContent = portError(e); } });
$('logclear').addEventListener('click', () => { logText.textContent = ''; kept.length = 0; });
$('logsave').addEventListener('click', () => { const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([kept.join('\n') + '\n'], { type: 'text/plain' })); a.download = 'now-playing-log.txt'; a.click(); });

if ('serviceWorker' in navigator && location.protocol === 'https:') navigator.serviceWorker.register('sw.js').catch(() => {});
