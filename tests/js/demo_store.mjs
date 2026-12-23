// Demo preset store and the simulated pedal's preset recall / save (7E 1C, 1D, 20). Host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { DemoStore, buildPresetRecord, readPresetRecord } from '../../web/demo_store.js?v=1.18.19';
import { simulatedPedal } from '../../web/sim.js?v=1.18.19';
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
const store = new DemoStore(catalog);
// seeds
const list = await store.presets();
assert.deepEqual(Object.keys(list).map(Number), [0, 1, 2, 3, 4, 5, 6, 7]);
assert.equal(list[0].name, 'CLEAN SPARKLE'); assert.equal(list[7].name, 'ACOUSTIC SHEEN');
for (let i = 0; i < 8; i++) assert.equal((await store.presetGet(i)).length, 436);   // nine-slot (version 2) records, like the demo pedal
assert.equal(readPresetRecord(await store.presetGet(0)).types.length, 9);
assert.equal(await store.presetGet(8), null);
// round trip
const chain = { types: [1, 3, 45, 255, 22, 19], enabled: [1, 0, 1, 0, 1, 1], values: [[30], [], [32, 62, 60], [], [40], [22, 2]], order: [2, 0, 1, 5, 4, 3], cabs: [0, 0, 0, 0, 0, 0] };
const back = readPresetRecord(buildPresetRecord('ROUND TRIP', chain));
assert.equal(back.name, 'ROUND TRIP'); assert.deepEqual(back.types, chain.types); assert.deepEqual(back.enabled, chain.enabled);
assert.deepEqual(back.values, chain.values); assert.deepEqual(back.order, chain.order);
assert.equal(buildPresetRecord('SIX', chain).length, 264);   // six blocks still make a version-1 record
const nine = { types: [...chain.types, 255, 31, 255], enabled: [...chain.enabled, 0, 1, 0], values: [...chain.values, [], [10], []], order: [8, ...chain.order, 6, 7], cabs: Array(9).fill(0) };
const back9 = readPresetRecord(buildPresetRecord('NINE', nine));
assert.deepEqual(back9.types, nine.types); assert.deepEqual(back9.order, nine.order); assert.deepEqual(back9.values, nine.values);
const ir9 = readPresetRecord(buildPresetRecord('CAB', { ...nine, types: [3, ...nine.types.slice(1)], cabs: [42, 0, 0, 0, 0, 0, 0, 0, 0] }));
assert.equal(ir9.cabs[0], 42);   // CAB 42 is the last of the 42 IR slots on nine-slot pedals
assert.throws(() => readPresetRecord(new Uint8Array(264)));   // not a preset
// saving changes what presetGet returns
const before = await store.presetGet(2);
await store.presetPut(2, buildPresetRecord('CHANGED', chain));
const after = await store.presetGet(2);
assert.notDeepEqual([...before], [...after]); assert.equal(readPresetRecord(after).name, 'CHANGED');
const copy = await store.presetGet(2); copy[0] = 0; assert.equal((await store.presetGet(2))[0], 0x46);   // copies, not references
// simulated pedal
const sim = simulatedPedal(catalog, new DemoStore(catalog));
const q = (...b) => sim.ask(b);
const st = await q(0x7e, 0x1c); assert.equal(st.length, 10); assert.equal(st[2], 1); assert.equal(st[3], 0);
const seed = readPresetRecord(await new DemoStore(catalog).presetGet(4));
assert.deepEqual([...(await q(0x7e, 0x1d, 4)).subarray(0, 3)], [0x7e, 0x1d, 1]);
assert.equal((await q(0x7e, 0x1c))[3], 4);
for (let s = 0; s < 9; s++) {
  const r = await q(0x7e, 0x14, s);
  assert.equal(r[4], seed.types[s]); assert.equal(r[5], seed.enabled[s]);
  for (let k = 0; k < r[7]; k++) assert.equal(((r[8 + 2 * k] | (r[9 + 2 * k] << 8)) << 16) >> 16, seed.values[s][k]);
}
assert.equal((await q(0x7e, 0x1d, 30))[2], 1);   // an empty place: an empty chain
assert.equal((await q(0x7e, 0x1c))[3], 30); assert.deepEqual([...(await q(0x7e, 0x18)).subarray(3, 12)], Array(9).fill(255));
await q(0x7e, 0x1d, 4); assert.equal((await q(0x7e, 0x14, 0))[4], seed.types[0]);
// save writes back
await q(0x7e, 0x16, 0, 0);
const name = [...new TextEncoder().encode('SAVED ONE')];
assert.equal((await q(0x7e, 0x20, 9, ...name))[2], 1);
await q(0x7e, 0x1d, 0); await q(0x7e, 0x1d, 9);
assert.equal((await q(0x7e, 0x14, 0))[5], 0);
assert.equal((await q(0x7e, 0x14, 0))[4], seed.types[0]);
assert.equal((await q(0x7e, 0x20, 60, ...name))[2], 0);
// a six-slot record (an older demo or a six-slot pedal's preset) loads with blocks 7 to 9 empty
const six = new DemoStore(catalog); six.put(20, buildPresetRecord('SIX SLOT', chain));
const sim6 = simulatedPedal(catalog, six), c6 = (await sim6.ask([0x7e, 0x1d, 20]), await sim6.ask([0x7e, 0x18]));
assert.deepEqual([...c6.slice(3, 12)], [...chain.types, 255, 255, 255]); assert.deepEqual([...c6.slice(12, 21)], [...chain.order, 6, 7, 8]);
// without a store: as before
const plain = simulatedPedal(catalog);
assert.equal(await plain.ask([0x7e, 0x1c]), null); assert.equal(await plain.ask([0x7e, 0x1d, 0]), null);
assert.deepEqual([...await plain.ask([0x7e, 0x20, 1, 65])], [0x7e, 0x20, 0]);
assert.equal((await plain.ask([0x7e, 0x14, 0]))[4], 34);
console.log('demo store checks passed');
