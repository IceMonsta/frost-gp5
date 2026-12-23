// Stage 2 storage (docs/STORAGE_V1.md): one-sector GROUP files in the pedal's
// controller flash area A, rewritten copy-on-write exactly like the firmware
// (firmware/controller/preset_store.h): new copy into a free sector, data,
// read back, header last, then EVERY older copy erased.
//   AMP models: firmware FFCM, amp-0..amp-6, 10 x 400-byte records (MODEL 0..63)
//   presets:    firmware FPST, six-slot pedals (storage 2): pst-0..pst-3, 15 x 264-byte records (1..60);
//               nine-slot pedals: storage 3 psn-* (8 parameters), storage 4 psx-* (10); 42 IR slots
// Legacy single amp-NN files (Frost 31s/31t3) are migrated into the groups.
//   storage 5, the experimental 48 kHz firmware with native NAM: the files of storage 4, presets saved there as record
//   version 4, and NAM captures in a store of their own (native/files.js). It has no use for the amp-* files.
import { FILES, crc32, fileHeader, parseHeader, recordLabel, checkRecord } from './pedal.js?v=1.18.19';
import { CaptureFiles, CAPTURES, KINDS, cleanName } from './native/files.js?v=1.18.19';

export const GROUPS = {
  amp: { firm: 0x4d434646, prefix: 'amp-', files: 7, slots: 10, size: 400 },
  ir: { firm: 0x42524946, prefix: 'ir-', files: 21, slots: 3, size: 1048, digits: 2 },
  pst: { firm: 0x54535046, prefix: 'pst-', files: 4, slots: 15, size: 264 },
  glb: { firm: 0x424c4746, prefix: 'glb-', files: 1, slots: 1, size: 4032 },
};
export const PRESETS = 60;
export const NATIVE_STORAGE = 6;   // 5: test builds, which kept other cabs next to 30 captures
/** The pedal's file layout for its storage version (who().storage): 2 = six-slot presets and
 * 63 IR slots, 3 = nine-slot presets (psn-0..psn-5) and 42 IR slots (ir-00..ir-13). */
export function storageLayout(storage) {
  const nine = storage >= 3;
  return {
    storage, native: storage === NATIVE_STORAGE, slots: nine ? 9 : 6, irSlots: nine ? 42 : 63,
    groups: { ...GROUPS, ir: { ...GROUPS.ir, files: nine ? 14 : 21 },
      pst: storage >= 4 ? { firm: GROUPS.pst.firm, prefix: 'psx-', files: 7, slots: 9, size: 436 } : nine ? { firm: GROUPS.pst.firm, prefix: 'psn-', files: 6, slots: 11, size: 364 } : GROUPS.pst },
  };
}
const u32 = (b, o) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;
const slotOk = (b, size) => b.length === size && crc32(b.subarray(0, size - 4)) === u32(b, size - 4);
export function assetName(name) {
  const text = name.trim();
  if (!text) throw new Error('Enter a name.');
  if (text.length > 15) throw new Error('Use up to 15 characters.');
  if (/[^\x20-\x7e]/.test(text)) throw new Error('Use letters, numbers and standard punctuation.');
  return text;
}
// Preset records (firmware/controller/preset_store.h). Version 1: six slots, 264 bytes, CTL mask
// at 27, IR refs at 248. Version 2: N (7..9) slots, 40+36N bytes, CTL mask u16 at 30, IR refs at 32+36N.
export const recordStride = r => r[2] >= 3 ? 44 : 36;
export const recordSlots = r => r[2] >= 2 ? r[3] : 6;
const recordSize = r => r[2] >= 2 ? 40 + recordStride(r) * r[3] : 264;
const recordRefs = r => r[2] >= 2 ? 32 + recordStride(r) * r[3] : 248;
const recordIrSlots = r => r[2] >= 2 ? 42 : 63;
const recordCtl = r => r[2] >= 2 ? r[30] | r[31] << 8 : r[27];
const sealPreset = r => { new DataView(r.buffer, r.byteOffset, r.length).setUint32(r.length - 4, crc32(r.subarray(0, r.length - 4)), true); return r; };
const isPreset = r => r[0] === 0x46 && r[1] === 0x50 && (r[2] === 1 || ((r[2] >= 2 && r[2] <= 4) && r[3] > 6 && r[3] <= 9)) &&
  r.length === recordSize(r) && slotOk(r, r.length);
/** Saved by the 48 kHz firmware (record version 4): version 3 whose type 33 block is a native NAM, its MODEL a stored
 *  capture (0 = none). With a NAM the first reference is a cab of its own (0 none, 1 built in; only presets
 *  of before the separate IR block have one) and the second the IR block's. */
export const isNativePreset = r => r[2] === 4;
export function presetName(rec) { let e = 4; while (e < 20 && rec[e]) e++; return new TextDecoder().decode(rec.subarray(4, e)); }
export function checkPreset(rec) { if (!(rec instanceof Uint8Array) || !isPreset(rec)) throw new Error('not a Frost preset'); }
export function renamePreset(rec, name) {
  checkPreset(rec);
  const r = Uint8Array.from(rec), n = new TextEncoder().encode(name.replace(/[^\x20-\x7e]/g, '?')).subarray(0, 16);
  r.fill(0, 4, 20); r.set(n, 4);
  return sealPreset(r);
}
/** `rec` as a record for a pedal with `slots` slots (6 or 9). Six-slot presets gain EMPTY slots
 * 7..9; a nine-slot preset fits a six-slot pedal only when blocks 7..9 are empty. Cabinet numbers
 * the target pedal does not have (43..63 on nine slots) become the built-in cabinet. native: for the 48 kHz firmware,
 * which reads the nine-slot records of regular Frost itself. */
export function convertPreset(rec, slots, parameters = 8, native = false) {
  checkPreset(rec);
  if (isNativePreset(rec)) {
    if (!native) throw new Error('This preset was saved by the 48 kHz firmware with native NAM. Regular Frost cannot play it.');
    return Uint8Array.from(rec);
  }
  const from = recordSlots(rec);
  const stride = parameters > 8 ? 44 : 36, srcStride = recordStride(rec);
  if (from === slots && stride === srcStride) return Uint8Array.from(rec);
  if (slots !== 6 && !(slots > 6 && slots <= 9)) throw new Error('unsupported slot count');
  const out = new Uint8Array(slots === 6 ? 264 : 40 + stride * slots), ir = slots > 6 ? 42 : 63;
  for (let s = slots; s < from; s++) if (rec[32 + srcStride * s] !== 255) throw new Error('This preset uses blocks 7 to 9; this pedal has six blocks.');
  out.set([0x46, 0x50, slots > 6 ? (parameters > 8 ? 3 : 2) : 1, slots > 6 ? slots : 0]); out.set(rec.subarray(4, 20), 4);
  out[20] = Math.min(rec[20], slots);
  const order = [...rec.subarray(21, 21 + from)].filter(s => s < slots);
  for (let s = from; s < slots; s++) order.push(s);
  out.set(order.slice(0, slots), 21);
  for (let s = 0; s < slots; s++) {
    const dst = 32 + stride * s, src = 32 + srcStride * s;
    if (s < from) {
      if (rec[src + 3] > (stride - 4) / 4) throw new Error('This preset needs ten parameters; update the pedal firmware.');
      out.set(rec.subarray(src, src + Math.min(stride, srcStride)), dst);
    } else out[dst] = 255;
  }
  const dv = new DataView(rec.buffer, rec.byteOffset, rec.length), ov = new DataView(out.buffer), refs = slots > 6 ? 32 + stride * slots : 248;
  for (let b = 0; b < 2; b++) { const ref = dv.getUint16(recordRefs(rec) + 2 * b, true); ov.setUint16(refs + 2 * b, ref < ir ? ref : 0xffff, true); }
  const ctl = recordCtl(rec) & ((1 << slots) - 1);
  if (slots > 6) { out[30] = ctl & 255; out[31] = ctl >> 8; } else out[27] = ctl & 63;
  return sealPreset(out);
}
const b64enc = b => { let s = ''; for (const x of b) s += String.fromCharCode(x); return btoa(s); };
const b64dec = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));

// ---- preset files with their AMP models and cabinets ----
// Record layout (firmware/controller/preset_store.h): block i at 32+36*i =
// type, enabled, -, parameter count, float32 parameters. A NAM block (type 33)
// keeps MODEL (1..63; 0 = built in) as parameter 0. The first two IR blocks
// (type 3, in block order) keep their cabinet at 248/250 as a uint16 storage
// index (CAB 1..63 = 0..62; 0xffff = built in).
export const NAM_TYPE = 33, IR_TYPE = 3;
/** Whether a version 4 record has a NAM block: its IR block's cab is then the second reference. */
export const nativeNam = r => Array.from({ length: recordSlots(r) }, (_, i) => r[32 + recordStride(r) * i]).includes(NAM_TYPE);
function presetRefs(rec, visit) {
  const dv = new DataView(rec.buffer, rec.byteOffset, rec.length), irSlots = recordIrSlots(rec); let b = 0;
  for (let i = 0; i < recordSlots(rec); i++) {
    const o = 32 + recordStride(rec) * i, type = rec[o];
    if (type === NAM_TYPE && isNativePreset(rec)) {
      const v = Math.round(dv.getFloat32(o + 4, true)), n = v >= 1 && v <= CAPTURES ? v : 0;
      visit('capture', n, m => dv.setFloat32(o + 4, m, true));
    } else if (type === IR_TYPE && isNativePreset(rec)) {
      const at = recordRefs(rec) + (nativeNam(rec) ? 2 : 0), ref = dv.getUint16(at, true);
      visit('cab', ref < irSlots ? ref + 1 : 0, c => dv.setUint16(at, c ? c - 1 : 0xffff, true));
    } else if (type === NAM_TYPE) {
      const v = rec[o + 3] > 0 ? dv.getFloat32(o + 4, true) : 0, n = v >= 0.5 ? Math.min(63, Math.round(v)) : 0;
      visit('model', n, m => { if (rec[o + 3] > 0) dv.setFloat32(o + 4, m, true); });
    } else if (type === IR_TYPE && b < 2) {
      const at = recordRefs(rec) + 2 * b++, ref = dv.getUint16(at, true);
      visit('cab', ref < irSlots ? ref + 1 : 0, c => dv.setUint16(at, c ? c - 1 : 0xffff, true));
    }
  }
}
const LISTS = { model: 'models', cab: 'cabs', capture: 'captures' };
/** The user MODEL (1..63) and CAB (1..63) numbers a preset plays, and for the 48 kHz firmware its captures
 *  (1..55); built-in ones are left out. */
export function presetAssets(rec) {
  checkPreset(rec); const out = { models: [], cabs: [], captures: [] };
  presetRefs(rec, (kind, n) => { const l = out[LISTS[kind]]; if (n && !l.includes(n)) l.push(n); });
  return out;
}
/** A copy of `rec` with MODEL and CAB (and capture) numbers renumbered by the maps {old: new}. */
export function remapPreset(rec, models = {}, cabs = {}, captures = {}) {
  const maps = { model: models, cab: cabs, capture: captures };
  checkPreset(rec); const r = Uint8Array.from(rec);
  presetRefs(r, (kind, n, set) => { const m = maps[kind]; if (n && m[n] != null && m[n] !== n) set(m[n]); });
  return sealPreset(r);
}
/** Checksum (last 4 bytes) of a stored AMP (400 B) or cabinet (1048 B) record: identifies identical files. */
export const recordCrc = r => u32(r, r.length - 4);
/** Parse a .frostpreset file. Included AMP models / cabinets are kept only
 * when intact and actually used by the preset. */
export function parsePresetFile(text) {
  let j; try { j = JSON.parse(text); } catch { throw new Error('not a Frost preset file'); }
  if (j?.format !== 'frost-preset' || j.version !== 1 || typeof j.record !== 'string') throw new Error('not a Frost preset file');
  const record = b64dec(j.record); checkPreset(record);
  const used = presetAssets(record), take = (list, kind, size) => {
    const out = [];
    for (const a of Array.isArray(list) ? list : []) {
      const n = a?.number, wanted = kind === 'model' ? used.models : used.cabs;
      if (!Number.isInteger(n) || !wanted.includes(n) || out.some(x => x.number === n) || typeof a.record !== 'string') continue;
      let r; try { r = b64dec(a.record); } catch { continue; }
      if (!slotOk(r, size)) continue;
      out.push({ number: n, name: recordLabel(r), record: r });
    }
    return out;
  };
  const takeNative = (list, wanted, most) => {
    const out = [];
    for (const a of Array.isArray(list) ? list : []) {
      const n = a?.number;
      if (!Number.isInteger(n) || !wanted.includes(n) || out.some(x => x.number === n) || typeof a.data !== 'string') continue;
      let data; try { data = b64dec(a.data); } catch { continue; }
      if (!data.length || data.length % 4 || data.length > most || crc32(data) !== a.crc) continue;
      out.push({ number: n, name: cleanName(String(a.name ?? '')) || `${n}`, data, crc: a.crc });
    }
    return out;
  };
  return { record, name: presetName(record), native: isNativePreset(record), used, captures: takeNative(j.captures, used.captures, KINDS.nam.most), models: take(j.models, 'model', GROUPS.amp.size), cabs: take(j.cabs, 'cab', GROUPS.ir.size) };
}

export class Store {
  /** files: a PedalFiles (pedal.js); storage: who().storage (2 six-slot, 3 nine-slot, 6 the 48 kHz firmware). */
  constructor(files, storage = 2) { this.f = files; this.layout = storageLayout(storage); this.slots = this.layout.slots; this.irSlots = this.layout.irSlots; this.native = this.layout.native; this.library = this.native ? new CaptureFiles(files) : null; this.held = null; this.fileAccess = null; }
  group(kind) {
    const group = this.layout.groups[kind];
    if (!group) throw new Error(`Unknown storage group "${kind}". Reload the website with Ctrl+Shift+R to update its files.`);
    return group;
  }
  scan(onProgress) { return this.f.files(onProgress); }
  newest(files, firm, name) { let best = null; for (const h of files) if (h.firm === firm && h.name === name && (!best || h.seq > best.seq)) best = h; return best; }
  async readGroup(kind, g, files) {
    const G = this.group(kind), h = this.newest(files || await this.scan(), G.firm, G.prefix + String(g).padStart(G.digits || 1, '0')), bytes = G.slots * G.size;
    if (!h || (h.length !== bytes && !(kind === 'glb' && h.length === 64))) return null;
    const d = await this.f.read(FILES.BASE + h.sector * FILES.SECTOR + FILES.HEADER, h.length);
    if (crc32(d) !== h.crc) return null;
    if (d.length === bytes) return d;
    const padded = new Uint8Array(bytes); padded.set(d); return padded;
  }
  /** Write data as the new copy of kind/g; null or all-zero data removes the group file. */
  async writeGroup(kind, g, data, say = () => {}, expected) {
    const G = this.group(kind);
    if (kind === 'glb') {
      const r = await this.f.ask([0x7e, 0x1b]);
      if (!r || r.length !== 8 || r[2] !== 1 || r[3] !== 1) throw new Error('Setlists need Frost 31z6 or later. Update the firmware first.');
    }
    // Establish the controller SAVE guard before choosing its spare sector.
    await this.f.changed();
    const name = G.prefix + String(g).padStart(G.digits || 1, '0'), files = await this.scan();
    const others = files.filter(h => h.firm === G.firm && h.name === name);
    const current = this.newest(files, G.firm, name);
    if (expected !== undefined && (current?.seq ?? null) !== expected) throw new Error('This group changed on the pedal. Refresh and retry.');
    if (data && data.some(b => b)) {
      const covered = new Set(); for (const h of files) for (let s = h.sector; s < h.sector + h.sectors; s++) covered.add(s);
      const free = [...Array(FILES.SECTORS).keys()].find(s => !covered.has(s));
      if (free === undefined) throw new Error('Storage full: all 33 places are used.');
      const seq = Math.max(0, ...files.map(h => h.seq)) + 1, addr = FILES.BASE + free * FILES.SECTOR;
      say(`writing ${name}`);
      await this.f.erase(addr); await this.f.program(addr + FILES.HEADER, data);
      const back = await this.f.read(addr + FILES.HEADER, data.length);
      if (back.some((b, i) => b !== data[i])) throw new Error('read-back failed; the old copy is untouched');
      await this.f.program(addr, fileHeader(seq, G.firm, name, data).subarray(0, 60));
      if (!parseHeader(await this.f.read(addr, 64), free)) throw new Error('header read-back failed');
    }
    for (const h of others) await this.f.erase(FILES.BASE + h.sector * FILES.SECTOR);
    await this.f.changed();
  }
  async slot(kind, index, files) {
    const G = this.group(kind), d = await this.readGroup(kind, Math.floor(index / G.slots), files);
    if (!d) return null;
    const r = d.subarray((index % G.slots) * G.size, (index % G.slots + 1) * G.size);
    return slotOk(r, G.size) && (kind !== 'pst' || this.plays(r)) ? Uint8Array.from(r) : null;
  }
  async putSlot(kind, index, rec, say) {
    const G = this.group(kind), g = Math.floor(index / G.slots), o = (index % G.slots) * G.size;
    const files = await this.scan(), h = this.newest(files, G.firm, G.prefix + String(g).padStart(G.digits || 1, '0'));
    const d = Uint8Array.from((await this.readGroup(kind, g, files)) || new Uint8Array(G.slots * G.size));
    if (rec) d.set(rec, o); else d.fill(0, o, o + G.size);
    await this.writeGroup(kind, g, d, say, h?.seq ?? null);
  }
  /** Rename only name[16] and its CRC, preserving audio data and group neighbours. */
  async renameAsset(kind, index, name, expectedCrc) {
    if (kind !== 'amp' && kind !== 'ir') throw new Error('Only amp models and cabinets can be renamed here.');
    const label = assetName(name), G = this.group(kind);
    if (!Number.isInteger(index) || index < (kind === 'amp' ? 1 : 0) || index >= (kind === 'amp' ? 64 : this.irSlots)) throw new Error('Choose a stored user model or cabinet.');
    if (kind === 'amp') await this.migrate();
    const g = Math.floor(index / G.slots), offset = index % G.slots * G.size;
    const files = await this.scan(), h = this.newest(files, G.firm, G.prefix + String(g).padStart(G.digits || 1, '0'));
    const source = await this.readGroup(kind, g, files), rec = source?.subarray(offset, offset + G.size);
    if (!rec || !slotOk(rec, G.size)) throw new Error('That file is missing or damaged. Refresh the library.');
    if (expectedCrc != null && recordCrc(rec) !== expectedCrc) throw new Error('That file changed on the pedal. Refresh the library and retry.');
    if (recordLabel(rec) === label) return false;
    const data = Uint8Array.from(source), renamed = data.subarray(offset, offset + G.size);
    renamed.fill(0, 0, 16); renamed.set(new TextEncoder().encode(label));
    new DataView(data.buffer).setUint32(offset + G.size - 4, crc32(renamed.subarray(0, G.size - 4)), true);
    await this.writeGroup(kind, g, data, undefined, h?.seq ?? null);
    return true;
  }
  ampRename(i, name, expectedCrc) { return this.renameAsset('amp', i, name, expectedCrc); }
  irRename(i, name, expectedCrc) { return this.renameAsset('ir', i, name, expectedCrc); }
  // ---- captures of the 48 kHz firmware (native/files.js), kind 'nam', numbers from 1 ----
  /** { nam: { n: { label, crc } } }. Only this page writes them, so they are read once per connection. */
  async nativeFiles(again = false) {
    if (!this.native) return { nam: {} };
    if (this.held && !again) return this.held;
    if (!this.fileAccess) {   // the first 48 kHz builds refuse these addresses
      const r = await this.f.ask([0x7e, 0x05, 0, 0, 6, 0, 4]);
      if (!r) throw new Error('The pedal does not answer');
      this.fileAccess = r[2] === 1;
    }
    const held = { nam: {} };
    if (this.fileAccess) for (const [n, h] of await this.library.entries('nam')) held.nam[n] = { label: h.name, crc: h.crc };
    return this.held = held;
  }
  needFileAccess() { if (!this.fileAccess) throw new Error('This build of the 48 kHz firmware cannot load files over USB. Install a newer build first.'); }
  async nativePut(kind, n, name, data, progress) {
    await this.nativeFiles(); this.needFileAccess();
    const held = this.held; this.held = null;                // read again if this fails
    await this.library.add(kind, n, data, name, progress);
    held[kind][n] = { label: cleanName(name) || `${kind.toUpperCase()} ${n}`, crc: crc32(data) }; this.held = held;
  }
  async nativeRemove(kind, n) {
    await this.nativeFiles(); this.needFileAccess();
    const held = this.held; this.held = null;
    await this.library.remove(kind, n);
    delete held[kind][n]; this.held = held;
  }
  // ---- AMP models ----
  /** Move legacy amp-NN single files into the groups (MODEL numbers kept). Returns how many moved. */
  async migrate(say = () => {}) {
    const files = await this.scan(), legacy = files.filter(h => h.firm === GROUPS.amp.firm && /^amp-\d\d$/.test(h.name));
    if (!legacy.length) return 0;
    const best = {}; for (const h of legacy) if (!best[h.name] || h.seq > best[h.name].seq) best[h.name] = h;
    const groups = {};
    for (const h of Object.values(best)) {
      const i = Number(h.name.slice(4)), g = Math.floor(i / 10), rec = await this.f.read(FILES.BASE + h.sector * FILES.SECTOR + FILES.HEADER, 400);
      if (h.length !== 400 || !slotOk(rec, 400)) continue;
      if (!groups[g]) groups[g] = Uint8Array.from((await this.readGroup('amp', g, files)) || new Uint8Array(4000));
      if (!slotOk(groups[g].subarray((i % 10) * 400, (i % 10 + 1) * 400), 400)) groups[g].set(rec, (i % 10) * 400);
    }
    for (const [g, d] of Object.entries(groups)) { say(`moving AMP models into amp-${g}`); await this.writeGroup('amp', Number(g), d); }
    for (const h of legacy) await this.f.erase(FILES.BASE + h.sector * FILES.SECTOR);
    await this.f.changed();
    return Object.keys(best).length;
  }
  async amps(onProgress) {
    if (this.native) return { models: (await this.nativeFiles()).nam, used: 0 };
    const files = await this.scan(onProgress), out = {};
    for (let g = 0; g < GROUPS.amp.files; g++) {
      const d = await this.readGroup('amp', g, files); if (!d) continue;
      for (let s = 0; s < 10; s++) { const r = d.subarray(s * 400, s * 400 + 400); if (slotOk(r, 400)) out[g * 10 + s] = { label: recordLabel(r), crc: recordCrc(r) }; }
    }
    for (const h of files) if (h.firm === GROUPS.amp.firm && /^amp-\d\d$/.test(h.name)) {
      const i = Number(h.name.slice(4));
      if (!out[i]) out[i] = { label: recordLabel(await this.f.read(FILES.BASE + h.sector * FILES.SECTOR + FILES.HEADER, 16)), legacy: true };
    }
    return { models: out, used: files.reduce((s, h) => s + h.sectors, 0) };
  }
  async ampGet(i) { await this.migrate(); return this.slot('amp', i); }
  async ampPut(i, rec, say) { if (this.native) throw new Error('The 48 kHz firmware plays NAM captures, not Frost models (.fcm). Load the original .nam file instead.'); checkRecord(rec); if (!(i >= 0 && i < 64)) throw new Error('MODEL must be 0..63'); await this.migrate(say); await this.putSlot('amp', i, rec, say); }
  async ampRemove(i) { await this.migrate(); await this.putSlot('amp', i, null); }
  // ---- cabinet IRs (CAB 1..63, or 1..42 on nine-slot pedals; storage indices from 0) ----
  async irs() {
    const files = await this.scan(), out = {};
    for (let g = 0; g < this.group('ir').files; g++) {
      const d = await this.readGroup('ir', g, files); if (!d) continue;
      for (let k = 0; k < 3; k++) { const r = d.subarray(k * 1048, (k + 1) * 1048); if (slotOk(r, 1048)) out[g * 3 + k] = { label: recordLabel(r), crc: recordCrc(r) }; }
    }
    return out;
  }
  irGet(i) { if (!Number.isInteger(i) || i < 0 || i >= this.irSlots) throw new Error(`CAB must be 1..${this.irSlots}`); return this.slot('ir', i); }
  async irPut(i, rec, say) {
    if (!Number.isInteger(i) || i < 0 || i >= this.irSlots) throw new Error(`CAB must be 1..${this.irSlots}`);
    if (rec && !slotOk(rec, 1048)) throw new Error('invalid IR record');
    await this.putSlot('ir', i, rec, say);
  }
  irRemove(i) { return this.irPut(i, null); }
  // ---- presets ----
  async presets(files) {
    files = files || await this.scan(); const out = {}, records = {};
    const G = this.group('pst');
    for (let g = 0; g < G.files; g++) {
      const d = await this.readGroup('pst', g, files); if (!d) continue;
      for (let s = 0; s < G.slots && g * G.slots + s < PRESETS; s++) { const r = d.subarray(s * G.size, (s + 1) * G.size); if (this.plays(r)) { out[g * G.slots + s] = { name: presetName(r) }; records[g * G.slots + s] = Uint8Array.from(r); } }
    }
    // the whole records came in this same read: the preset list draws every chain from them, with no read per preset
    // (not enumerable: the list's keys stay the slots)
    Object.defineProperty(out, 'records', { value: records });
    return out;
  }
  /** Whether this pedal's firmware reads the record: regular Frost shows presets of the 48 kHz firmware as empty. */
  plays(r) { return isPreset(r) && (this.native || !isNativePreset(r)); }
  presetGet(i) { return this.slot('pst', i); }
  async presetPut(i, rec) { if (!(i >= 0 && i < PRESETS)) throw new Error('preset must be 1..60'); await this.putSlot('pst', i, rec ? convertPreset(rec, this.slots, this.layout.storage >= 4 ? 10 : 8, this.native) : null); }
  async presetRename(i, name) { const r = await this.presetGet(i); if (!r) throw new Error('empty preset'); await this.presetPut(i, renamePreset(r, name)); }
  presetDelete(i) { return this.presetPut(i, null); }
  /** Preset i as a .frostpreset object, with the AMP models and cabinets it uses. */
  async presetFile(i) {
    const rec = await this.presetGet(i); if (!rec) throw new Error('the preset could not be read');
    const used = presetAssets(rec), models = [], cabs = [];
    if (this.native) used.models = [];   // an older preset's FCM model: this firmware has no capture for it
    for (const n of used.models) { const r = await this.ampGet(n); if (r) models.push({ number: n, name: recordLabel(r), record: b64enc(r) }); }
    for (const n of used.cabs) { const r = await this.irGet(n - 1); if (r) cabs.push({ number: n, name: recordLabel(r), record: b64enc(r) }); }
    const file = { format: 'frost-preset', version: 1, number: i + 1, name: presetName(rec), record: b64enc(rec), models, cabs };
    if (isNativePreset(rec)) {
      const take = async (kind, list) => {
        const out = [];
        if (list.length) await this.nativeFiles();
        for (const n of this.fileAccess ? list : []) { const h = await this.library.get(kind, n); if (h) out.push({ number: n, name: h.name, crc: h.crc, data: b64enc(h.data) }); }
        return out;
      };
      file.captures = await take('nam', used.captures);
    }
    return file;
  }
  /** Import a parsed preset file as preset i. `models` / `cabs` map each
   * included file's number to {to, write}: written to MODEL/CAB `to` when
   * `write`, and the preset renumbered to play it there. Files first, the
   * preset last: a failed file write leaves the preset unwritten. */
  async presetImport(i, file, models = {}, cabs = {}, say, captures = {}) {
    const mm = {}, cm = {}, nm = {};
    convertPreset(file.record, this.slots, this.layout.storage >= 4 ? 10 : 8, this.native);   // refuse it before any file is written
    for (const a of file.captures || []) {
      const c = captures[a.number]; if (!c) continue;
      if (!(c.to >= 1 && c.to <= CAPTURES)) throw new Error(`Slots are 1 to ${CAPTURES}`);
      if (c.write) await this.nativePut('nam', c.to, a.name, a.data);
      nm[a.number] = c.to;
    }
    for (const a of file.models) { const c = models[a.number]; if (!c) continue; if (!(c.to >= 1 && c.to <= 63)) throw new Error('MODEL must be 1..63'); if (c.write) await this.ampPut(c.to, a.record, say); mm[a.number] = c.to; }
    for (const a of file.cabs) { const c = cabs[a.number]; if (!c) continue; if (!(c.to >= 1 && c.to <= this.irSlots)) throw new Error(`CAB must be 1..${this.irSlots}`); if (c.write) await this.irPut(c.to - 1, a.record, say); cm[a.number] = c.to; }
    await this.presetPut(i, remapPreset(file.record, mm, cm, nm));
  }
  /** Swap presets a and b (either may be empty). beta.12: one scan and one read
   * per group file, then one write per group (was three scans and reads first). */
  async presetSwap(a, b) {
    if (a === b) return;
    if (!(a >= 0 && a < PRESETS && b >= 0 && b < PRESETS)) throw new Error('preset must be 1..60');
    const G = this.group('pst'), files = await this.scan(), ga = Math.floor(a / G.slots), gb = Math.floor(b / G.slots), name = g => G.prefix + g;
    const seq = g => this.newest(files, G.firm, name(g))?.seq ?? null;
    const da = Uint8Array.from((await this.readGroup('pst', ga, files)) || new Uint8Array(G.slots * G.size));
    const db = ga === gb ? da : Uint8Array.from((await this.readGroup('pst', gb, files)) || new Uint8Array(G.slots * G.size));
    const at = (d, i) => d.subarray((i % G.slots) * G.size, (i % G.slots + 1) * G.size), keep = r => isPreset(r) ? Uint8Array.from(r) : null;
    const ra = keep(at(da, a)), rb = keep(at(db, b));
    at(da, a).fill(0); at(db, b).fill(0);
    if (rb) at(da, a).set(rb); if (ra) at(db, b).set(ra);
    await this.writeGroup('pst', ga, da, undefined, seq(ga));
    if (gb !== ga) await this.writeGroup('pst', gb, db, undefined, seq(gb));
  }
  /** Put the presets in a new order: order[slot] = the slot its preset comes from (a permutation of 0..59). One scan and
   *  one read per group file, then one write per group that changes. Every group is kept as it was read: if a write fails,
   *  the groups already written are put back, so no preset is lost or doubled. */
  async presetReorder(order, say = () => {}) {
    if (!Array.isArray(order) || order.length !== PRESETS || new Set(order).size !== PRESETS || order.some(o => !(o >= 0 && o < PRESETS))) throw new Error('invalid preset order');
    const G = this.group('pst'), files = await this.scan(), name = g => G.prefix + g;
    const old = [], seq = [];
    for (let g = 0; g < G.files; g++) { old.push(Uint8Array.from((await this.readGroup('pst', g, files)) || new Uint8Array(G.slots * G.size))); seq.push(this.newest(files, G.firm, name(g))?.seq ?? null); }
    const at = (d, i) => d[Math.floor(i / G.slots)].subarray((i % G.slots) * G.size, (i % G.slots + 1) * G.size);
    const next = old.map(d => Uint8Array.from(d));
    for (let i = 0; i < PRESETS; i++) { const r = at(old, order[i]), to = at(next, i); to.fill(0); if (isPreset(r)) to.set(r); }
    const changed = next.map((d, g) => d.some((b, k) => b !== old[g][k]));
    const done = [];
    try {
      for (let g = 0; g < G.files; g++) if (changed[g]) { say(`writing presets ${g * G.slots + 1}-${Math.min(PRESETS, (g + 1) * G.slots)}`); await this.writeGroup('pst', g, next[g], undefined, seq[g]); done.push(g); }
    } catch (e) {
      for (const g of done) { try { await this.writeGroup('pst', g, old[g]); } catch { /* the backup is the way back */ } }
      throw e;
    }
    return changed.filter(Boolean).length;
  }
  // ---- backup / restore (all group files) ----
  async backup() {
    await this.migrate(); const files = await this.scan(), out = [];
    for (const kind of Object.keys(GROUPS)) for (let g = 0; g < this.group(kind).files; g++) { const d = await this.readGroup(kind, g, files); if (d) out.push({ kind, g, data: b64enc(d) }); }
    if (this.native) {
      const held = await this.nativeFiles();
      for (const n of Object.keys(held.nam).map(Number)) { const h = await this.library.get('nam', n); if (h) out.push({ kind: 'native-nam', g: n, name: h.name, crc: h.crc, data: b64enc(h.data) }); }
    }
    return JSON.stringify({ format: 'frost-backup', version: 1, storage: this.layout.storage, created: new Date().toISOString(), files: out }, null, 1);
  }
  async restore(text, say = () => {}) {
    const j = JSON.parse(text); if (j.format !== 'frost-backup' || j.version !== 1) throw new Error('not a Frost backup file');
    const want = {}, source = storageLayout(j.storage || 2), presets = [], own = {};
    for (const f of j.files) {
      if (f.kind === 'native-cab') continue;   // a cab of a test build, which kept them next to the captures
      if (f.kind === 'native-nam') {
        const data = b64dec(f.data);
        if (!(f.g >= 1 && f.g <= CAPTURES) || !data.length || data.length % 4 || data.length > KINDS.nam.most || crc32(data) !== f.crc) throw new Error('bad backup entry');
        own[f.g] = { name: f.name, crc: f.crc, data }; continue;
      }
      const G = source.groups[f.kind]; if (!G || !(f.g >= 0 && f.g < G.files)) throw new Error('bad backup entry');
      if (this.native && f.kind === 'amp') continue;   // FCM models: this firmware does not play them
      const d = b64dec(f.data); if (d.length !== G.slots * G.size) throw new Error('bad backup entry size');
      if (f.kind === 'pst') { for (let s = 0; s < G.slots; s++) { const r = d.subarray(s * G.size, (s + 1) * G.size); if (isPreset(r)) presets[f.g * G.slots + s] = r; } }
      else if (f.kind !== 'ir' || f.g < this.group('ir').files) want[f.kind + f.g] = d;   // IR files past this pedal's slots are left out
    }
    { // presets in this pedal's layout (a six-slot backup restores onto a nine-slot pedal)
      const P = this.group('pst');
      presets.forEach((r, i) => {
        if (i >= PRESETS) return; const g = Math.floor(i / P.slots);
        if (!want['pst' + g]) want['pst' + g] = new Uint8Array(P.slots * P.size);
        want['pst' + g].set(convertPreset(r, this.slots, this.layout.storage >= 4 ? 10 : 8, this.native), (i % P.slots) * P.size);
      });
    }
    if (want.glb0) { const r = await this.f.ask([0x7e, 0x1b]); if (!r || r.length !== 8 || r[2] !== 1) throw new Error('This backup needs Frost 31z6 or later.'); }
    if (this.native && source.storage >= 5) {   // a backup of regular Frost holds no captures: those on the pedal stay
      const held = await this.nativeFiles(true);
      if (this.fileAccess) for (let n = 1; n <= CAPTURES; n++) {
        const to = own[n], now = held.nam[n];
        if (to && (now?.crc !== to.crc || now.label !== cleanName(to.name))) { say(`restoring capture ${n}`); await this.nativePut('nam', n, to.name, to.data); }
        else if (!to && now) await this.nativeRemove('nam', n);
      } else if (Object.keys(own).length) this.needFileAccess();
    }
    await this.migrate();
    // Older backups had no global group: preserve settings/setlists in that case.
    for (const kind of Object.keys(GROUPS)) for (let g = 0; g < this.group(kind).files; g++) { if ((kind === 'glb' && !want.glb0) || (this.native && kind === 'amp')) continue; say(`restoring ${this.group(kind).prefix}${g}`); await this.writeGroup(kind, g, want[kind + g] || null); }
  }
}
