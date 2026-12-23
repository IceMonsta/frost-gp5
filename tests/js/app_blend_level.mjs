// The cabinet blend and auto-level as the page uses them: two .wav IRs chosen in "Blend two IRs" fill the cabinet
// import (name, info, suggested VOL), the controls re-blend it, auto-align sets the delay, and an AMP model is
// downloaded leveled while auto-level is on and byte for byte as dropped when it is off.
// app.js is loaded for real on a stub DOM (?demo). Host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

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

// The form's starting values, as index.html sets them.
for (const [id, v] of Object.entries({ 'blend-mix': '50', 'blend-delay': '0', 'blend-hp': '0', 'blend-lp': '0' })) byId(id).value = v;
for (const [id, v] of Object.entries({ 'blend-invert': false, 'cab-autolevel': true, 'amp-autolevel': true })) byId(id).checked = v;
const saved = [];
globalThis.URL.createObjectURL = blob => { saved.push(blob); return 'blob:' + saved.length; };
globalThis.URL.revokeObjectURL = () => {};

const { DemoStore } = await import('../../web/demo_store.js?v=1.19.0');
Object.assign(DemoStore.prototype, { amps: async () => ({ models: {}, used: 0 }), irs: async () => ({}) });
const { LiveView } = await import('../../web/live.js?v=1.19.0');
LiveView.prototype.poll = function () {};
await import('../../web/app.js?v=1.19.0');
setTimeout(() => { console.log('WATCHDOG'); process.exit(2); }, 60000).unref();
const sleep = ms => new Promise(r => setTimeout(r, ms));
async function until(ok, what) { for (let n = 0; n < 400; n++) { if (ok()) return; await sleep(20); } throw new Error('timed out: ' + what); }
await until(() => byId('status').dataset.kind === 'demo', 'demo boot');

function wav(n, f, later = 0, sign = 1) {   // 16-bit mono at 48 kHz: a decaying tone starting `later` samples in
  const b = new Uint8Array(44 + 2 * n), d = new DataView(b.buffer), s = (o, t) => [...t].forEach((c, k) => (b[o + k] = c.charCodeAt(0)));
  s(0, 'RIFF'); d.setUint32(4, 36 + 2 * n, true); s(8, 'WAVE'); s(12, 'fmt '); d.setUint32(16, 16, true);
  d.setUint16(20, 1, true); d.setUint16(22, 1, true); d.setUint32(24, 48000, true); d.setUint32(28, 96000, true); d.setUint16(32, 2, true); d.setUint16(34, 16, true);
  s(36, 'data'); d.setUint32(40, 2 * n, true);
  for (let i = later; i < n; i++) d.setInt16(44 + 2 * i, Math.round(sign * 20000 * Math.exp(-(i - later) / 60) * Math.sin((i - later) * f)), true);
  return b;
}
const file = (name, bytes) => ({ name, arrayBuffer: async () => bytes.buffer.slice(0) });

// ---------- blend two IRs ----------
byId('blend-a-file').onchange({ target: { files: [file('v30.wav', wav(2000, 0.3))], value: 'v30.wav' } });
await until(() => /v30\.wav · 48000 Hz/.test(byId('blend-a-name').textContent), 'IR A read');
assert.equal(byId('blend-state').textContent, 'Choose two .wav IRs to blend.');
byId('blend-b-file').onchange({ target: { files: [file('greenback.wav', wav(2000, 0.12))], value: 'greenback.wav' } });
await until(() => /Ready to write/.test(byId('cab-info').textContent), 'the blend fills the cabinet import');
assert.equal(byId('cab-dropname').textContent, 'Blend of v30.wav and greenback.wav');
assert.equal(byId('cab-name').value, 'V30+GREENBA');
assert.match(byId('cab-info').textContent, /^44100 Hz → 44\.1 kHz, 512 taps\. Ready to write\.$/);
assert.equal(byId('blend-state').textContent, 'The blend is the cabinet above, ready to write.');
assert.equal(byId('blend-mix-out').textContent, '50% A · 50% B');
await until(() => byId('cab-level').hidden === false, 'auto-level note');
assert.match(byId('cab-level').textContent, /^Auto-level: this cabinet plays [+-]\d+\.\d dB from the common level\. Set the CAB block VOL to \d+ to match \(80 is the default\)\.$/);
const first = byId('cab-level').textContent;

// The mix control re-blends it (the name the page chose follows; one the user typed would stay).
byId('blend-mix').value = '100'; byId('blend-mix').oninput();
await until(() => byId('blend-mix-out').textContent === '0% A · 100% B' && byId('cab-level').textContent !== first, 're-blended at 100% B');
byId('cab-name').value = 'MY BLEND';
byId('blend-mix').value = '30'; byId('blend-mix').oninput();
await until(() => byId('blend-mix-out').textContent === '70% A · 30% B', 're-blended at 30% B');
await sleep(200);
assert.equal(byId('cab-name').value, 'MY BLEND', 'a name the user typed is kept');

// Auto-align: B is A played 9 samples later (at 48 kHz) and upside down. Both files are trimmed to their onset when
// read, so the late start is already gone; auto-align finds the flipped polarity and what is left (at most a sample).
byId('blend-b-file').onchange({ target: { files: [file('late.wav', wav(2000, 0.3, 9, -1))], value: 'late.wav' } });
await until(() => /late\.wav/.test(byId('blend-b-name').textContent), 'IR B replaced');
await byId('blend-align').onclick();
assert.equal(byId('blend-invert').checked, true, 'the flipped polarity is found');
const delay = Number(byId('blend-delay').value);
assert.ok(Math.abs(delay) <= 1000 / 44100 + 1e-3, `left over after the onset trim: ${delay} ms`);
// Nudging moves the delay by one sample at 44.1 kHz.
byId('blend-plus').onclick();
assert.ok(Math.abs(Number(byId('blend-delay').value) - delay - 1000 / 44100) < 2e-3);

// Auto-level off: no VOL note.
byId('cab-autolevel').checked = false; byId('cab-autolevel').onchange();
await sleep(100);
assert.equal(byId('cab-level').hidden, true);

// ---------- AMP auto-level on download ----------
const { packRecord } = await import('../../web/converter/record.js');
const { parseFcm, FCM_TARGET_DB, fcmLoudness } = await import('../../web/level_match.js?v=1.19.0');
const aa = Array.from({ length: 20 }, (_, i) => (i === 9 ? 1 : 0));
const rec = packRecord('HOT AMP', { pre: [[1, 0, 0, 1, 0, 0]], mid: [[1, 0.2, 0, 1, -0.5, 0.1]], post: [[0.05, 0.05, 0, 1, -0.8, 0]], g: 3,
  A: [[0.8, 0.7], [0.9, 0.9]], K: [[2, 2], [1.5, 1.5]], ea: 0.001, ek: [0.1, 0.1], aa });
byId('amp-file').onchange({ target: { files: [file('hot.fcm', rec)], value: 'hot.fcm' } });
await sleep(200);
await byId('amp-queue-download').onclick();
await until(() => saved.length === 1, 'downloaded');
const leveled = new Uint8Array(await saved[0].arrayBuffer());
assert.notDeepEqual(Array.from(leveled), Array.from(rec), 'auto-level on: the download is leveled');
assert.ok(Math.abs(fcmLoudness(parseFcm(leveled).model) - FCM_TARGET_DB) < 0.01);
assert.match(byId('amp-level').textContent, /^Auto-level: [+-]\d+\.\d dB, so this model plays at the common level\.$/);
byId('amp-autolevel').checked = false;
await byId('amp-queue-download').onclick();
await until(() => saved.length === 2, 'downloaded again');
assert.deepEqual(Array.from(new Uint8Array(await saved[1].arrayBuffer())), Array.from(rec), 'auto-level off: the file as dropped');
assert.equal(byId('amp-level').hidden, true);

console.log('Blend two IRs fills the cabinet import; auto-level suggests a VOL and levels AMP downloads (host only).');
process.exit(0);
