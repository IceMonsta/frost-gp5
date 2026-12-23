// The page follows the pedal: merged GAIN / HLPF, or the separate GAIN, BOOST, HPF and LPF of an earlier Frost (web/gain_filters.js).
import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { fitSwitch, isOld, oldPair, playedBlock, useOldPairs, wholeCatalog } from '../../web/gain_filters.js?v=1.19.0';
import { storedValuesToHuman } from '../../web/stored_units.js?v=1.19.0';
const read = async () => JSON.parse(await fs.readFile(new URL('../../web/effects.json', import.meta.url), 'utf8'));
const cat = await read(), fresh = await read();

assert.equal(cat.effects[0].params[0].unit, 'DB'); assert.equal(cat.effects[37].short, 'HLPF');
assert.ok(!cat.picker.flat().includes(38) && !cat.picker.flat().includes(57));
// what a block's answer says
assert.equal(oldPair(0, 1), true); assert.equal(oldPair(0, 2), false); assert.equal(oldPair(37, 3), true); assert.equal(oldPair(37, 6), false);
assert.equal(oldPair(38, 3), true); assert.equal(oldPair(57, 2), true); assert.equal(oldPair(9, 3), null);
// an earlier pedal: GAIN is 0..100 again, the four effects are offered, and back
assert.equal(useOldPairs(cat, null), false); assert.equal(useOldPairs(cat, false), false);
assert.equal(useOldPairs(cat, true), true); assert.equal(useOldPairs(cat, true), false); assert.ok(isOld(cat));
assert.deepEqual([cat.effects[0].params.length, cat.effects[0].params[0].max, cat.effects[37].params.length], [1, 100, 3]);
for (const t of [0, 37, 38, 57]) assert.equal(cat.picker.flat().filter(x => x === t).length, 1, `type ${t} offered once`);
assert.equal(useOldPairs(cat, false), true); assert.deepEqual(cat, fresh);
// blocks of earlier presets, as the pedal with the merged effects plays them
const human = (t, v) => { const b = playedBlock(t, v); return [b.type, ...storedValuesToHuman(b.type, b.values)]; };
assert.deepEqual(human(0, [1]), [0, 0, 0]); assert.deepEqual(human(0, [2]), [0, 60, 0]); assert.deepEqual(human(0, [0]), [0, -240, 0]);
assert.deepEqual(human(0, [-6, 1]), [0, -60, 1]); assert.deepEqual(human(57, [6, 1]), [0, 60, 1]);
assert.deepEqual(human(37, [120, 0.71, 1]), [37, 120, 71, 18000, 71, 1, 1]);
assert.deepEqual(human(38, [5000, 1, 1]), [37, 20, 71, 5000, 100, 0, 1]);
assert.deepEqual(human(9, [10, 20, 30]), [9, 10, 20, 30]);
// BREAK and MOUSE: the switch shows only on a pedal that has it, and comes back for the next one
for (const t of [12, 15]) {
  assert.equal(cat.effects[t].params.length, 5); assert.equal(fitSwitch(cat, t, 5), false);
  assert.equal(fitSwitch(cat, t, 3), true); assert.equal(fitSwitch(cat, t, 3), false); assert.equal(cat.effects[t].params.length, 3);
  assert.equal(fitSwitch(cat, t, 0), false); assert.equal(fitSwitch(cat, t, 2), false);
  assert.equal(fitSwitch(cat, t, 4), true); assert.equal(cat.effects[t].params.length, 4); assert.ok(cat.effects[t].params[3].labels);
}
// INSTR (GTR / BASS): hidden on a pedal whose blocks answer without it, back for the next one
assert.equal(fitSwitch(cat, 9, 4), true); assert.equal(cat.effects[9].params.length, 4); assert.equal(fitSwitch(cat, 9, 5), true);
assert.equal(cat.effects[9].params.at(-1).name, 'INSTR'); assert.equal(fitSwitch(cat, 88, 5), true); assert.equal(cat.effects[88].params.length, 5);
wholeCatalog(cat); assert.deepEqual(cat, fresh); assert.equal(fitSwitch(cat, 9, 3), false); assert.equal(fitSwitch(cat, 1, 0), false);
console.log('gain and filter variants ok');
