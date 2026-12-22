// web/native: file storage against a simulated pedal (power cut at every write), and both converters.
// Prints what test_native_nam_web.py then reads back with tools/native_nam_files.py.
import assert from 'node:assert/strict';
import { PedalFiles, crc32 } from '../../web/pedal.js';
import { BASE, END, KINDS, NativePedal, cleanName } from '../../web/native/files.js';
import { convertNam } from '../../web/native/nam.js';
import { convertCab } from '../../web/native/cab.js';

class PowerCut extends Error {}
class SimulatedPedal {
  constructor() { this.flash = new Uint8Array(0x200000).fill(255); this.power = Infinity; this.values = [0, 0, 3, 0, 1]; this.firmware = 'frost-native'; this.drop = 0; this.asked = 0; }
  ask = async p => {
    const [, code] = p, d = new DataView(Uint8Array.from([...p, 0, 0, 0, 0]).buffer), at = d.getUint32(2, true);
    if (this.drop && ++this.asked % this.drop === 0) return null;
    if (code === 0x0d) return Uint8Array.from([0x7e, code, 1, 1, 2, 0, ...new TextEncoder().encode(this.firmware), 0]);
    if (code === 0x11) return Uint8Array.from([0x7e, code, 5, ...this.values.flatMap(v => [v & 255, v >> 8])]);
    if (code === 0x05) return Uint8Array.from([0x7e, code, 1, ...this.flash.subarray(at, at + p[6])]);
    if (code === 0x10) { this.values[p[2]] = d.getUint32(4, true); return Uint8Array.from([0x7e, code, 1]); }
    if (code === 7 || code === 8) {
      if (this.power-- <= 0) throw new PowerCut();
      assert.ok(at >= BASE && at < END, 'write outside the file storage');
      if (code === 7) { assert.equal(at % 0x1000, 0); this.flash.fill(255, at, at + 0x1000); }
      else { assert.ok(p.length <= 62 && p.length % 4 === 2); p.slice(6).forEach((v, i) => { this.flash[at + i] &= v; }); }
    }
    return Uint8Array.from([0x7e, code, 1]);
  };
}
const now = async () => {}, sim = new SimulatedPedal();
const pedal = new NativePedal(new PedalFiles(sim.ask, 3, { writeDelay: now }), now);
const file = (n, size = 4448) => Uint8Array.from({ length: size }, (_, i) => i * n + (i >> 8) & 255);
const held = async (kind, slot) => {
  const [{ address, held: h }] = await pedal.banks(kind, slot);
  if (!h) return null;
  const data = sim.flash.slice(address + 64, address + 64 + h.length);
  assert.equal(crc32(data), h.crc);
  return h.name;
};

await pedal.check();
sim.drop = 9;                                            // lost replies are asked again
for (let slot = 1; slot <= 30; slot++) await pedal.add('nam', slot, file(slot), `Amp ${slot}`);
for (let slot = 1; slot <= 20; slot++) await pedal.add('cab', slot, file(slot, 2064), `Cab ${slot}`);
sim.drop = 0;
assert.deepEqual([(await pedal.list('nam')).size, (await pedal.list('cab')).get(20)], [30, 'Cab 20']);
assert.ok(sim.flash.subarray(0, BASE).every(v => v === 255) && sim.flash.subarray(END).every(v => v === 255));

const start = sim.flash.slice();
let step = 0;
for (let done = false; !done; step++) {
  sim.flash = start.slice(); sim.power = step;
  try { await pedal.add('nam', 2, file(77), 'New'); done = true; } catch (e) { if (!(e instanceof PowerCut)) throw e; }
  sim.power = Infinity;
  assert.equal(await held('nam', 2), done ? 'New' : 'Amp 2', `power cut at write ${step}`);
}
assert.ok(step > 80);
const both = sim.flash.slice();
for (const power of [0, 1, 2, 3, Infinity]) {            // an interrupted removal never brings the older file back
  sim.flash = both.slice(); sim.power = power;
  await pedal.remove('nam', 2).catch(e => { if (!(e instanceof PowerCut)) throw e; });
  sim.power = Infinity;
  assert.ok([null, 'New'].includes(await held('nam', 2)));
}
assert.equal(await held('nam', 2), null);

await pedal.select('nam', 3);
assert.equal(sim.values[0], 3);
sim.values[3] = 2;
await assert.rejects(pedal.select('nam', 4), /refused/);
sim.values[3] = 0;
for (const bad of [['nam', 0], ['nam', 31], ['cab', 21]]) await assert.rejects(pedal.add(...bad, file(1, 2064), 'x'), /Slots are/);
await assert.rejects(pedal.add('cab', 1, file(1), 'x'), /does not fit/);
await assert.rejects(pedal.program(0x13f000, new Uint8Array(4)), /Outside/);
await assert.rejects(pedal.erase('nam', END - 0x1000), /Outside/);
sim.firmware = 'frost';
await assert.rejects(pedal.check(), /does not run/);
assert.equal(cleanName('  Näw amp with a very long name '), 'N?w amp with a very long');

// ---- converters ----
const dilations = [1, 3, 7, 17, 41, 101, 239], D = [...dilations, ...dilations, 1, 13, ...dilations], K = D.map((_, i) => i === 14 || i === 15 ? 15 : 6);
let seed = 7;
const random = scale => { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; return (Math.floor(seed / 65536) - 32768) / 32768 * scale; };
const many = (n, scale) => Array.from({ length: n }, () => random(scale));
const weights = [...many(3, 1), ...K.flatMap(k => [...many(9 * k, 0.3), ...many(3, 0.125), ...many(3, 0.5), ...many(9, 0.25), ...many(3, 0.03125)]), ...many(48, 0.125), 0.015625, 0.03125];
const layer = { input_size: 1, condition_size: 1, channels: 3, dilations: D, kernel_sizes: K, activation: { type: 'LeakyReLU', negative_slope: 0.01 }, head: { out_channels: 1, kernel_size: 16 }, layer1x1: { active: true }, head1x1: { active: false } };
const model = { architecture: 'WaveNet', sample_rate: 48000, weights, config: { layers: [layer], head: null, head_scale: 0.03125 } };
const nam = JSON.stringify({ architecture: 'SlimmableContainer', config: { submodels: [{ model }] }, metadata: { input_level_dbu: 12 } });
const capture = convertNam(nam, 'Test amp').blob;
for (const bad of ['not json', '{}', JSON.stringify({ architecture: 'LSTM' }), JSON.stringify({ ...model, weights: weights.slice(1) }), JSON.stringify({ ...model, sample_rate: 44100 })])
  assert.throws(() => convertNam(bad, 'x'), /NAM|48 kHz/);

const wav = (rate, x) => {
  const b = new Uint8Array(44 + 4 * x.length), d = new DataView(b.buffer);
  for (const [o, s] of [[0, 'RIFF'], [8, 'WAVE'], [12, 'fmt '], [36, 'data']]) b.set(new TextEncoder().encode(s), o);
  [[4, b.length - 8], [16, 16], [24, rate], [28, 4 * rate], [40, 4 * x.length]].forEach(([o, v]) => d.setUint32(o, v, true));
  [[20, 3], [22, 1], [32, 4], [34, 32]].forEach(([o, v]) => d.setUint16(o, v, true));
  x.forEach((v, i) => d.setFloat32(44 + 4 * i, v, true));
  return b;
};
// a smooth cabinet known at every instant, so files at other rates must give the same taps
const cabinet = (rate, seconds = 0.03, late = 0) => wav(rate, Array.from({ length: Math.round(rate * seconds) }, (_, i) => {
  const t = i / rate - 0.001 - late;
  return Math.exp(-((t / 0.0002) ** 2)) + (t > 0 ? 0.5 * (t / 0.001) ** 3 * Math.exp(-t / 0.0006) * Math.sin(2 * Math.PI * 900 * t) : 0);
}));
const taps = r => new Float32Array(r.file.buffer, 16), cab = convertCab(cabinet(48000));
for (const rate of [44100, 96000]) {
  let error = 0, total = 0;
  taps(convertCab(cabinet(rate))).forEach((v, i) => { error += (v - taps(cab)[i]) ** 2; total += v * v; });
  assert.ok(10 * Math.log10(error / total) < -60, `${rate} Hz: ${10 * Math.log10(error / total)} dB`);
}
assert.ok(cab.kept > 0.99 && convertCab(cabinet(48000, 0.005)).file.length === 2064);
assert.throws(() => convertCab(wav(48000, new Array(2000).fill(0))), /silent/);
assert.throws(() => convertCab(cabinet(48000, 0.06, 0.03)), /starts with silence/);
assert.throws(() => convertCab(new Uint8Array(100)), /RIFF/);

await pedal.add('nam', 5, capture, 'Test amp');
await pedal.add('cab', 6, cab.file, 'Test cab');
const hex = b => Buffer.from(b).toString('hex');
console.log(JSON.stringify({ capture: hex(capture), cab: hex(cab.file), nam: JSON.parse(nam), storage: hex(sim.flash.subarray(BASE, END)) }));
