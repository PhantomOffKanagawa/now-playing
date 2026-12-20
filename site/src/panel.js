// The panel's settings over the USB cable (docs/USB.md): lines `NP1 <seq> <command>` to the panel, `NP1 {json}` lines back that repeat
// seq, the last of each reply with "ok". The protocol of the sister project Tidepool with another prefix.

export const PREFIX = 'NP1 ';

export class Panel {
  constructor(link, { wait = 5000 } = {}) {
    this.link = link; this.wait = wait; this.seq = Math.floor(Math.random() * 1000); this.open = new Map();
    link.onLine(line => this.take(line));
  }
  take(line) {
    if (!line.startsWith(PREFIX + '{')) return; let o; try { o = JSON.parse(line.slice(PREFIX.length)); } catch { return; }
    const r = this.open.get(o.seq); if (!r) return;
    if ('ok' in o) { this.open.delete(o.seq); clearTimeout(r.timer); o.ok ? r.done({ items: r.items, last: o }) : r.fail(Object.assign(new Error(o.error || 'refused'), { reply: o })); }
    else r.items.push(o);
  }
  /** Sends one command and waits for its whole reply. A command without an answer is sent once more, unless it presses a button. */
  request(command, { again = !command.startsWith('press') } = {}) {
    const seq = this.seq = (this.seq + 1) % 65536, line = `${PREFIX}${seq} ${command}`;
    return new Promise((done, fail) => {
      const r = { items: [], done, fail, tries: 0 };
      const go = async () => { r.items = []; try { await this.link.write('\n' + line); } catch (e) { this.open.delete(seq); fail(e); return; }
        r.timer = setTimeout(() => { if (again && ++r.tries < 2) go(); else { this.open.delete(seq); fail(new Error('no answer')); } }, this.wait); };
      this.open.set(seq, r); go();
    });
  }
  async hello() { return (await this.request('hello')).last; }
  /** Every setting, button and sensor, with a select's options gathered into it. */
  async list() {
    const { items } = await this.request('list'), things = [], byId = new Map();
    for (const o of items) {
      if ('from' in o && Array.isArray(o.options)) { const t = byId.get(o.id); if (t) { t.choices ??= []; t.choices.splice(o.from, o.options.length, ...o.options); } continue; }
      const t = { ...o }; things.push(t); byId.set(t.id, t);
    }
    return things.sort((a, b) => (a.i ?? 0) - (b.i ?? 0));
  }
  async get(id) { const { items } = await this.request(`get ${id}`); const t = items.find(o => !('from' in o)); for (const o of items) if ('from' in o) { t.choices ??= []; t.choices.splice(o.from, o.options.length, ...o.options); } return t; }
  async set(id, value) { return (await this.request(`set ${id} ${value}`)).last; }
  async press(id) { return (await this.request(`press ${id}`)).last; }
}
