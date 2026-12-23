import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { paramCC, paramOf, toMessage, actionBytes, actionOf } from '../../web/chocolate.js?v=1.19.0';
import { buildPresetRecord, readPresetRecord } from '../../web/demo_store.js?v=1.19.0';
import { convertPreset, storageLayout, recordSlots, recordStride } from '../../web/store.js?v=1.19.0';
import { simulatedPedal } from '../../web/sim.js?v=1.19.0';
import { LiveChain } from '../../web/live.js?v=1.19.0';

assert.equal(paramCC(2, 3), 22);
assert.deepEqual(toMessage({ kind: 'bypass', on: true }), { channel: 1, type: 1, d1: 0, d2: 127 });
assert.deepEqual(actionBytes({ kind: 'bypass', mode: 'toggle' }), [3, 0, 0, 0]);
assert.deepEqual(actionOf([3, 0, 0, 0]), { kind: 'bypass', mode: 'toggle' });
assert.deepEqual(actionOf([1, 114, 127, 0]), { kind: 'midi', type: 1, d1: 114, d2: 127 });
for (let block = 1; block <= 9; block++) {
  assert.equal(toMessage({ kind: 'block', block, on: true }).d1, block);
  const toggle = { kind: 'block', block, mode: 'toggle' };
  assert.deepEqual(actionBytes(toggle), [3, block, 0, 0]);
  assert.deepEqual(actionOf(actionBytes(toggle)), toggle);
  for (let knob = 1; knob <= 10; knob++) {
    const cc = 10 * block + knob - 1;
    assert.equal(paramCC(block, knob), cc);
    assert.deepEqual(paramOf(cc), { block, knob });
    const action = { kind: 'param', block, knob, value: 42, value2: 127 };
    assert.deepEqual(actionOf(actionBytes(action)), action);
  }
}
for (const cc of [0, 8, 9, 100, 101, 127]) assert.equal(paramOf(cc), null);
assert.deepEqual(storageLayout(4).groups.pst, { firm: 0x54535046, prefix: 'psx-', files: 7, slots: 9, size: 436 });
const chain = { types: [31, ...Array(8).fill(255)], enabled: [1, ...Array(8).fill(0)],
  order: Array.from({ length: 9 }, (_, i) => i), values: [Array.from({ length: 10 }, (_, i) => i), ...Array.from({ length: 8 }, () => [])] };
const record = buildPresetRecord('TEN', chain);
assert.equal(record.length, 436); assert.equal(record[2], 3); assert.equal(recordSlots(record), 9); assert.equal(recordStride(record), 44);
assert.deepEqual(readPresetRecord(record).values, chain.values);
assert.deepEqual(convertPreset(record, 9, 10), record);
assert.throws(() => convertPreset(record, 9, 8), /ten parameters/);
assert.throws(() => convertPreset(record, 6, 8), /ten parameters/);
const legacy = buildPresetRecord('EIGHT', { ...chain, types: [36, ...Array(5).fill(255)], enabled: chain.enabled.slice(0, 6),
  order: chain.order.slice(0, 6), values: [chain.values[0].slice(0, 8), [], [], [], [], []] });
const upgraded = convertPreset(legacy, 9, 10);
assert.deepEqual(readPresetRecord(upgraded).values[0], chain.values[0].slice(0, 8));
assert.deepEqual(convertPreset(upgraded, 6, 8), legacy);
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
assert.deepEqual(catalog.effects[31].params.map(p => p.name), ['62.5','125','250','500','1K','2K','4K','8K','16K','LEVEL']);
assert.equal(catalog.effects[31].short, 'EQ-9');
assert.equal(Object.values(catalog.effects).some(e => e.short === 'EQ-7'), false);
const pedal = simulatedPedal(catalog);
await pedal.ask([0x7e, 0x17, 0, 31]);
await pedal.ask([0x7e, 0x18]); await pedal.ask([0x7e, 0x18]);
await pedal.ask([0x7e, 0x15, 0, 9, 100, 0]);
const slot = await new LiveChain(q => pedal.ask(q)).slot(0);
assert.equal(slot.values.length, 10); assert.equal(slot.values[9], 100);
const { isGraphicEq, pedalLayout } = await import('../../web/gear.js?v=1.19.0');
assert.equal(isGraphicEq(catalog.effects[31]), true);
assert.equal(pedalLayout(catalog.effects[31]).sliders.length, 10);
console.log('Ten-parameter addressing, records, legacy conversion and live replies passed');
