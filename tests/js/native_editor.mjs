// The editor with the 48 kHz firmware: its catalog, the NAM block's cab, captures over USB, version 4 presets,
// preset files and backups. Runs against a simulated pedal; with FROST_WEB_HOST set to a command (tests/native_frost/
// web.c "serve"), against that firmware's own code.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { spawn } from 'node:child_process';
import { PedalFiles, crc32 } from '../../web/pedal.js?v=1.19.0';
import { Store, NATIVE_STORAGE, isNativePreset, parsePresetFile, presetAssets, remapPreset } from '../../web/store.js?v=1.19.0';
import { LiveChain, LiveView, useCatalog, loadCatalog, isNative, hasCab } from '../../web/live.js?v=1.19.0';
import { convertIr } from '../../web/ir.js?v=1.19.0';
import { simulatedPedal } from '../../web/sim.js?v=1.19.0';
import { buildPresetRecord, readPresetRecord } from '../../web/demo_store.js?v=1.19.0';
import { pairOrder, refusal, tailCap, loadedCost, costText } from '../../web/dsp_cost.js?v=1.19.0';
import { pedalLayout, namCells } from '../../web/gear.js?v=1.19.0';
import { colorLayout, colorFace } from '../../web/color.js?v=1.19.0';
import { assignSlots } from '../../web/native/library.js?v=1.19.0';
import { useLibraryFile } from '../../web/model_library.js?v=1.19.0';

const now = async () => {}, web = new URL('../../web/', import.meta.url);
globalThis.fetch = async name => ({ json: async () => JSON.parse(fs.readFileSync(new URL(name, web))) });

// ---- the catalog follows the firmware, in the one object every view holds ----
const catalog = await loadCatalog();
assert.equal(isNative(), false); assert.equal(hasCab(33), false); assert.equal(catalog.effects[33].params.length, 7);
assert.equal(await useCatalog(true), true); assert.equal(await useCatalog(true), false);
assert.equal(await loadCatalog(), catalog); assert.ok(isNative() && hasCab(33) && hasCab(3) && !hasCab(8));
assert.deepEqual(catalog.effects[33].params.map(p => [p.name, p.min, p.max]), [['MODEL', 0, 55], ['GAIN', -120, 120], ['LEVEL', 0, 100],
  ['BASS', -120, 120], ['MIDDLE', -120, 120], ['TREBLE', -120, 120], ['CAB VOL', 0, 100], ['LOW CUT', 0, 400], ['HIGH CUT', 1000, 20000]]);
assert.deepEqual(refusal(catalog, [33, 255], {}, 1, 33), { kind: 'onecab', with: 33 });
assert.deepEqual(refusal(catalog, [3, 255], {}, 1, 3), { kind: 'onecab', with: 3 });
assert.equal(refusal(catalog, [33, 255], {}, 1, 3), null, 'an IR block goes beside the NAM');
for (const [types, order, want] of [[[33, 3, 17], [0, 2, 1], [0, 1, 2]], [[33, 3, 17], [1, 0, 2], [0, 1, 2]], [[33, 3, 17], [2, 1, 0], [2, 0, 1]], [[33, 3, 255], [0, 2, 1], [0, 2, 1]], [[17, 3, 9], [1, 2, 0], [1, 2, 0]]])
  assert.deepEqual(pairOrder(catalog, types, order), want, 'the IR block right after the NAM');
assert.deepEqual(pairOrder({ rate: 44100 }, [33, 3, 17], [0, 2, 1]), [0, 2, 1]);
assert.equal(tailCap(catalog, [75, 17], {}, 1).ms, Math.floor((22088 - 10586 - 3) * 20 / 480), 'CLEARCOAT keeps more of the delay memory at 48 kHz');
// the NAM's DSP share: more once its tone or cuts do something, and the second processor is named
{ const nam = catalog.effects[33], flat = nam.params.map(p => p.initial), at = (i, v) => loadedCost(nam, flat.map((x, k) => (k === i ? v : x)));
  assert.equal(nam.name, 'NAM A2 LITE'); assert.equal(loadedCost(nam, flat), nam.load); assert.equal(at(6, 80), nam.load); assert.equal(at(7, 10), nam.load);
  for (const [i, v] of [[3, 5], [4, -5], [5, 120], [7, 80], [8, 5000]]) assert.equal(at(i, v), nam.shaped);
  assert.match(costText(catalog, nam), /^≈\d+–\d+% DSP$/); }
// the NAM pedal: GAIN and LEVEL over the tone
{ const lay = colorLayout(catalog.effects[33]), F = colorFace(lay); assert.deepEqual([lay.knobs, lay.rest, lay.size, F.cab], [[1, 2, 3, 4, 5], [], 'W', null]);
  assert.ok(F.knobs[1].y < F.knobs[2].y && F.knobs[2].y === F.knobs[4].y && F.knobs.every(k => k.y - 6.5 > F.display.y + F.display.h)); assert.equal(namCells(catalog.effects[33]).knobs.length, 5); }
// one with a cab of its own (a full older preset): a second screen for it, clear of the knobs and of the LED
const owned = { ...catalog.effects[33], ownCab: true }, layout = colorLayout(owned), face = colorFace(layout);
assert.deepEqual([layout.knobs, layout.toggles, layout.rest], [[1, 2, 3, 4, 5, 6, 7, 8], [], []]);
assert.ok(face.cab.y > face.display.y + face.display.h && face.cab.y + face.cab.h < face.led.y - 1.5 && face.knobs.every((k, i) => i < 5 ? k.y + 6.5 < face.cab.y : k.y - 6.5 > face.cab.y + face.cab.h));
assert.ok(face.knobs.every(k => k.x > 7 && k.x < face.W - 7), 'the knobs stay on the pedal');
assert.equal(namCells(owned).knobs.length, pedalLayout(owned).knobs.length);

// ---- a pedal ----
class Pedal {   // live editing from sim.js, flash and presets as the firmware has them
  constructor() { this.flash = new Uint8Array(0x200000).fill(255); this.live = simulatedPedal(catalog); this.old = false; this.outside = 0; }
  ask = async p => {
    const [, op] = p, d = new DataView(Uint8Array.from([...p, 0, 0, 0, 0, 0, 0]).buffer), at = d.getUint32(2, true), n = op === 5 ? p[6] : op === 8 ? p.length - 6 : 0x1000;
    if (op === 0x0d) return Uint8Array.from([0x7e, op, 1, 1, 2, 0, ...new TextEncoder().encode('frost'), 0, NATIVE_STORAGE]);
    if (op === 5 || op === 7 || op === 8) {
      const ok = (at >= 0x13f000 && at + n <= 0x160000) || (!this.old && at >= 0x060000 && at + n <= 0x13c000);
      if (!ok) { this.outside++; return Uint8Array.from([0x7e, op, 0]); }
      if (op === 5) return Uint8Array.from([0x7e, op, 1, ...this.flash.subarray(at, at + n)]);
      if (op === 7) this.flash.fill(255, at, at + n); else p.slice(6).forEach((v, i) => { this.flash[at + i] &= v; });
      return Uint8Array.from([0x7e, op, 1]);
    }
    if (op === 0x0e) return Uint8Array.from([0x7e, op, 1]);
    if (op === 0x1b) return Uint8Array.from([0x7e, op, 1, 0, 0, 0, 0, 0]);
    return this.live.ask(p);
  };
}
class Firmware {   // tests/native_frost/web.c "serve": a length byte and the bytes, both ways
  constructor(command) {
    this.child = spawn(command, { shell: true, stdio: ['pipe', 'pipe', 'inherit'] }); this.got = Buffer.alloc(0); this.waiting = [];
    this.child.stdout.on('data', b => { this.got = Buffer.concat([this.got, b]); while (this.got.length && this.got.length > this.got[0]) { const n = this.got[0], r = Uint8Array.from(this.got.subarray(1, 1 + n)); this.got = this.got.subarray(1 + n); this.waiting.shift()(n ? r : null); } });
  }
  ask = p => new Promise(resolve => { this.waiting.push(resolve); this.child.stdin.write(Buffer.from([p.length, ...p])); });
  close() { this.child.stdin.end(); }
}
const host = process.env.FROST_WEB_HOST, pedal = host ? new Firmware(host) : new Pedal();
const files = new PedalFiles(pedal.ask, 3, { writeDelay: now }), who = await files.who();
assert.deepEqual([who.firmware, who.storage], ['frost', NATIVE_STORAGE]);
const store = new Store(files, who.storage);
assert.ok(store.native && store.slots === 9 && store.irSlots === 42);
const live = new LiveChain(pedal.ask), idle = async () => { for (let i = 0; i < 400 && !(await live.chain())?.ready; i++); };

// ---- the NAM and IR blocks ----
let chain = await live.chain(), s = chain.types.indexOf(33);
for (let i = 0; i < 9; i++) if (chain.types[i] === 3) { await live.setType(i, 255); await idle(); }
if (s < 0) { s = 0; assert.ok(await live.setType(0, 33)); await idle(); }
assert.equal((await live.cab(s)).number, 0); assert.equal(await live.setCab(s, 1), false, 'a NAM takes no cab: the IR block is the cabinet');
const ir = chain.types.findIndex((t, i) => i !== s && (t === 255 || t === 3)); assert.ok(await live.setType(ir, 255)); await idle(); assert.ok(await live.setType(ir, 3)); await idle();
assert.equal((await live.slot(ir)).enabled, true, 'a new effect starts on');
{ const c = await live.chain(), order = c.order.filter(x => x !== ir); order.splice(order.indexOf(s), 0, ir); assert.equal(await live.setOrder(order), true); await idle();
  const now = await live.chain(); assert.equal(now.order.indexOf(ir), now.order.indexOf(s) + 1, 'the pedal puts it after the NAM');
  assert.deepEqual(now.order, pairOrder(catalog, now.types, order), 'as the page expects'); }
assert.deepEqual((c => [c.number, c.exists])(await live.cab(ir)), [0, true]);
for (const n of [42, 1, 0]) { assert.equal(await live.setCab(ir, n), true); assert.equal((await live.cab(ir)).number, n); }
assert.equal(await live.setCab(ir, 43), false); assert.equal(await live.setType(chain.types.findIndex((t, i) => i !== s && i !== ir), 3), false, 'one IR block'); await idle();
const view = Object.create(LiveView.prototype); view.ui = {}; view.chainState = { types: Array(9).fill(33) };
const choices = view.cabChoices(0, { number: 1, exists: true, name: 'BUILT-IN' });
assert.deepEqual(choices.map(c => c[1]), ['No cab', '00 · Built-in cab']);
{ const v = Object.create(LiveView.prototype); v.ui = { cabs: () => ({ 0: { label: 'V30' } }) }; v.irSlots = 42; v.chainState = { types: Array(9).fill(3) };
  const l = v.cabChoices(0, { number: 0 }); assert.deepEqual([l.length, l[1]], [43, [1, '01 · V30', true]]); }
{ const v = Object.create(LiveView.prototype); v.chainState = { types: [33, 3] }; v.live = { cabSeen: { 0: 0, 1: 5 } }; assert.ok(!v.ownCab(0) && !v.ownCab(1) && !v.faceEff(0).ownCab);
  v.live.cabSeen[0] = 1; assert.ok(v.faceEff(0).ownCab && !v.faceEff(1).ownCab); assert.equal(colorLayout(v.faceEff(0)).size, 'W'); }

{ // the arrows move a NAM past the effect after its IR block, and an IR block nowhere
  const v = Object.create(LiveView.prototype), sent = [], said = []; v.chainState = { types: [33, 3, 17, 9, 255], order: [0, 1, 2, 3, 4] }; v.live = {}; v.ui = { refused: t => said.push(t) };
  v.act = async () => { sent.push(v.asked); return false; }; const send = LiveView.prototype.sendOrder; v.sendOrder = function (s, o) { v.asked = pairOrder(catalog, v.chainState.types, o); return send.call(this, s, o); };
  await v.nudge(0, 1); assert.deepEqual(sent, [[2, 0, 1, 3, 4]]); await v.nudge(1, 1); await v.nudge(1, -1); assert.equal(sent.length, 1); assert.equal(said.length, 2);
}
// ---- captures and cabinets over USB ----
const data = (n, size) => Uint8Array.from({ length: size }, (_, i) => (i * n + (i >> 8)) & 255);
assert.deepEqual(await store.nativeFiles(), { nam: {} });
await store.nativePut('nam', 55, 'Last amp', data(3, 4448)); await store.nativePut('nam', 1, 'First amp', data(7, 4448));
assert.deepEqual((await store.amps()).models, { 1: { label: 'First amp', crc: crc32(data(7, 4448)) }, 55: { label: 'Last amp', crc: crc32(data(3, 4448)) } });
assert.deepEqual(await new Store(files, who.storage).nativeFiles(), await store.nativeFiles(), 'read again from the pedal');
await store.nativePut('nam', 1, 'Renamed', (await store.library.get('nam', 1)).data); assert.equal((await store.nativeFiles(true)).nam[1].label, 'Renamed');
await store.nativeRemove('nam', 1); assert.deepEqual(Object.keys((await store.nativeFiles(true)).nam), ['55']);
await assert.rejects(store.nativePut('nam', 56, 'x', data(1, 4448)), /1 to 55/); await assert.rejects(store.ampPut(1, new Uint8Array(400)), /original \.nam/);
const cabinet = name => {   // the one list of cabinets: CAB 1 to 42, as regular Frost
  const b = new Uint8Array(44 + 1024), d = new DataView(b.buffer), put = (at, t) => b.set(new TextEncoder().encode(t), at);
  put(0, 'RIFF'); d.setUint32(4, 36 + 1024, true); put(8, 'WAVEfmt '); d.setUint32(16, 16, true); d.setUint16(20, 1, true); d.setUint16(22, 1, true); d.setUint32(24, 44100, true); d.setUint32(28, 88200, true); d.setUint16(32, 2, true); d.setUint16(34, 16, true); put(36, 'data'); d.setUint32(40, 1024, true);
  for (let i = 0; i < 512; i++) d.setInt16(44 + 2 * i, Math.round(20000 * Math.exp(-i / 60) * Math.cos(i / 5)), true);
  return convertIr(b, name).record; };
await store.irPut(41, cabinet('LAST CAB')); assert.equal((await store.irs())[41].label, 'LAST CAB'); await assert.rejects(store.irPut(42, cabinet('X')), /1\.\.42/);
if (host) { await pedal.ask([0x7e, 0x0e, 0x46, 0x53, 0x50, 0x53]); await live.setCab(ir, 42); await idle(); const c = await live.cab(ir); assert.deepEqual([c.number, c.exists, c.name], [42, true, 'LAST CAB']); }
{ // "Use in this block" after loading
  const sent = [], v = { attached: true, live: { slot: async () => ({ type: 33 }), setCab: async (...a) => sent.push(a), setParam: async (...a) => sent.push(a) }, act: async f => f() }, target = { session: v.live, slot: 4 };
  await useLibraryFile(v, target, 'amps', 55); assert.deepEqual(sent, [[4, 0, 55]]);
  await assert.rejects(useLibraryFile(v, target, 'cabs', 1), /changed/);
  v.live.slot = async () => ({ type: 3 }); sent.length = 0; await useLibraryFile(v, target, 'cabs', 7); assert.deepEqual(sent, [[4, 7]]);
  await assert.rejects(useLibraryFile(v, target, 'amps', 1), /changed/);
}
{ // only a chosen slot replaces a file
  const queue = [{ kind: 'nam', state: 'ready' }, { kind: 'nam', state: 'ready', chosen: true, slot: 2 }, { kind: '', state: 'failed' }];
  assignSlots(queue, { 1: {} }); assert.deepEqual(queue.map(q => q.slot), [3, 2, undefined]);
  assignSlots(queue, Object.fromEntries(Array.from({ length: 55 }, (_, i) => [i + 1, {}]))); assert.deepEqual(queue.map(q => q.slot), [0, 2, undefined]);
}

// ---- presets ----
const make = (cab, model, native = true) => buildPresetRecord('NATIVE', { native, types: [33, 17, ...Array(7).fill(255)], enabled: [1, 1, 0, 0, 0, 0, 0, 0, 0], values: [native ? [model, 0, 80] : [model, 0, 80, 0, 0, 0, 1], [30, 20, 300, 0, 0, 0], [], [], [], [], [], [], []], order: [0, 1, 2, 3, 4, 5, 6, 7, 8], cabs: [cab, 0, 0, 0, 0, 0, 0, 0, 0] });
const v4 = make(1, 55), v3 = make(0, 12, false);
assert.ok(isNativePreset(v4) && !isNativePreset(v3));
assert.deepEqual(presetAssets(v4), { models: [], cabs: [], captures: [55] }); assert.deepEqual(presetAssets(v3).models, [12]);
{ // with an IR block: its cab is the second reference; 43 to 62 were cabs of the test builds, the built-in one plays for them
  const pair = cab => buildPresetRecord('PAIR', { native: true, types: [3, 33, ...Array(7).fill(255)], enabled: [1, 1, 0, 0, 0, 0, 0, 0, 0], values: [[80, 0, 20000], [55, 0, 80], [], [], [], [], [], [], []], order: [1, 0, 2, 3, 4, 5, 6, 7, 8], cabs: [cab, 0, 0, 0, 0, 0, 0, 0, 0] });
  for (const [cab, cabs] of [[0, []], [42, [42]], [43, []], [62, []]]) { const r = pair(cab), a = presetAssets(r); assert.deepEqual([a.cabs, a.captures, readPresetRecord(r).cabs.slice(0, 2)], [cabs, [55], [cabs.length ? cab : 0, 0]]); }
  assert.equal(readPresetRecord(remapPreset(pair(20), {}, { 20: 1 })).cabs[0], 1);
  if (host) { await store.presetPut(24, pair(62)); await pedal.ask([0x7e, 0x0e, 0x46, 0x53, 0x50, 0x53]); await live.loadPreset(24); await idle(); assert.deepEqual([(await live.cab(0)).number, (await live.cab(0)).name, (await live.cab(1)).number], [0, 'BUILT IN', 0]);
    await live.setCab(0, 42); await idle(); await live.savePreset(25, 'PAIR'); assert.deepEqual(readPresetRecord(await store.presetGet(25)).cabs.slice(0, 2), [42, 0]); await store.presetDelete(24); await store.presetDelete(25); }
}
assert.deepEqual(presetAssets(make(1, 0)), { models: [], cabs: [], captures: [] });
const moved = readPresetRecord(remapPreset(v4, {}, {}, { 55: 4 })); assert.deepEqual([moved.native, moved.values[0][0], moved.cabs[0]], [true, 4, 1]);
await store.presetPut(20, v4); await store.presetPut(21, v3);
assert.deepEqual([...await store.presetGet(20)], [...v4]); assert.deepEqual([...await store.presetGet(21)], [...v3], 'the pedal converts it, not the page');
const file = parsePresetFile(JSON.stringify(await store.presetFile(20)));
assert.deepEqual([file.native, file.captures.map(a => [a.number, a.name])], [true, [[55, 'Last amp']]]);
await store.presetImport(22, file, {}, {}, undefined, { 55: { to: 5, write: true } });
assert.deepEqual(presetAssets(await store.presetGet(22)).captures, [5]); assert.equal((await store.nativeFiles()).nam[5].label, 'Last amp');
if (host) {   // the firmware loads what the page wrote, and the page reads what the firmware saves
  await pedal.ask([0x7e, 0x0e, 0x46, 0x53, 0x50, 0x53]); await live.loadPreset(22); await idle();
  assert.deepEqual([(await live.slot(0)).type, (await live.slot(0)).values[0], (await live.cab(0)).number], [33, 5, 0]);
  const now = await live.chain(), at = now.types.indexOf(3); assert.deepEqual([now.order.indexOf(at), (await live.cab(at)).number], [1, 0], 'the NAM\'s own cab moved to an IR block after it');
  await live.savePreset(23, 'SAVED HERE'); const back = readPresetRecord(await store.presetGet(23));
  assert.deepEqual([back.name, back.native, back.types[0], back.values[0][0], back.cabs[0], back.cabs[at]], ['SAVED HERE', true, 33, 5, 0, 0]);
}

// ---- backups, and what regular Frost does with these presets ----
const backup = await store.backup(); await store.nativeRemove('nam', 55); await store.nativePut('nam', 3, 'Not in the backup', data(9, 4448)); await store.irRemove(41);
await store.presetDelete(20); await store.restore(backup);
assert.deepEqual([Object.keys((await store.nativeFiles(true)).nam), Object.keys(await store.irs())], [['5', '55'], ['41']]);
{ // a backup of a test build: its captures and presets, not the cabs it kept beside them
  const old = JSON.parse(backup); old.storage = 5; old.files.push({ ...old.files.find(f => f.kind === 'native-nam'), kind: 'native-cab', g: 1 });
  await store.nativeRemove('nam', 5); await store.restore(JSON.stringify(old)); assert.deepEqual(Object.keys((await store.nativeFiles(true)).nam), ['5', '55']); }
assert.deepEqual([...await store.presetGet(20)], [...v4]);
const regular = new Store(files, 4);
await assert.rejects(regular.presetPut(24, v4), /48 kHz firmware/); await assert.rejects(regular.presetImport(24, file), /48 kHz firmware/);
assert.equal((await regular.presets())[20], undefined); assert.ok((await store.presets())[20]);
if (!host) {
  assert.equal(pedal.outside, 0, 'nothing outside the pedal\'s ranges is asked for');
  // the first 48 kHz builds refuse these addresses: everything else still works, and loading says why it cannot
  pedal.old = true; const first = new Store(files, NATIVE_STORAGE);
  assert.deepEqual(await first.nativeFiles(), { nam: {} }); assert.equal(first.fileAccess, false);
  await assert.rejects(first.nativePut('nam', 1, 'x', data(1, 4448)), /newer build/); assert.ok((await first.presets())[20]);
}
assert.equal(await useCatalog(false), true); assert.equal(hasCab(33), false); assert.equal(catalog.effects[33].params.length, 7);
pedal.close?.();
console.log(`The editor with the 48 kHz firmware passes (${host ? 'firmware code' : 'simulated pedal'}).`);
