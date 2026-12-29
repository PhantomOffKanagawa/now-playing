// What the panel says about itself, as rows for the status block of the setup page: from `hello` and from a few of its things (NP1,
// docs/USB.md). Pure, for the tests: the page renders the rows with t(row.key) and t(row.value.key, row.value.vars).
// texts: status.name status.version status.board status.address status.wifi status.own status.source status.player status.playing status.memory status.spotify status.on status.off status.none status.signedin status.signedout status.current status.newer

/** The things of the panel (their IDs as ESPHome makes them from the names in firmware/panel.yaml) that the status shows. */
export const STATUS_IDS = { source: 'source', player: 'media_player', playing: 'now_playing', memory: 'memory_free', spotify: 'spotify' };

/** Whether version a is newer than version b ("0.2.10" > "0.2.9"); false when either is not three numbers. */
export function newer(a, b) {
  const p = v => /^(\d+)\.(\d+)\.(\d+)$/.exec(String(v || ''))?.slice(1).map(Number);
  const x = p(a), y = p(b); if (!x || !y) return false;
  for (let i = 0; i < 3; i++) if (x[i] !== y[i]) return x[i] > y[i];
  return false;
}

/** The rows: [{ key, value: { text } | { key, vars }, link?, note? }]. things: { id: value }. site: this site's version. */
export function statusRows(hello, things = {}, site = '') {
  const none = { key: 'status.none' }, text = v => v === undefined || v === null || v === '' ? none : { text: String(v) };
  const rows = [{ key: 'status.name', value: text(hello.name) }];
  const version = { key: 'status.version', value: text(hello.version) };
  if (newer(site, hello.version)) version.note = { key: 'status.newer', vars: { site, panel: hello.version } }; else if (site && site === hello.version) version.tag = { key: 'status.current' };
  rows.push(version);
  const boards = {cosmic_unicorn:'Cosmic Unicorn · 32×32',matrix_portal_s3:'MatrixPortal S3 · 64×64'};
  if (hello.board) rows.push({ key: 'status.board', value: { text: Object.hasOwn(boards,hello.board) ? boards[hello.board] : String(hello.board) } });
  const onWifi = typeof hello.wifi === 'boolean' ? hello.wifi : !!hello.address;
  rows.push({ key: 'status.wifi', value: onWifi && hello.address ? { key: 'status.on', vars: { address: hello.address } } : onWifi ? { text: '✓' } : { key: 'status.off' } });
  if (hello.address) rows.push({ key: 'status.address', value: { text: hello.address }, link: `http://${hello.address}/` });
  if (hello.own_network) rows.push({ key: 'status.own', value: { text: hello.own_network } });
  if (STATUS_IDS.source in things) rows.push({ key: 'status.source', value: text(things[STATUS_IDS.source]) });
  // Up to four players in one setting, separated by spaces (README.md, "Choose the players").
  if (STATUS_IDS.player in things) rows.push({ key: 'status.player', value: text(String(things[STATUS_IDS.player] ?? '').trim().split(/\s+/).filter(Boolean).join(', ')) });
  if (STATUS_IDS.playing in things) rows.push({ key: 'status.playing', value: text(things[STATUS_IDS.playing]) });
  if (STATUS_IDS.spotify in things) {
    const s = String(things[STATUS_IDS.spotify] ?? '');
    rows.push({ key: 'status.spotify', value: /^signed in/i.test(s) ? { key: 'status.signedin' } : /^not signed in/i.test(s) || !s ? { key: 'status.signedout' } : { text: s } });
  }
  if (STATUS_IDS.memory in things) { const b = Number(things[STATUS_IDS.memory]); rows.push({ key: 'status.memory', value: Number.isFinite(b) && b > 0 ? { text: `${Math.round(b / 1024)} KB` } : none }); }
  return rows;
}
