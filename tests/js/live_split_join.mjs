// SPLIT's two paths joined again (2026-12-16): the first RAINSEL after a SPLIT joins paths A and B, the blocks after it play
// on both. The page names that RAINSEL "Join A+B", finds it by "join", and when one is put after an open SPLIT it sets DRY
// and WET to 100 so joining keeps SPLIT's levels. Stub pedal calls: host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
globalThis.fetch = async () => ({ json: async () => catalog });
globalThis.document = { documentElement: { dataset: { skin: 'frost' } }, addEventListener() {}, getElementById: () => null };
const { LiveView, loadCatalog, splitOpen, joinsSplit } = await import('../../web/live.js?v=1.19.0');
await loadCatalog();
const GAIN = 0, EQ = 2, SPLIT = 84, RAINSEL = 79, E = 255;
assert.equal(catalog.effects[SPLIT].short, 'SPLIT'); assert.equal(catalog.effects[RAINSEL].short, 'RAINSEL');

// Which RAINSEL joins: the first after a SPLIT, in signal order (not slot order); a second SPLIT reopens.
{
  const types = [RAINSEL, SPLIT, EQ, RAINSEL, RAINSEL, E];
  assert.deepEqual(types.map((_, s) => joinsSplit(types, [0, 1, 2, 3, 4, 5], s)), [false, false, false, true, false, false]);
  assert.deepEqual(types.map((_, s) => joinsSplit(types, [3, 1, 2, 0, 4, 5], s)), [true, false, false, false, false, false]);
  const two = [SPLIT, RAINSEL, SPLIT, EQ, RAINSEL];
  assert.deepEqual(two.map((_, s) => joinsSplit(two, [0, 1, 2, 3, 4], s)), [false, true, false, false, true]);
  assert.equal(splitOpen([SPLIT, EQ, E], [0, 1, 2], 2), true);
  assert.equal(splitOpen([SPLIT, RAINSEL, E], [0, 1, 2], 2), false);
  assert.equal(splitOpen([EQ, SPLIT, E], [2, 0, 1], 2), false, 'a block before the SPLIT is not in a path');
}

function view(types, order = types.map((_, i) => i)) {
  const sent = [];
  const v = Object.create(LiveView.prototype);
  Object.assign(v, {
    chainState: { types: [...types], order: [...order], editable: true }, selected: order[0], pending: new Map(), hist: { undo: [], redo: [] },
    vals: types.map(t => ({ type: t, enabled: true, values: (catalog.effects[t]?.params || []).map(p => p.initial) })),
    ui: { refused: t => assert.fail(t) }, act: async fn => fn(), emitHistory() {}, select: async s => { v.selected = s; },
    fxResults: { setAttribute() {}, removeAttribute() {} }, refusalText: () => '',
    queue: (s, p, val, record) => sent.push(['param', s, p, val, record]),
    live: {
      setType: async (s, t) => { sent.push(['type', s, t]); v.chainState.types[s] = t; v.vals[s] = { type: t, enabled: true, values: catalog.effects[t].params.map(p => p.initial) }; return true; },
      setOrder: async o => { sent.push(['order', o]); v.chainState.order = [...o]; return true; },
    },
  });
  return { v, sent };
}
// Inserted after amp B: it joins, DRY and WET go to 100 (not recorded as knob moves: undo takes the whole insert back).
{
  const { v, sent } = view([GAIN, SPLIT, EQ, E, E, E]);
  assert.equal(await v.insertAt(RAINSEL, 3), true);
  assert.deepEqual(sent, [['type', 3, RAINSEL], ['param', 3, 0, 100, false], ['param', 3, 1, 100, false]]);
}
// Inserted before the SPLIT, or with no SPLIT: a plain RAINSEL, its own 50 / 50.
for (const [types, k] of [[[GAIN, SPLIT, EQ, E, E, E], 1], [[GAIN, EQ, E, E], 2]]) {
  const { v, sent } = view(types);
  await v.insertAt(RAINSEL, k);
  assert.equal(sent.filter(x => x[0] === 'param').length, 0, String(types));
}
// After an existing join the next RAINSEL is a plain one; any other effect never gets the levels.
{
  const { v, sent } = view([SPLIT, EQ, RAINSEL, E, E]);
  await v.insertAt(RAINSEL, 3); await v.insertAt(EQ, 1);
  assert.equal(sent.filter(x => x[0] === 'param').length, 0);
}
// Loaded into a block (replacing an effect) after the SPLIT: it joins too.
{
  const { v, sent } = view([GAIN, SPLIT, EQ, GAIN, E]);
  await v.loadInto(3, RAINSEL);
  assert.deepEqual(sent, [['type', 3, RAINSEL], ['param', 3, 0, 100, false], ['param', 3, 1, 100, false]]);
}
// Already at 100: nothing to send.
{
  const { v, sent } = view([SPLIT, EQ, E]);
  v.live.setType = async (s, t) => { sent.push(['type', s, t]); v.chainState.types[s] = t; v.vals[s] = { type: t, enabled: true, values: [100, 100] }; return true; };
  await v.insertAt(RAINSEL, 2);
  assert.deepEqual(sent, [['type', 2, RAINSEL]]);
}
console.log('live_split_join: ok');
