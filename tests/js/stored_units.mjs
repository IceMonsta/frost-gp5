import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { storedToHuman, storedValuesToHuman, STORED_TABLE, GATE_KNOB } from '../../web/stored_units.js?v=1.19.0';
import { buildPresetRecord, readPresetRecord } from '../../web/demo_store.js?v=1.19.0';
const cat = JSON.parse(await fs.readFile(new URL('../../web/effects.json', import.meta.url), 'utf8'));
const f = Math.fround;

// Every effect type 0..83 is covered and agrees with the catalog exported from the firmware.
assert.equal(STORED_TABLE.length, 117);
assert.equal(Object.keys(cat.effects).length, 117);
for (let t = 0; t < 117; t++) {
  const ps = cat.effects[t].params;
  assert.equal(STORED_TABLE[t].length, ps.length, `type ${t} parameter count`);
  ps.forEach((p, k) => assert.deepEqual(STORED_TABLE[t][k].slice(0, 3), [p.min, p.max, p.scale], `type ${t} param ${k}`));
}
// Inverse of the conversion (frost_control_to_dsp): every knob value must survive store -> read.
const toDsp = (t, k, knob) => {
  const [min, max, scale, dlo, dhi] = STORED_TABLE[t][k];
  knob = Math.min(Math.max(knob, min), max);
  if (t >= 9) return f(knob / scale);
  if (t === 1) return GATE_KNOB[knob];
  if (t === 5 && k === 0) return knob;
  if (t === 3 && k) return knob;
  if ((t === 6 || t === 7) && k === 0) return f(knob / 100);
  let u = f(f(knob - min) / f(max - min));
  if (t === 8 && k === 1) u = f(1 - u);
  return f(dlo + f(u * f(dhi - dlo)));
};
for (let t = 0; t < 80; t++) STORED_TABLE[t].forEach(([min, max], k) => {
  const step = Math.max(1, Math.floor((max - min) / 200));
  for (let v = min; v <= max; v += step) assert.equal(storedToHuman(t, k, f(toDsp(t, k, v))), t === 3 && k === 2 && v < 1000 ? max : v, `type ${t} param ${k} knob ${v}`);
  assert.equal(storedToHuman(t, k, f(toDsp(t, k, max))), max);
});

// Values seen on a real pedal (stored float -> what the pedal reported).
assert.deepEqual(storedValuesToHuman(46, [25, 44, 60, 43, 24, 69, 93]), [25, 44, 60, 43, 24, 69, 93]);
assert.deepEqual(storedValuesToHuman(3, [2, 60, 16750]), [100, 60, 16750]);
assert.deepEqual(storedValuesToHuman(3, [2, 60, 0]), [100, 60, 20000]);   // older presets: HIGH CUT 0 is off
assert.deepEqual(storedValuesToHuman(22, [f(0.42), 23]), [42, 23]);
assert.deepEqual(storedValuesToHuman(42, [650, 34, 23, 18, 36, 14, 0]), [650, 34, 23, 18, 36, 14, 0]);
assert.deepEqual(storedValuesToHuman(11, [28, 50, 50]), [28, 50, 50]);
assert.deepEqual(storedValuesToHuman(59, [0, f(2.5), 0, 0, f(2.5), 0]), [0, 25, 0, 0, 25, 0]);
assert.deepEqual(storedValuesToHuman(6, [f(0.8), f(0.5), f(0.3)]), [80, 50, 30]);   // chorus RATE 0.8 Hz = 80
assert.equal(storedToHuman(1, 0, f(0.001)), 50);                            // gate threshold 0.001 = knob 50
assert.equal(storedToHuman(19, 3, 4), 1);                                  // SPACE's removed SHIMMER mode: HALL
assert.equal(storedToHuman(19, 3, 3), 3);
assert.equal(storedToHuman(8, 1, f(0.25)), 75);                             // reverb tone is inverted
assert.equal(storedToHuman(255, 0, 7.4), 7);
assert.equal(storedToHuman(46, 99, 7.4), 7);

// The demo and the simulator keep reading rounded human values; only { floats: true } keeps the stored floats.
const types = [29, 1, 46, 3, 22, 19], values = [[], [30], [48, 58, 56], [82, 60, 16750], [40, 23], [22, 50, 2]];
const rec = buildPresetRecord('T', { types, enabled: types.map(() => 1), values, order: [0, 1, 2, 3, 4, 5], cabs: types.map(() => 0) });
assert.deepEqual(readPresetRecord(rec).values, values);
const raw = buildPresetRecord('T', { types, enabled: types.map(() => 1), values: [[], [0.001], [4.4], [2, 60, 16750], [0.42, 23], [1]], order: [0, 1, 2, 3, 4, 5], cabs: types.map(() => 0) });
assert.equal(readPresetRecord(raw).values[4][0], 0);
assert.ok(Math.abs(readPresetRecord(raw, { floats: true }).values[4][0] - 0.42) < 1e-6);
console.log('stored units ok');
