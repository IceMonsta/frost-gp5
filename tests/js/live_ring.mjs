// 2026-12-20, the delay memory shared by a tail delay and an owner: the page names the block the pedal's MEMORY IN USE
// popup names, says why in words (in every language), and shows a tail delay's TIME past the room as the pedal does
// ("304MAX"). Stub DOM, no pedal: host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
globalThis.fetch = async () => ({ json: async () => catalog });
globalThis.document = { documentElement: { dataset: { skin: 'frost' } }, addEventListener() {}, getElementById: () => null };
const { LiveView, loadCatalog } = await import('../../web/live.js?v=1.19.0');
const { refusal } = await import('../../web/dsp_cost.js?v=1.19.0');
const { makeTranslator } = await import('../../web/i18n.js?v=1.19.0');
await loadCatalog();
const E = 255, id = s => Number(Object.entries(catalog.effects).find(([, e]) => e.short === s)[0]);
const view = (names, vals = {}) => { const v = Object.create(LiveView.prototype), types = [...names.map(id), ...Array(9 - names.length).fill(E)];
  Object.assign(v, { chainState: { types }, vals, selected: names.length }); return v; };
const why = (names, add) => { const v = view(names), s = names.length, no = refusal(catalog, v.chainState.types, {}, s, id(add)); return no && v.refusalText(no, id(add), undefined, s); };

// The words, by case.
assert.match(why(['SHIMMER', 'DIGI'], 'TAPE'), /already holds Shimmer\b.* and Digital Delay, the most it can share\. Replace Digital Delay/i);
assert.match(why(['DIGI'], 'GRAIN'), /same delay memory as Digital Delay\. Two effects share it only as DIGI, TAPE, BBD or PING beside SHIMMER/i);
assert.match(why(['PAD'], 'DIGI'), /same delay memory as Synth Pad/i);
assert.match(why(['SHIMMER', 'DIGI'], 'ANTDLY'), /ANT DELAY and Digital Delay would both play in the free end of the delay memory beside Shimmer/i);
assert.match(why(['SHIMMER', 'ANTDLY'], 'DIGI'), /ANT DELAY and Digital Delay would both play .* Replace Ant Delay to use it/i);
assert.match(why(['ANTDLY'], 'TAPE'), /ANT DELAY uses the free end of the delay memory, and Tape Echo needs all of it\. .* Replace Ant Delay/i, 'the block that fills the tail is named, not ANT DELAY twice');
assert.match(why(['GRAIN'], 'ANTDLY'), /and Granular Delay needs all of it\. .* Replace Granular Delay/i);
assert.equal(why(['SHIMMER'], 'DIGI'), null);

// Every one of them in Spanish and Portuguese: no English left.
const sentences = [why(['SHIMMER', 'DIGI'], 'TAPE'), why(['DIGI'], 'GRAIN'), why(['SHIMMER', 'DIGI'], 'ANTDLY'), why(['ANTDLY'], 'TAPE')];
const v = view(['SHIMMER', 'DIGI'], { 0: { type: id('SHIMMER'), values: [] }, 1: { type: id('DIGI'), values: [50, 30, 320] } });
const cap = v.timeCap(1, 2, 320);
sentences.push(cap.why);
for (const lang of ['es', 'pt-BR']) {
  const t = makeTranslator((await import(`../../web/lang/${lang}.js?v=1.19.0`)).default);
  for (const s of sentences) { const out = t(s); assert.notEqual(out, s, `${lang}: ${s}`); assert.doesNotMatch(out, /Replace|beside|plays at most/, `${lang}: ${out}`); }
}

// TIME past the room: "304 ms MAX" (the pedal: 304MAX; SHIMMER HQ: 165MAX), the knob keeps 320; under it, the value as it is.
assert.deepEqual([cap.text, cap.short], ['304 ms MAX', '304MAX']);
assert.match(cap.why, /^TIME plays at most 304 ms here: beside Shimmer\b.*The knob keeps 320 ms\.$/i);
assert.equal(v.timeCap(1, 2, 304), null, 'at the cap: no MAX');
assert.equal(v.timeCap(1, 0, 320), null, 'another control');
assert.equal(v.timeCap(0, 2, 320), null, 'the owner');
const vb = view(['VERBITY2', 'TAPE'], { 0: { type: id('VERBITY2'), values: [0, 0, 0, 0, 0, 1] }, 1: { type: id('TAPE'), values: [800, 0, 0, 0, 0, 0, 0, 1] } });
assert.equal(vb.timeCap(1, 0, 800), null, 'TAPE STD beside VERBITY2 STD reaches past 800 ms: no MAX');
vb.vals[0].values[5] = 0; vb.vals[1].values[7] = 0;
assert.equal(vb.timeCap(1, 0, 800).short, '70MAX', 'VERBITY2 HQ keeps most of the ring');
// The demo pedal refuses what the delay memory cannot hold, as the pedal does (7E 17 answers 0, the refusal counter moves,
// no DSP LIMIT / CHAIN TOO BIG code), and the page says MEMORY IN USE.
{ const { simulatedPedal } = await import('../../web/sim.js?v=1.19.0');
  const { LiveChain } = await import('../../web/live.js?v=1.19.0');
  const sim = simulatedPedal(catalog), chain = new LiveChain(q => sim.ask(q)), fast = { delay: () => new Promise(r => setTimeout(r, 1)) };
  assert.equal(await chain.setType(6, id('SHIMMER'), fast), true);
  assert.equal(await chain.setType(7, id('DIGI'), fast), true, 'a tail delay beside SHIMMER');
  const before = (await chain.chain()).refusals;
  assert.equal(await chain.setType(8, id('GRAIN'), fast), false); assert.equal(chain.why, 'shared');
  const c = await chain.chain(); assert.equal(c.refusals, (before + 1) & 255); assert.equal(c.refused, 0); assert.equal(c.types[8], E);
  assert.equal(await chain.setType(7, id('TAPE'), fast), true, 'swapping the tail delay'); }
console.log('delay memory sharing on the page passed');
