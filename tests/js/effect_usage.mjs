// Effect usage (web/effect_usage.js): counting the effects of the presets on the pedal. Host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { effectUsage, presetBlocks, pickable, usageCsv } from '../../web/effect_usage.js?v=1.19.0';
import { buildPresetRecord } from '../../web/demo_store.js?v=1.19.0';
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
const E = 255;
const rec = (name, types, enabled, values = types.map(() => [])) =>
  buildPresetRecord(name, { types, enabled, values, order: types.map((_, i) => i), cabs: types.map(() => 0) });

// three presets: NOISE GATE (1) in all three, GAIN BOOST (0) twice in one preset and off, a nine-slot record
const presets = [
  presetBlocks(0, rec('CLEAN', [1, 45, 3, E, 22, 19], [1, 1, 1, 0, 1, 1])),
  presetBlocks(4, rec('LEAD', [1, 0, 0, 51, 3, 19], [1, 0, 0, 1, 1, 0])),
  presetBlocks(9, rec('NINE', [1, 45, 3, E, E, E, E, 19, E], [0, 1, 1, 0, 0, 0, 0, 1, 0])),
];
assert.deepEqual(presets[0], { slot: 0, name: 'CLEAN', types: [1, 45, 3, E, 22, 19], enabled: [1, 1, 1, 0, 1, 1] });
assert.equal(presets[2].types.length, 9);

const u = effectUsage(catalog, presets);
assert.equal(u.presets, 3);
const by = t => u.effects.find(e => e.type === t);
assert.deepEqual([by(1).presets, by(1).on, by(1).blocks], [3, 2, 3]);              // switched off in NINE
assert.deepEqual([by(0).presets, by(0).on, by(0).blocks], [1, 0, 2]);              // two blocks, one preset, never on
assert.deepEqual(by(0).uses, [{ slot: 4, name: 'LEAD', on: false }]);
assert.deepEqual(by(19).uses.map(x => [x.slot, x.on]), [[0, true], [4, false], [9, true]]);
assert.equal(by(1).name, catalog.effects[1].name);
// most used first: the three-preset effects, then the two-preset ones, then the rest
assert.deepEqual(u.effects.slice(0, 3).map(e => e.presets), [3, 3, 3]);
assert.ok(u.effects.every((e, i, a) => i === 0 || a[i - 1].presets >= e.presets));
// nothing found is also "unused", and together they are every pickable effect
const all = pickable(catalog);
assert.ok(!all.includes(E));
assert.equal(u.effects.length + u.unused.length, all.length);
assert.ok(!u.unused.some(e => [0, 1, 3, 19, 22, 45, 51].includes(e.type)));
// families: totals add up to the pickable effects
assert.equal(u.categories.reduce((n, f) => n + f.total, 0), all.length);
const utility = u.categories[catalog.effects[1].category];
assert.ok(utility.used >= 2 && utility.presets === 3);

// only blocks switched on: GAIN BOOST drops out, NOISE GATE counts twice
const on = effectUsage(catalog, presets, { onlyOn: true });
assert.equal(on.effects.find(e => e.type === 0), undefined);
assert.ok(on.unused.some(e => e.type === 0));
assert.equal(on.effects.find(e => e.type === 1).presets, 2);

// an earlier preset's merged effect counts as what the pedal plays (gain_filters.js playedBlock: 57 -> GAIN BOOST)
const old = presetBlocks(1, rec('OLD', [57, E, E, E, E, E], [1, 0, 0, 0, 0, 0], [[0, 0], [], [], [], [], []]));
assert.equal(old.types[0], 0);

// no presets
const none = effectUsage(catalog, []);
assert.equal(none.presets, 0); assert.equal(none.effects.length, 0); assert.equal(none.unused.length, all.length);

// CSV: a header, one row per effect, names with commas quoted
const csv = usageCsv(u, catalog).trim().split('\n');
assert.equal(csv[0], 'effect,family,presets,switched on,blocks,preset slots');
assert.equal(csv.length, 1 + all.length);
assert.ok(csv.some(l => l.endsWith(',3,2,3,01 05 10')));
assert.equal(usageCsv({ effects: [{ name: 'A, "B"', category: 0, presets: 1, on: 1, blocks: 1, uses: [{ slot: 0 }] }], unused: [] }, catalog).split('\n')[1], `"A, ""B""",${catalog.categories[0]},1,1,1,01`);
console.log(`effect usage: ${u.effects.length} found, ${u.unused.length} unused of ${all.length}; checks passed`);
