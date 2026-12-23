// Skin · Frost free chain: effects inserted anywhere (a free block loaded, then moved into place), blocks moved among the
// loaded effects only, and the insert undone/redone as one step. Stub DOM and stub pedal calls: host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
globalThis.fetch = async () => ({ json: async () => catalog });
globalThis.document = { documentElement: { dataset: { skin: 'frost' } }, addEventListener() {}, getElementById: () => null };
const { LiveView, loadCatalog } = await import('../../web/live.js?v=1.19.0');
await loadCatalog();
const ids = Object.keys(catalog.effects).map(Number).filter(t => t !== 255 && catalog.effects[t].params);
const [A, B, C, X] = ids, E = 255;

function view(types, order = types.map((_, i) => i)) {
  const sent = [], refused = [];
  const v = Object.create(LiveView.prototype);
  Object.assign(v, {
    chainState: { types: [...types], order: [...order], editable: true }, selected: order[0], pending: new Map(), hist: { undo: [], redo: [] },
    ui: { refused: t => refused.push(t) }, act: async fn => fn(), emitHistory() {}, select: async s => { v.selected = s; },
    live: {
      setType: async (s, t) => { sent.push(['type', s, t]); v.chainState.types[s] = t; return true; },
      setOrder: async o => { sent.push(['order', o]); v.chainState.order = [...o]; return true; },
    },
  });
  return { v, sent, refused };
}

// The blocks shown are the loaded effects in signal order; empty blocks are left out wherever they sit.
{
  const { v } = view([A, E, B, E, C, E, E, E, E]);
  assert.deepEqual(v.filledOrder(), [0, 2, 4]);
}
// Insert between the first and second effect: the first free block is loaded, then put in that place; the loaded blocks close up.
{
  const { v, sent } = view([A, E, B, E, C, E, E, E, E]);
  assert.equal(await v.insertAt(X, 1), true);
  assert.deepEqual(sent, [['type', 1, X], ['order', [0, 1, 2, 4, 3, 5, 6, 7, 8]]]);
  assert.equal(v.selected, 1, 'the new block is selected');
  assert.deepEqual(v.hist.undo.at(-1), { ...v.hist.undo.at(-1), kind: 'insert', s: 1, type: X, from: [0, 1, 2, 3, 4, 5, 6, 7, 8], to: [0, 1, 2, 4, 3, 5, 6, 7, 8] });
  // undo empties the block and puts the old order back; redo loads it again and moves it into place
  sent.length = 0;
  assert.equal(await v.undo(), true);
  assert.deepEqual(sent, [['type', 1, E], ['order', [0, 1, 2, 3, 4, 5, 6, 7, 8]]]);
  sent.length = 0;
  assert.equal(await v.redo(), true);
  assert.deepEqual(sent, [['type', 1, X], ['order', [0, 1, 2, 4, 3, 5, 6, 7, 8]]]);
}
// Before the first effect and after the last one.
{
  const { v, sent } = view([A, B, E, E, E, E]);
  await v.insertAt(X, 0);
  assert.deepEqual(sent.at(-1), ['order', [2, 0, 1, 3, 4, 5]]);
  const w = view([A, B, E, E, E, E]);
  await w.v.insertAt(X, 2);
  assert.deepEqual(w.sent, [['type', 2, X]], 'already in place: no order change is sent');
  assert.equal(w.v.hist.undo.at(-1).kind, 'insert');
}
// An empty chain: the first effect goes into the first block.
{
  const { v, sent } = view([E, E, E, E, E, E, E, E, E]);
  await v.insertAt(A, 0);
  assert.deepEqual(sent, [['type', 0, A]]);
}
// Every block in use: nothing is sent and the player is told to replace or remove one.
{
  const { v, sent, refused } = view([A, B, C, A, B, C]);
  assert.equal(await v.insertAt(X, 1), false);
  assert.deepEqual(sent, []); assert.match(refused[0], /All 6 blocks are in use/);
}
// The pedal refuses the effect (DSP LIMIT): no order is sent and nothing is recorded.
{
  const { v, sent } = view([A, E, E]);
  v.live.setType = async (s, t) => { sent.push(['type', s, t]); return false; };
  assert.equal(await v.insertAt(X, 0), false);
  assert.deepEqual(sent, [['type', 1, X]]); assert.equal(v.hist.undo.length, 0);
}
// The effect is accepted but the order is not: it stays (recorded as a type change) and the player is told.
{
  const { v, refused } = view([A, E, E]);
  v.live.setOrder = async () => false;
  assert.equal(await v.insertAt(X, 0), true);
  assert.equal(v.hist.undo.at(-1).kind, 'type'); assert.match(refused[0], /did not move it into place/);
}
// A busy pedal: refused before anything is sent.
{
  const { v, sent, refused } = view([A, E, E]);
  v.chainState.editable = false;
  assert.equal(await v.insertAt(X, 0), false); assert.deepEqual(sent, []); assert.equal(refused.length, 1);
}
// Moving a block to a gap counts gaps among the loaded effects; the free blocks follow them.
{
  const { v, sent } = view([A, E, B, C, E, E]);
  v.sendOrder = (s, o) => sent.push(['order', o]);
  v.placeAt(0, 3);   // after C
  assert.deepEqual(sent.at(-1), ['order', [2, 3, 0, 1, 4, 5]]);
  v.placeAt(3, 0);   // C first
  assert.deepEqual(sent.at(-1), ['order', [3, 0, 2, 1, 4, 5]]);
}
// The panel's arrows and Alt+arrow step past the neighbouring effect, not a hidden empty block.
{
  const { v } = view([A, E, B]), moves = [];
  v.moveTo = (s, p) => moves.push([s, p]);
  v.nudge(2, -1); v.nudge(0, 1); v.nudge(0, -1);
  assert.deepEqual(moves, [[2, 0], [0, 2]]);
}
console.log('live free chain ok');
