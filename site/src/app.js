// The setup page: one USB connection (link.js) for the panel's status, Wi-Fi (Improv), every setting (NP1) and the log, and the Spotify
// sign-in that this site makes (spotify.js) and hands to the panel. Every word is in site/text.md (src/text.js).
import { Link, colors } from './link.js';
import { Panel } from './panel.js';
import { joinWifi } from './improv.js';
import { STATUS_IDS, statusRows } from './status.js';
import { settingsPanel } from './settings.js';
import { KEYS, beginSignIn, isClient } from './spotify.js';
import { t, th } from './text.js';
// texts: wifi.err.invalid wifi.err.unknown wifi.err.join wifi.err.other wifi.err.timeout

const $ = id => document.getElementById(id);
const boards = [...document.querySelectorAll('input[name="board"]')];
function selectBoard(name) {
  const board = boards.find(input => input.value === name);
  if (board) board.checked = true;
}
selectBoard(new URLSearchParams(location.search).get('board'));
for (const board of boards) board.addEventListener('change', () => {
  const url = new URL(location.href);
  url.searchParams.set('board',board.value);
  history.replaceState(null,'',url);
});
const SITE = document.documentElement.dataset.version || '', MOST = 2000;
const link = new Link(), panel = link.supported ? new Panel(link) : null;
globalThis.nowPlayingLink = link;  // for checks of the page with a stand-in port in place of navigator.serial
if (!link.supported) $('noserial').hidden = false;
const say = (id, text, cls = '') => { const e = $(id); e.textContent = text; e.className = 'say ' + cls; };
const portError = e => e.name === 'NotFoundError' ? t('port.none') : t('port.fail', { error: e.message });
/** Opens the cable when it is not open; the first time the browser asks which port. */
async function connect() { if (!link.supported) throw new Error(t('usb.unsupported')); try { await link.connect(); } catch (e) { throw new Error(portError(e)); } }

// ---- Copy buttons: the redirect URI, the Spotify sign-in
for (const b of document.querySelectorAll('[data-copy]')) b.addEventListener('click', async () => {
  const e = $(b.dataset.copy), text = ('value' in e ? e.value : e.textContent).trim();
  try { await navigator.clipboard.writeText(text); b.textContent = t('spotify.copied'); } catch { if ('select' in e) e.select(); else getSelection().selectAllChildren(e); }
  setTimeout(() => { b.textContent = t('spotify.copy'); }, 2000);
});

// ---- 4. The connection, what the panel says about itself, and the Wi-Fi
let statusTimer = 0;
const newTab = (href, text) => { const a = document.createElement('a'); a.href = href; a.target = '_blank'; a.rel = 'noopener'; a.textContent = text; return a; };
function drawStatus(rows) {
  const dl = $('status'); dl.textContent = '';
  for (const r of rows) {
    const dt = document.createElement('dt'), dd = document.createElement('dd'); dt.textContent = t(r.key);
    const v = r.value.key ? t(r.value.key, r.value.vars) : r.value.text;
    if (r.link) dd.append(newTab(r.link, v)); else dd.textContent = v;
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
    selectBoard(hello.board);
    drawStatus(statusRows(hello, things, SITE)); say('usbsay', '');
  } catch (e) { say('usbsay', e.message === 'no answer' ? t('status.noanswer') : portError(e), 'no'); }
}
$('connect').addEventListener('click', async () => {
  if (link.open) { await link.disconnect(); return; }
  try { await connect(); say('usbsay', t('status.asking')); await readStatus(); clearInterval(statusTimer); statusTimer = setInterval(() => { if (link.open && !document.hidden) readStatus(); }, 15000); handover(); }
  catch (e) { say('usbsay', e.message, 'no'); }
});
let settings = null;
link.onState(s => {
  $('connect').textContent = s === 'open' ? t('usb.disconnect') : t('usb.connect');
  document.body.classList.toggle('connected', s === 'open'); $('wifi').hidden = s !== 'open';
  if (s !== 'open') { clearInterval(statusTimer); $('status').hidden = true; say('usbsay', s === 'lost' ? t('status.lost') : t('status.idle'), s === 'lost' ? 'no' : ''); }
  if (s === 'lost') settings?.lost();
  $('logstate').textContent = s === 'open' ? t('log.open') : s === 'lost' ? t('log.lost') : t('log.idle'); $('log').classList.toggle('on', s === 'open');
});
$('wifi').addEventListener('submit', async e => {
  e.preventDefault();
  const ssid = $('ssid').value.trim(); if (!ssid) return say('wifisay', t('wifi.empty'), 'no');
  $('join').disabled = true;
  try {
    await connect(); say('wifisay', t('wifi.sending'));
    const page = await joinWifi(link, ssid, $('password').value, { said: s => say('wifisay', s === 'connecting' ? t('wifi.connecting') : t('wifi.ready')) });
    $('password').value = '';
    say('wifisay', page ? t('wifi.done', { page: page.replace(/^https?:\/\//, '').replace(/\/$/, '') }) : t('wifi.donenoaddr'), 'ok');
    if (panel) setTimeout(readStatus, 3000);
  } catch (err) { say('wifisay', err.key ? t(err.key) : err.message, 'no'); } finally { $('join').disabled = false; }
});

// ---- 6. Spotify: the sign-in starts here and comes back from callback/ in the tab's session storage
const REDIRECT = $('redirect').textContent.trim();
$('client').value = localStorage.getItem(KEYS.client) || '';
$('client').addEventListener('change', () => { const c = $('client').value.trim(); if (c) localStorage.setItem(KEYS.client, c); else localStorage.removeItem(KEYS.client); });
$('spotify-form').addEventListener('submit', async e => {
  e.preventDefault();
  const client = $('client').value.trim(); if (!isClient(client)) return say('spotifysay', t('spotify.bad'), 'no');
  if (!window.isSecureContext || !crypto.subtle) return say('spotifysay', t('spotify.insecure'), 'no');
  localStorage.setItem(KEYS.client, client); say('spotifysay', t('spotify.going'));
  try { await beginSignIn(client, REDIRECT); } catch (err) { say('spotifysay', err.message, 'no'); }
});
let handing = false;
/** The sign-in the callback page left: to the panel over USB when it is connected, else shown once, to paste into Home Assistant. */
async function handover() {
  const text = sessionStorage.getItem(KEYS.signin), box = $('hand'), paste = $('paste');
  if (!text || handing) { if (!text) { box.hidden = true; $('signintext').value = ''; } return; }
  box.hidden = false;
  if (panel && link.open) {
    handing = true; say('handsay', t('spotify.sending')); paste.hidden = true;
    try {
      try { await panel.set('spotify_client_id', text.split(':')[0]); } catch { /* the sign-in carries the client ID too */ }
      await panel.set('spotify_sign-in', text);
      sessionStorage.removeItem(KEYS.signin); $('signintext').value = ''; say('handsay', t('spotify.sent'), 'ok');
      setTimeout(readStatus, 3000);
    } catch (err) { say('handsay', t('spotify.usbfail', { error: err.message === 'no answer' ? t('status.noanswer') : err.message }), 'no'); $('signintext').value = text; paste.hidden = false; }
    finally { handing = false; }
  } else { say('handsay', ''); $('signintext').value = text; paste.hidden = false; }
}
$('forget').addEventListener('click', () => { sessionStorage.removeItem(KEYS.signin); $('signintext').value = ''; $('paste').hidden = true; say('handsay', t('spotify.forgotten'), 'ok'); });
handover();
if (sessionStorage.getItem(KEYS.signin) && location.hash === '#spotify') $('spotify').scrollIntoView();

// ---- 7. Every setting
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
