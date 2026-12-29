// The log, status and settings share a single reader. Improv needs exclusive access.
const ESC = /\x1b\[[0-9;]*m/g;
/** Errors after which Web Serial hands out a new reader on the same open port. */
const RECOVERABLE = new Set(['BufferOverrunError', 'BreakError', 'FramingError', 'ParityError']);

export class Link {
  /** serial: navigator.serial, or a stand-in in the tests. */
  constructor(serial = globalThis.navigator?.serial) {
    this.serial = serial; this.port = null; this.open = false; this.reader = null; this.done = null;
    this.lines = new Set(); this.borrowed = false; this.states = new Set(); this.rest = '';
  }
  get supported() { return !!this.serial; }
  /** fn(line) for every line the panel writes; returns a function that stops it. */
  onLine(fn) { this.lines.add(fn); return () => this.lines.delete(fn); }
  async withPort(use) {
    if (!this.open || this.borrowed) throw new Error('USB port unavailable');
    this.borrowed = true;
    try {
      await this.reader?.cancel();
      await this.done;
      return await use(this.port);
    } finally {
      this.borrowed = false;
      this.rest = '';
      if (this.open) this.done = this.read();
    }
  }
  /** fn(state) when the link opens or closes: 'open', 'closed', or 'lost' (the cable went). */
  onState(fn) { this.states.add(fn); return () => this.states.delete(fn); }
  tell(s) { for (const f of this.states) f(s); }

  /** Opens the port, asking for it the first time (that needs a click). Does nothing when it is open already. */
  async connect() {
    if (this.open) return;
    if (!this.port) this.port = await this.serial.requestPort();
    await this.port.open({ baudRate: 115200 });  // ESPHome's logger; on the Pico's own USB the rate does not matter
    this.open = true; this.rest = ''; this.tell('open');
    this.done = this.read();
  }
  async read() {
    const dec = new TextDecoder();
    try {
      while (this.port?.readable) {
        this.reader = this.port.readable.getReader();
        try { for (;;) { const { value, done } = await this.reader.read(); if (done) return; this.take(dec.decode(value, { stream: true })); } }
        catch (e) {
          // A break, a framing or parity error, or bytes the browser had no room for end only this reader: the port gives a new one and goes on.
          // Only a NetworkError (the cable went) or anything unknown ends the link.
          console.warn('Now Playing: reading from the panel:', e?.name, e?.message);
          if (!RECOVERABLE.has(e?.name)) throw e;
        }
        finally { this.reader?.releaseLock(); this.reader = null; }
      }
      throw new Error('the port has nothing more to read');
    } catch (e) { if (this.open) { this.open = false; this.why = e?.name || ''; try { await this.port.close(); } catch {} this.tell('lost'); } }
  }
  /** Text as it comes: split into lines, without Improv's packets and without anything binary. */
  take(text) {
    const parts = (this.rest + text).split('\n'); this.rest = parts.pop();
    if (this.rest.length > 4096) this.rest = '';
    for (let line of parts) {
      line = line.replace(/\r$/, '');
      const i = line.indexOf('IMPROV'); if (i >= 0) line = line.slice(0, i);
      if (/[\x00-\x08\x0e-\x1a\x1c-\x1f�]/.test(line)) continue;
      if (!line.replace(ESC, '').trim()) continue;
      for (const f of this.lines) f(line);
    }
  }
  async writeBytes(data) {
    if (!this.open || this.borrowed) throw new Error('USB port unavailable');
    const w = this.port.writable.getWriter(); try { await w.write(data); } finally { w.releaseLock(); }
  }
  /** Writes a line to the panel. */
  write(line) { return this.writeBytes(new TextEncoder().encode(line + '\n')); }
  async disconnect() {
    if (!this.open) return; this.open = false;
    try { await this.reader?.cancel(); } catch {}
    await this.done; try { await this.port.close(); } catch {}
    this.tell('closed');
  }
}

/** ESPHome's color codes as pieces [{ text, cls }], for the log. */
export function colors(line) {
  const out = []; let cls = '', at = 0; const names = { 31: 'red', 32: 'green', 33: 'yellow', 34: 'blue', 35: 'magenta', 36: 'cyan', 37: 'white' };
  for (const m of line.matchAll(/\x1b\[([0-9;]*)m/g)) {
    if (m.index > at) out.push({ text: line.slice(at, m.index), cls }); at = m.index + m[0].length;
    const codes = m[1].split(';').map(Number); if (codes.includes(0) || m[1] === '') cls = ''; for (const c of codes) if (names[c]) cls = names[c];
  }
  if (at < line.length) out.push({ text: line.slice(at), cls });
  return out;
}
