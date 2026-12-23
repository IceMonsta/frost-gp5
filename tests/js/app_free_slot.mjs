// Adding one model or cabinet on its own: the MODEL/CAB number offered by default is the first free one,
// never the one just written, and the page says plainly when writing replaces a stored file.
// app.js is loaded for real on a stub DOM (?demo) whose store holds a few models and cabinets.
// Host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { suggestedSlot } from '../../web/model_library.js';

// ---------- the pure rule ----------
assert.equal(suggestedSlot({}, 64, 1), 1, 'empty pedal: MODEL 01');
assert.equal(suggestedSlot({ 1: {}, 2: {}, 4: {} }, 64, 1), 3, 'first gap');
assert.equal(suggestedSlot({ 0: {}, 1: {} }, 42, 0), 2, 'cabinets count from 0');
assert.equal(suggestedSlot({ 1: {}, 2: {} }, 64, 1, 2), 2, 'a number the user picked stays, even over a stored one');
assert.equal(suggestedSlot({ 1: {} }, 64, 1, 0), 2, 'a pick outside the range is ignored');
assert.equal(suggestedSlot({ 1: {} }, 64, 1, 64), 2);
const full = Object.fromEntries([...Array(42).keys()].map(i => [i, { label: 'C' + i }]));
assert.equal(suggestedSlot(full, 42, 0), 0, 'every number taken: the first one (replaces)');

// ---------- minimal DOM ----------
const any = (() => {
  const f = function () { return any; };
  return new Proxy(f, {
    get(_, k) { if (k === Symbol.toPrimitive) return () => ''; if (k === Symbol.iterator) return function* () {}; if (k === 'then') return undefined; if (k === 'length') return 0; return any; },
    set() { return true; }, apply() { return any; }, construct() { return any; },
  });
})();
class Select {   // just enough of <select>: options, value, textContent = '' clears it
  constructor(id) { this.id = id; this.options = []; this._v = ''; this.hidden = false; this.disabled = false; this.dataset = {}; this.onchange = null; }
  set textContent(t) { if (t === '') { this.options = []; this._v = ''; } }
  get textContent() { return ''; }
  add(o) { this.options.push(o); if (this.options.length === 1) this._v = o.value; }
  get value() { return this._v; }
  set value(v) { if (this.options.some(o => o.value === String(v))) this._v = String(v); }
  querySelector(sel) { const m = sel.match(/value="([^"]*)"/); return m ? this.options.find(o => o.value === m[1]) ?? null : any; }
  addEventListener() {} setAttribute() {} removeAttribute() {} getAttribute() { return null; }
  get classList() { return { add() {}, remove() {}, toggle() {}, contains: () => false }; }
}
const reg = new Map();
const mk = id => {
  const o = { id, hidden: false, disabled: false, textContent: '', className: '', value: '', dataset: {}, style: any, inert: false, open: false, onclick: null,
    classList: { add() {}, remove() {}, toggle() {}, contains: () => false }, attrs: {},
    setAttribute(k, v) { o.attrs[k] = v; }, removeAttribute(k) { delete o.attrs[k]; }, getAttribute: k => o.attrs[k] ?? null };
  return new Proxy(o, { get: (t, k) => (k in t ? t[k] : any), set: (t, k, v) => (t[k] = v, true) });
};
let asked = [];
const byId = id => {
  if (!reg.has(id)) {
    const e = /-slot$/.test(id) ? new Select(id) : mk(id);
    if (id === 'partial-banner' || /-slot-note$/.test(id)) e.hidden = true;
    if (id === 'confirm') e.close = () => { e.open = false; };
    if (id === 'confirm') e.showModal = () => {
      e.open = true; asked.push({ text: byId('confirm-text').textContent, ok: byId('confirm-ok').textContent });
      queueMicrotask(() => reg.get('confirm-ok').onclick({ preventDefault() {} }));
    };
    reg.set(id, e);
  }
  return reg.get(id);
};
const kept = new Map();
Object.assign(globalThis, {
  document: { getElementById: byId, createElement: () => mk(''), querySelector: () => any, querySelectorAll: () => [], addEventListener() {}, body: any, documentElement: any, activeElement: null },
  location: { search: '?demo', hash: '' }, addEventListener() {}, removeEventListener() {}, dispatchEvent() {}, scrollTo() {}, matchMedia: () => any,
  Option: function (text, value) { this.text = text; this.value = String(value); this.dataset = {}; },
  localStorage: { getItem: k => kept.get(k) ?? null, setItem: (k, v) => kept.set(k, String(v)), removeItem: k => kept.delete(k) },
  fetch: async () => ({ json: async () => JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url))) }),
  HTMLInputElement: function () {}, MutationObserver: class { observe() {} },
});
HTMLInputElement.prototype.setCustomValidity = function () {};
globalThis.sessionStorage = globalThis.localStorage;

// ---------- a store with MODEL 01, 02 and CAB 01, 02 already used ----------
const { DemoStore } = await import('../../web/demo_store.js?v=1.19.0');
const models = { 1: { label: 'PLEXI' }, 2: { label: 'JCM' } }, cabs = { 0: { label: 'V30' }, 1: { label: 'GREEN' } }, written = [];
Object.assign(DemoStore.prototype, {
  amps: async () => ({ models: { ...models }, used: Object.keys(models).length }),
  irs: async () => ({ ...cabs }),
  irPut: async (i, rec) => { written.push(i); cabs[i] = { label: new TextDecoder().decode(rec.subarray(0, 16)).replace(/\0.*$/s, '') }; },
});
const { LiveView } = await import('../../web/live.js?v=1.19.0');
LiveView.prototype.poll = function () {};
await import('../../web/app.js?v=1.19.0');
setTimeout(() => { console.log('WATCHDOG'); process.exit(2); }, 60000).unref();
const sleep = ms => new Promise(r => setTimeout(r, ms));
async function until(ok, what) { for (let n = 0; n < 400; n++) { if (ok()) return; await sleep(20); } throw new Error('timed out: ' + what); }
const amp = byId('amp-slot'), cab = byId('cab-slot'), cabNote = byId('cab-slot-note'), ampNote = byId('amp-slot-note');
const label = (sel, v = sel.value) => sel.options.find(o => o.value === v)?.text;

// The demo boots and reads the lists: no stored model or cabinet is offered.
await until(() => byId('status').dataset.kind === 'demo' && amp.options.length === 63 && /PLEXI/.test(label(amp, '1') || ''), 'demo boot with the lists read');
assert.equal(amp.value, '3', 'MODEL 03: the first free one, not MODEL 01 (PLEXI)');
assert.equal(cab.value, '2', 'CAB 03: the first free one');
assert.equal(ampNote.hidden, true); assert.equal(cabNote.hidden, true);

// Picking an occupied number on purpose: the page says it replaces.
amp.value = '1'; amp.onchange();
assert.equal(ampNote.hidden, false);
assert.match(ampNote.textContent, /MODEL 01 holds "PLEXI": writing replaces it/);

// ---------- one cabinet .wav at a time ----------
function wav(seed) {   // 64 samples of 16-bit mono at 44.1 kHz, a short decaying impulse
  const n = 64, b = new Uint8Array(44 + 2 * n), d = new DataView(b.buffer), s = (o, t) => [...t].forEach((c, k) => (b[o + k] = c.charCodeAt(0)));
  s(0, 'RIFF'); d.setUint32(4, 36 + 2 * n, true); s(8, 'WAVE'); s(12, 'fmt '); d.setUint32(16, 16, true);
  d.setUint16(20, 1, true); d.setUint16(22, 1, true); d.setUint32(24, 44100, true); d.setUint32(28, 88200, true); d.setUint16(32, 2, true); d.setUint16(34, 16, true);
  s(36, 'data'); d.setUint32(40, 2 * n, true);
  for (let i = 0; i < n; i++) d.setInt16(44 + 2 * i, Math.round(20000 * Math.exp(-i / (4 + seed)) * (i % 2 ? -1 : 1)), true);
  return b;
}
const file = (name, bytes) => ({ name, arrayBuffer: async () => bytes.buffer.slice(0) });
async function addCab(name, seed) {
  byId('cab-file').onchange({ target: { files: [file(name, wav(seed))], value: name } });
  await until(() => byId('cab-dropname').textContent === name && /Ready to write/.test(byId('cab-info').textContent), 'cabinet ready');
}
async function writeCab() {
  const before = written.length; asked = [];
  byId('cab-write').onclick();
  await until(() => written.length > before && /Written as CAB/.test(byId('cab-info').textContent) && byId('status').dataset.kind === 'demo', 'cabinet written and the lists read again');
  await sleep(50);
}

await addCab('first.wav', 1);
assert.equal(cab.value, '2', 'the new file is offered CAB 03');
await writeCab();
assert.deepEqual(written, [2]);
assert.equal(asked.at(-1).ok, 'Write', 'a free number is a plain write');
assert.equal(cab.value, '3', 'after writing CAB 03 the form offers CAB 04, not CAB 03 again');
assert.match(label(cab, '2'), /replaces FIRST/);

await addCab('second.wav', 2);
assert.equal(cab.value, '3', 'the second single upload goes to CAB 04');
await writeCab();
assert.deepEqual(written, [2, 3], 'the second cabinet did not replace the first');

// A number picked for one file does not carry over to the next file.
await addCab('third.wav', 3);
cab.value = '0'; cab.onchange();
assert.match(cabNote.textContent, /CAB 01 holds "V30": writing replaces it/);
await addCab('fourth.wav', 4);
assert.equal(cab.value, '4', 'a new file is offered the first free number again');
assert.equal(cabNote.hidden, true);

// Replacing on purpose still works, and the confirmation says so. Meanwhile every other CAB number fills up
// (as from another page): after the write the first one is offered and the page warns that writing replaces it.
for (let i = 4; i < 42; i++) cabs[i] = { label: 'FULL' + i };
cab.value = '0'; cab.onchange();
await writeCab();
assert.deepEqual(written, [2, 3, 0]);
assert.equal(asked.at(-1).ok, 'Replace');
assert.match(asked.at(-1).text, /replacing "V30"/);
assert.ok(cab.options.every(o => /replaces/.test(o.text)), 'every CAB number is taken');
assert.equal(cab.value, '0');
assert.equal(cabNote.hidden, false);
assert.match(cabNote.textContent, /Every CAB number is taken: writing replaces "FOURTH" in CAB 01/);

console.log('Single model/cabinet uploads default to the first free number; replacing is explicit and warned (host only).');
process.exit(0);
