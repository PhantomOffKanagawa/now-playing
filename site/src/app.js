// The setup page: copying the firmware to the panel's drive, one USB connection (link.js) for the panel's status, Wi-Fi (Improv), every
// setting (NP1) and the log, and Spotify's client ID. Every word is in site/text.md (src/text.js).
import { Link, colors } from './link.js';
import { Panel } from './panel.js';
import { joinWifi } from './improv.js';
import { uf2Problem } from './uf2.js';
import { STATUS_IDS, statusRows } from './status.js';
import { settingsPanel } from './settings.js';
import { t, th } from './text.js';
// texts: uf2.small uf2.partial uf2.not uf2.chip wifi.err.invalid wifi.err.unknown wifi.err.join wifi.err.other wifi.err.timeout

const $ = id => document.getElementById(id);
const SITE = document.documentElement.dataset.version || '', MOST = 2000;
const link = new Link(), panel = link.supported ? new Panel(link) : null;
globalThis.nowPlayingLink = link;  // for checks of the page with a stand-in port in place of navigator.serial
if (!link.supported) $('noserial').hidden = false;
const say = (id, text, cls = '') => { const e = $(id); e.textContent = text; e.className = 'say ' + cls; };
const portError = e => e.name === 'NotFoundError' ? t('port.none') : t('port.fail', { error: e.message });
/** Opens the cable when it is not open; the first time the browser asks which port. */
async function connect() { if (!link.supported) throw new Error(t('usb.unsupported')); try { await link.connect(); } catch (e) { throw new Error(portError(e)); } }

// ---- Copy buttons
for (const b of document.querySelectorAll('[data-copy]')) b.addEventListener('click', async () => {
  try { await navigator.clipboard.writeText($(b.dataset.copy).textContent.trim()); b.textContent = t('spotify.copied'); } catch { getSelection().selectAllChildren($(b.dataset.copy)); }
  setTimeout(() => { b.textContent = t('spotify.copy'); }, 2000);
});

// ---- 3. The chosen file onto the RPI-RP2 drive
let firmware = null; const canWrite = 'showDirectoryPicker' in window;
$('pick').addEventListener('click', () => {
  const i = document.createElement('input'); i.type = 'file'; i.accept = '.uf2';
  i.addEventListener('change', async () => {
    const f = i.files[0]; if (!f) return; const bytes = new Uint8Array(await f.arrayBuffer()), problem = uf2Problem(bytes);
    if (problem) { firmware = null; $('copy').disabled = true; return say('copysay', t(problem), 'no'); }
    firmware = { name: f.name.replace(/[^\w.-]/g, '_'), bytes }; $('copy').disabled = !canWrite;
    say('copysay', canWrite ? t('copy.ok', { name: f.name, kb: Math.round(bytes.length / 1024) }) : t('copy.nowrite', { name: f.name, kb: Math.round(bytes.length / 1024) }), 'ok');
  });
  i.click();
});
$('copy').addEventListener('click', async () => {
  try {
    const dir = await window.showDirectoryPicker({ mode: 'readwrite' }); let info = '';
    try { info = await (await (await dir.getFileHandle('INFO_UF2.TXT')).getFile()).text(); } catch {}
    if (!/RP2040|RPI-RP2/.test(info) && !confirm(t('copy.notdrive'))) return;
    say('copysay', t('copy.busy'));
    const w = await (await dir.getFileHandle(firmware.name, { create: true })).createWritable(); await w.write(firmware.bytes);
    try { await w.close(); } catch { /* the drive goes away as soon as the chip has the whole file */ }
    say('copysay', t('copy.done'), 'ok');
  } catch (e) { if (e.name !== 'AbortError') say('copysay', t('copy.fail', { error: e.message }), 'no'); }
});

// ---- 4. The connection and what the panel says about itself
let statusTimer = 0;
function showAddress(a) {
  const address = a.replace(/^https?:\/\//, '').replace(/\/.*$/, '');
  for (const e of document.querySelectorAll('.panel-page')) { const l = document.createElement('a'); l.href = `http://${address}/spotify`; l.target = '_blank'; l.rel = 'noopener'; l.textContent = l.href; e.replaceChildren(l); }
}
const newTab = (href, text) => { const a = document.createElement('a'); a.href = href; a.target = '_blank'; a.rel = 'noopener'; a.textContent = text; return a; };
function drawStatus(rows) {
  const dl = $('status'); dl.textContent = '';
  for (const r of rows) {
    const dt = document.createElement('dt'), dd = document.createElement('dd'); dt.textContent = t(r.key);
    const v = r.value.key ? t(r.value.key, r.value.vars) : r.value.text;
    if (r.link) dd.append(newTab(r.link, v), ' · ', newTab(r.link + 'spotify', t('status.page'))); else dd.textContent = v;
    if (r.tag) { const s = document.createElement('span'); s.className = 'tag'; s.textContent = t(r.tag.key); dd.append(' ', s); }
    if (r.note) { const p = document.createElement('p'); p.className = 'newer'; p.innerHTML = th(r.note.key, r.note.vars); dd.append(p); }
    dl.append(dt, dd);
  }
  dl.hidden = !rows.length;
}
async function readStatus() {
  try {
    const hello = await panel.hello(), things = {};
    for (const id of Object.values(STATUS_IDS)) { try { const x = await panel.get(id); if (x) things[id] = x.value; } catch { /* an older panel may lack it */ } }
    drawStatus(statusRows(hello, things, SITE)); say('usbsay', ''); if (hello.address) showAddress(hello.address);
  } catch (e) { say('usbsay', e.message === 'no answer' ? t('status.noanswer') : portError(e), 'no'); }
}
$('connect').addEventListener('click', async () => {
  if (link.open) { await link.disconnect(); return; }
  try { await connect(); say('usbsay', t('status.asking')); await readStatus(); clearInterval(statusTimer); statusTimer = setInterval(() => { if (link.open && !document.hidden) readStatus(); }, 15000); }
  catch (e) { say('usbsay', e.message, 'no'); }
});
let settings = null;
link.onState(s => {
  $('connect').textContent = s === 'open' ? t('usb.disconnect') : t('usb.connect');
  document.body.classList.toggle('connected', s === 'open');
  if (s !== 'open') { clearInterval(statusTimer); say('usbsay', s === 'lost' ? t('status.lost') : t('status.idle'), s === 'lost' ? 'no' : ''); }
  if (s === 'lost') settings?.lost();
  $('logstate').textContent = s === 'open' ? t('log.open') : s === 'lost' ? t('log.lost') : t('log.idle'); $('log').classList.toggle('on', s === 'open');
});

// ---- 5. Wi-Fi through Improv
$('wifi').addEventListener('submit', async e => {
  e.preventDefault();
  const ssid = $('ssid').value.trim(); if (!ssid) return say('wifisay', t('wifi.empty'), 'no');
  $('join').disabled = true;
  try {
    await connect(); say('wifisay', t('wifi.sending'));
    const page = await joinWifi(link, ssid, $('password').value, { said: s => say('wifisay', s === 'connecting' ? t('wifi.connecting') : t('wifi.ready')) });
    $('password').value = '';
    say('wifisay', page ? t('wifi.done', { page }) : t('wifi.donenoaddr'), 'ok'); if (page) showAddress(page);
    if (panel) setTimeout(readStatus, 3000);
  } catch (err) { say('wifisay', err.key ? t(err.key) : err.message, 'no'); } finally { $('join').disabled = false; }
});

// ---- 6. Spotify: the client ID, the redirect URI and the source over USB
$('spotify-form').addEventListener('submit', async e => {
  e.preventDefault();
  const client = $('client').value.trim(); if (!/^[0-9a-f]{32}$/i.test(client)) return say('spotifysay', t('spotify.bad'), 'no');
  try {
    await connect(); say('spotifysay', t('spotify.sending'));
    const hello = await panel.hello();
    await panel.set('spotify_client_id', client); await panel.set('spotify_redirect_uri', $('redirect').textContent.trim()); await panel.set('source', $('source').value);
    if (hello.address) { showAddress(hello.address); say('spotifysay', t('spotify.sent'), 'ok'); } else say('spotifysay', t('spotify.nowifi'), 'ok');
  } catch (err) { say('spotifysay', err.message === 'no answer' ? t('status.noanswer') : err.message, 'no'); }
});

// ---- 8. Every setting
settings = settingsPanel($('settings'), panel, connect);

// ---- The log, as Tidepool's: live, with pause, clear, copy, save and close
{
  const box = $('log'), lines = $('loglines'), open = $('logopen'), kept = []; let paused = false, waiting = [];
  if (!link.supported) open.hidden = true;
  const add = text => {
    const follow = lines.scrollHeight - lines.scrollTop - lines.clientHeight < 24, row = document.createElement('div');
    for (const { text: x, cls } of colors(text)) { const s = document.createElement('span'); if (cls) s.className = cls; s.textContent = x; row.append(s); }
    lines.append(row); kept.push(text.replace(/\x1b\[[0-9;]*m/g, ''));
    while (kept.length > MOST) { kept.shift(); lines.firstChild?.remove(); }
    if (follow) lines.scrollTop = lines.scrollHeight;
  };
  link.onLine(l => { if (box.hidden || l.startsWith('NP1 ')) return; if (paused) { waiting.push(l); if (waiting.length > MOST) waiting.shift(); } else add(l); });
  const hide = () => { box.hidden = true; open.textContent = t('log.show'); };
  open.addEventListener('click', async () => {
    if (!box.hidden) return hide();
    box.hidden = false; open.textContent = t('log.hide');
    try { await connect(); } catch (e) { $('logstate').textContent = e.message; }
  });
  box.querySelector('.log-tools').addEventListener('click', async e => {
    const b = e.target.closest('button'), what = b?.dataset.do; if (!what) return;
    if (what === 'pause') { paused = !paused; b.setAttribute('aria-pressed', String(paused)); b.textContent = paused ? t('log.goon') : t('log.pause'); if (!paused) { const w = waiting; waiting = []; w.forEach(add); } }
    if (what === 'clear') { kept.length = 0; lines.textContent = ''; }
    if (what === 'copy') { try { await navigator.clipboard.writeText(kept.join('\n')); $('logstate').textContent = t('log.copied', { n: kept.length }); } catch { $('logstate').textContent = t('log.nocopy'); } }
    if (what === 'save') { const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([kept.join('\n') + '\n'], { type: 'text/plain' })); a.download = `now-playing-log-${new Date().toISOString().slice(0, 19).replace(/:/g, '-')}.txt`; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 1000); }
    if (what === 'close') hide();
  });
}
