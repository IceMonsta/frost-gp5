// Demo mode (index.html?demo): an in-memory stand-in for store.js's Store, so the preset header, the
// preset list, Save and Compare can be tried without a pedal. Presets are real nine-slot (version 3) records
// (the layout store.js describes), kept in this page's memory only: nothing here reaches a pedal
// or any storage, and a reload starts again from the seed below.
import { crc32 } from './pedal.js?v=1.18.19';
import { PRESETS, checkPreset, isNativePreset, nativeNam, presetName, renamePreset, recordSlots, recordStride } from './store.js?v=1.18.19';

const EMPTY = 255, IR = 3, SLOTS = 9;   // the demo is a nine-slot pedal (sim.js): blocks 7 to 9 start empty
const b64enc = b => { let s = ''; for (const x of b) s += String.fromCharCode(x); return btoa(s); };

/**
 * A preset record from a chain of N blocks (6, or 7 to 9): chain = { types[N], enabled[N], values[N][], order[N]
 * (order[position] = slot), cabs[N] (CAB number per IR block, 0 = built in) }. Block i sits at 32 + 44 * i (type,
 * enabled, -, count, float32 parameters), the order at 21... Six blocks make a version-1 record (264 bytes, the first
 * two IR blocks' cabinets at 248 / 250); more make a version-3 record (40 + 44N bytes, N at 3, cabinets at 32 + 44N).
 * chain.native: version 4, as the 48 kHz firmware saves it (store.js isNativePreset).
 */
export function buildPresetRecord(name, chain) {
  const native = !!chain.native, n = chain.types.length, v2 = n > 6, stride = v2 ? 44 : 36, size = v2 ? 40 + stride * n : 264, refs = v2 ? 32 + stride * n : 248;
  const r = new Uint8Array(size), dv = new DataView(r.buffer);
  r[0] = 0x46; r[1] = 0x50; r[2] = native ? 4 : v2 ? 3 : 1; r[3] = v2 ? n : 0;
  r.set(new TextEncoder().encode(String(name).replace(/[^\x20-\x7e]/g, '?')).subarray(0, 16), 4);
  r[20] = n;
  for (let k = 0; k < n; k++) r[21 + k] = chain.order[k];
  dv.setUint16(refs, 0xffff, true); dv.setUint16(refs + 2, 0xffff, true);
  let ir = native && chain.types.includes(33) ? 1 : 0;   // with a native NAM the first reference is its own cab
  if (ir) dv.setUint16(refs, 0, true);
  for (let i = 0; i < n; i++) {
    const o = 32 + stride * i, v = (chain.values[i] || []).slice(0, (stride - 4) / 4);
    r[o] = chain.types[i]; r[o + 1] = chain.enabled[i] ? 1 : 0; r[o + 3] = v.length;
    v.forEach((x, k) => dv.setFloat32(o + 4 + 4 * k, x, true));
    if (native && chain.types[i] === 33) dv.setUint16(refs, chain.cabs?.[i] ?? 0, true);
    if (chain.types[i] === IR && ir < 2) { const cab = chain.cabs?.[i] || 0; dv.setUint16(refs + 2 * ir++, cab ? cab - 1 : 0xffff, true); }
  }
  dv.setUint32(size - 4, crc32(r.subarray(0, size - 4)), true);
  return r;
}
/** The chain a record holds (the inverse of buildPresetRecord): arrays of recordSlots(rec) blocks. Values are rounded
 * to integers (the demo writes human values); { floats: true } keeps the stored float32 (a pedal's DSP units). */
export function readPresetRecord(rec, { floats = false } = {}) {
  checkPreset(rec);
  const n = recordSlots(rec), stride = recordStride(rec), refs = n > 6 ? 32 + stride * n : 248, irSlots = n > 6 ? 42 : 63;
  const dv = new DataView(rec.buffer, rec.byteOffset, rec.length), native = isNativePreset(rec), out = { name: presetName(rec), native, types: [], enabled: [], values: [], order: [], cabs: [] };
  for (let k = 0; k < n; k++) out.order.push(rec[21 + k]);
  let ir = native && nativeNam(rec) ? 1 : 0;
  for (let i = 0; i < n; i++) {
    const o = 32 + stride * i, c = Math.min((stride - 4) / 4, rec[o + 3]);
    out.types.push(rec[o]); out.enabled.push(rec[o + 1] ? 1 : 0);
    const values = Array.from({ length: c }, (_, k) => dv.getFloat32(o + 4 + 4 * k, true));
    out.values.push(floats ? values : values.map(Math.round));
    let cab = 0;
    if (rec[o] === IR && ir < 2) { const ref = dv.getUint16(refs + 2 * ir++, true); cab = ref < irSlots ? ref + 1 : 0; }
    if (native && rec[o] === 33) cab = dv.getUint16(refs, true);   // the NAM block's own: 0 none, 1 built in
    out.cabs.push(cab);
  }
  return out;
}

// Eight illustrative sounds: [name, six blocks of [effect type, on, {PARAMETER NAME: value}] (255 = empty slot)].
const SEED = [
  ['CLEAN SPARKLE', [[29, 1, {}], [0, 0, {}], [45, 1, { GAIN: 32, TREBLE: 62, BRIGHT: 60 }], [3, 1, {}], [22, 1, { DEPTH: 40 }], [19, 1, { MIX: 22, MODE: 2 }]]],
  ['EDGE OF BREAKUP', [[1, 1, { THRESH: 30 }], [11, 1, { GAIN: 28, OUTPUT: 55 }], [46, 1, { GAIN: 48, MID: 58, MASTER: 56 }], [3, 1, {}], [5, 1, { REPEAT: 28, MIX: 22 }], [8, 1, { DECAY: 62, MIX: 18 }]]],
  ['BRIT CRUNCH', [[1, 1, { THRESH: 34 }], [12, 0, {}], [49, 1, { GAIN: 62, MID: 64, PRESENCE: 58 }], [3, 1, { VOL: 82 }], [17, 1, { 'E.LEVEL': 30, 'F.BACK': 26 }], [20, 1, { MIX: 16 }]]],
  ['BLUES DRIVE', [[29, 1, { SENS: 58 }], [10, 1, { GAIN: 46, LEVEL: 58 }], [47, 1, { GAIN: 40, TREBLE: 55, MASTER: 62 }], [3, 1, {}], [42, 1, { MIX: 24, WOW: 30 }], [20, 1, { DWELL: 46, MIX: 22 }]]],
  ['HIGH GAIN LEAD', [[32, 1, { THRESH: 55 }], [9, 1, { DRIVE: 38, LEVEL: 60 }], [51, 1, { GAIN: 74, MID: 46, PRESENCE: 62 }], [3, 1, { VOL: 78 }], [60, 1, { 'E.LEVEL': 28, 'F.BACK': 32 }], [19, 1, { MIX: 26, TIME: 52, MODE: 1 }]]],
  ['AMBIENT PAD', [[29, 1, {}], [25, 1, { INTENS: 48 }], [45, 1, { GAIN: 28, MASTER: 66 }], [3, 1, {}], [42, 1, { REPEAT: 55, MIX: 42, AGE: 55 }], [19, 1, { MIX: 48, TIME: 70, MODE: 4, TAIL: 1 }]]],
  ['NAM CAPTURE', [[1, 1, {}], [13, 1, { DRIVE: 40 }], [33, 1, {}], [3, 1, {}], [5, 0, {}], [8, 1, { MIX: 20 }]]],
  ['ACOUSTIC SHEEN', [[44, 1, { BODY: 56, MODE: 1 }], [2, 1, { TREBLE: 58 }], [29, 1, {}], [EMPTY, 0, {}], [22, 1, { DEPTH: 28 }], [19, 1, { MIX: 20, MODE: 0 }]]],
];

export class DemoStore {
  /** catalog: effects.json (live.js loadCatalog), for the parameters' starting values. */
  constructor(catalog) {
    this.demo = true; this.slots = SLOTS; this.irSlots = 42;
    this.records = new Map();
    SEED.forEach(([name, blocks], i) => {
      const full = [...blocks, ...Array(SLOTS - blocks.length).fill([EMPTY, 0, {}])];
      const values = full.map(([t, , set]) => (catalog.effects[t]?.params || []).map(p => set[p.name] ?? p.initial));
      this.records.set(i, buildPresetRecord(name, { types: full.map(b => b[0]), enabled: full.map(b => b[1]), values, order: [...Array(SLOTS).keys()], cabs: Array(SLOTS).fill(0) }));
    });
  }
  // Synchronous access for the simulated pedal (sim.js).
  has(i) { return this.records.has(i); }
  record(i) { const r = this.records.get(i); return r ? Uint8Array.from(r) : null; }
  put(i, rec) { if (rec) { checkPreset(rec); if (!(i >= 0 && i < PRESETS)) throw new Error('preset must be 1..60'); this.records.set(i, Uint8Array.from(rec)); } else this.records.delete(i); }
  // The Store methods app.js uses.
  async presets() { const out = {}; for (const [i, r] of this.records) out[i] = { name: presetName(r) }; return out; }
  async presetGet(i) { return this.record(i); }
  async presetPut(i, rec) { this.put(i, rec); }
  async presetRename(i, name) { const r = this.record(i); if (!r) throw new Error('empty preset'); this.put(i, renamePreset(r, name)); }
  async presetDelete(i) { this.put(i, null); }
  async presetReorder(order) {
    if (!Array.isArray(order) || order.length !== PRESETS || new Set(order).size !== PRESETS) throw new Error('invalid preset order');
    const recs = order.map(o => this.record(o));
    recs.forEach((r, i) => this.put(i, r));
  }
  async presetSwap(a, b) {
    if (a === b) return;
    if (!(a >= 0 && a < PRESETS && b >= 0 && b < PRESETS)) throw new Error('preset must be 1..60');
    const ra = this.record(a), rb = this.record(b);
    this.put(a, rb); this.put(b, ra);
  }
  async presetFile(i) {
    const rec = this.record(i); if (!rec) throw new Error('the preset could not be read');
    return { format: 'frost-preset', version: 1, number: i + 1, name: presetName(rec), record: b64enc(rec), models: [], cabs: [] };
  }
  async presetImport(i, file) { this.put(i, file.record); }
  // The demo has no AMP models, cabinets, settings or backups.
  async amps() { return { models: {}, used: 0 }; }
  async irs() { return {}; }
  async migrate() { return 0; }
  async readGroup() { return null; }
  async ampGet() { return null; }
  async irGet() { return null; }
  async backup() { throw new Error('The demo cannot make a backup.'); }
  async restore() { throw new Error('The demo cannot restore a backup.'); }
}
