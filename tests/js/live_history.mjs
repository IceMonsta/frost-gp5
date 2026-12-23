// LiveView undo / redo history, driven with stub DOM and stub pedal calls. Host evidence only.
import assert from 'node:assert/strict';
const el = () => ({ addEventListener() {}, getElementById() { return null; }, textContent: '' });
globalThis.document = { addEventListener() {}, getElementById: () => el() };
const { LiveView } = await import('../../web/live.js?v=1.19.0');
const v = new LiveView(el(), el(), {});
const events = []; v.addEventListener('history', e => events.push({ ...e.detail }));
assert.equal(v.canUndo, false);
const clock = { t: 1000 }; const realNow = Date.now; Date.now = () => clock.t;
try {
  v.record({ kind: 'param', s: 1, p: 0, from: 10, to: 20 });
  clock.t += 500; v.record({ kind: 'param', s: 1, p: 0, from: 20, to: 30 });
  assert.equal(v.hist.undo.length, 1); assert.deepEqual([v.hist.undo[0].from, v.hist.undo[0].to], [10, 30]);   // merged
  clock.t += 500; v.record({ kind: 'param', s: 1, p: 0, from: 30, to: 10 });   // 500 ms after the last turn: merged, back to the start
  assert.equal(v.hist.undo.length, 0);
  v.record({ kind: 'param', s: 1, p: 0, from: 10, to: 20 });
  clock.t += 1500; v.record({ kind: 'param', s: 1, p: 0, from: 20, to: 25 }); assert.equal(v.hist.undo.length, 2);   // > 1 s
  v.record({ kind: 'param', s: 1, p: 1, from: 1, to: 2 }); assert.equal(v.hist.undo.length, 3);   // other control
  v.record({ kind: 'param', s: 2, p: 1, from: 1, to: 2 }); assert.equal(v.hist.undo.length, 4);   // other slot
  v.record({ kind: 'type', s: 2, p: 0, from: 3, to: 4 }); v.record({ kind: 'type', s: 2, p: 0, from: 4, to: 5 }); assert.equal(v.hist.undo.length, 6);   // types never merge
  assert.equal(v.canUndo, true); assert.equal(v.canRedo, false);
  assert.ok(events.length >= 1 && events.at(-1).canUndo === true);
  v.clearHistory(); assert.equal(v.canUndo, false); assert.equal(events.at(-1).canUndo, false);
  const n = events.length; v.clearHistory(); assert.equal(events.length, n);   // nothing to clear: no event

  // undo sends the inverse, redo re-applies
  const sent = [];
  Object.assign(v, { live: { setOrder: async o => (sent.push(['order', o]), true), setType: async (s, t) => (sent.push(['type', s, t]), true) }, chainState: { editable: true },
    act: async fn => fn(), select: async s => { v.selected = s; }, queue: (s, p, val) => sent.push(['param', s, p, val]), toggle: async (s, on) => (sent.push(['switch', s, on]), true) });
  v.record({ kind: 'param', s: 1, p: 2, from: 5, to: 9 });
  v.record({ kind: 'switch', s: 1, p: 0, from: true, to: false });
  v.record({ kind: 'type', s: 3, p: 0, from: 3, to: 7 });
  v.record({ kind: 'order', s: 0, p: 0, from: [0, 1, 2, 3, 4, 5], to: [1, 0, 2, 3, 4, 5] });
  assert.equal(await v.undo(), true); assert.deepEqual(sent.at(-1), ['order', [0, 1, 2, 3, 4, 5]]); assert.equal(v.canRedo, true);
  assert.equal(await v.undo(), true); assert.deepEqual(sent.at(-1), ['type', 3, 3]);
  assert.equal(await v.undo(), true); assert.deepEqual(sent.at(-1), ['switch', 1, true]);
  assert.equal(await v.undo(), true); assert.deepEqual(sent.at(-1), ['param', 1, 2, 5]);
  assert.equal(v.canUndo, false); assert.equal(await v.undo(), false);
  assert.equal(await v.redo(), true); assert.deepEqual(sent.at(-1), ['param', 1, 2, 9]);
  assert.equal(await v.redo(), true); assert.deepEqual(sent.at(-1), ['switch', 1, false]);
  assert.equal(v.canUndo, true);
  // Exclusive save/read operations pause the view. Keyboard undo/redo must respect that lock too.
  const sentBeforePause = sent.length, undoBeforePause = [...v.hist.undo], redoBeforePause = [...v.hist.redo];
  v.paused = true;
  assert.equal(await v.undo(), false); assert.equal(await v.redo(), false);
  assert.equal(sent.length, sentBeforePause);
  assert.deepEqual(v.hist.undo, undoBeforePause); assert.deepEqual(v.hist.redo, redoBeforePause);
  v.paused = false;
  v.record({ kind: 'type', s: 0, p: 0, from: 1, to: 2 });   // a new edit drops the redo branch
  assert.equal(v.canRedo, false);
  // undo/redo of a type change puts the old effect's knobs and switch back
  v.clearHistory(); sent.length = 0;
  v.vals = { 3: { type: 7, enabled: true, values: [8, 9] } };
  v.live.setType = async (s, t) => (sent.push(['type', s, t]), v.vals[s] = { type: t, enabled: true, values: [0, 0] }, true);   // the pedal resets params; render() re-reads them
  v.record({ kind: 'type', s: 3, p: 0, from: 3, to: 7, before: { type: 3, enabled: false, values: [5, 6] } });
  assert.equal(await v.undo(), true);
  assert.deepEqual(sent, [['type', 3, 3], ['param', 3, 0, 5], ['param', 3, 1, 6], ['switch', 3, false]]);
  sent.length = 0;   // the redo restores what the new effect had
  assert.equal(await v.redo(), true);
  assert.deepEqual(sent, [['type', 3, 7], ['param', 3, 0, 8], ['param', 3, 1, 9]]);   // the new effect was already on after setType
  // toggle() returns false on its guards
  const real = new LiveView(el(), el(), {});
  assert.equal(real.toggle(1, true), false);
  // refused when the pedal cannot be edited
  v.chainState = { editable: false }; assert.equal(await v.undo(), false);
} finally { Date.now = realNow; }
console.log('live history checks passed');
