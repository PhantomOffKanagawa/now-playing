// Improv over serial (https://www.improv-wifi.com/serial/), the way ESPHome's improv_serial takes the home's Wi-Fi: packets of
// "IMPROV", version 1, a type, a length, the data and a checksum (the sum of all bytes before it), then a line feed.

const HEADER = [73, 77, 80, 82, 79, 86];  // IMPROV
export const TYPE = { STATE: 1, ERROR: 2, RPC: 3, RESULT: 4 }, COMMAND = { WIFI: 1, STATE: 2, INFO: 3, SCAN: 4 };
export const STATES = { 2: 'ready', 3: 'connecting', 4: 'connected' };
/** Improv's error codes as the keys of their words in site/text.md. */
export const ERRORS = { 1: 'wifi.err.invalid', 2: 'wifi.err.unknown', 3: 'wifi.err.join' };

/** One packet as bytes. */
export function packet(type, data) {
  const out = [...HEADER, 1, type, data.length, ...data]; out.push(out.reduce((a, b) => a + b, 0) & 0xff, 10); return Uint8Array.from(out);
}
/** A request: the command, the length of what follows, then each text as its length and its UTF-8 bytes. */
export function rpc(command, ...texts) {
  const body = []; for (const t of texts) { const b = new TextEncoder().encode(t); if (b.length > 255) throw new Error('too long'); body.push(b.length, ...b); }
  return packet(TYPE.RPC, [command, body.length, ...body]);
}
export const wifi = (ssid, password) => rpc(COMMAND.WIFI, ssid, password);

/** Reads packets out of bytes that also carry the log: push(bytes) and get every whole packet with a right checksum as { type, data }. */
export class Reader {
  constructor() { this.buf = []; }
  push(bytes) {
    const found = []; this.buf.push(...bytes);
    for (;;) {
      let at = -1;
      for (let i = 0; i + HEADER.length <= this.buf.length; i++) if (HEADER.every((h, k) => this.buf[i + k] === h)) { at = i; break; }
      if (at < 0) { this.buf = this.buf.slice(-(HEADER.length - 1)); return found; }
      if (this.buf.length > at + 6 && this.buf[at + 6] !== 1) { this.buf = this.buf.slice(at + 1); continue; }  // "IMPROV" in a log line, not a packet
      if (this.buf.length < at + 9) { this.buf = this.buf.slice(at); return found; }
      const len = this.buf[at + 8], end = at + 9 + len;
      if (this.buf.length < end + 1) { this.buf = this.buf.slice(at); return found; }
      const sum = this.buf.slice(at, end).reduce((a, b) => a + b, 0) & 0xff;
      if (sum === this.buf[end]) found.push({ type: this.buf[at + 7], data: this.buf.slice(at + 9, end) });
      this.buf = this.buf.slice(sum === this.buf[end] ? end + 1 : at + 1);
    }
  }
}
/** The texts of a result: [command, length, (length, text)...]. */
export function texts(data) {
  const out = []; for (let i = 2; i < data.length;) { const n = data[i]; out.push(new TextDecoder().decode(Uint8Array.from(data.slice(i + 1, i + 1 + n)))); i += 1 + n; } return out;
}

/** Sends the home's Wi-Fi over the link and waits until the panel joined it: resolves with the panel's address (its page), or rejects with
 *  an error whose `key` names its words in site/text.md. said(state) hears 'ready', 'connecting' and 'connected' on the way. */
export function joinWifi(link, ssid, password, { wait = 30000, said = () => {} } = {}) {
  const reader = new Reader();
  return new Promise((done, fail) => {
    let timer; const stop = link.onBytes(bytes => {
      for (const p of reader.push(bytes)) {
        if (p.type === TYPE.STATE) said(STATES[p.data[0]] || 'state ' + p.data[0]);
        else if (p.type === TYPE.ERROR && p.data[0]) { end(); fail(Object.assign(new Error('improv error ' + p.data[0]), { key: ERRORS[p.data[0]] || 'wifi.err.other' })); }
        else if (p.type === TYPE.RESULT && p.data[0] === COMMAND.WIFI) { end(); done(texts(p.data)[0] || ''); }
      }
    });
    const end = () => { stop(); clearTimeout(timer); };
    timer = setTimeout(() => { end(); fail(Object.assign(new Error('no answer'), { key: 'wifi.err.timeout' })); }, wait);
    link.writeBytes(wifi(ssid, password)).catch(e => { end(); fail(e); });
  });
}
