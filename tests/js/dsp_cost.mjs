// The approximate DSP cost of each effect: every effect carries one, QUALITY / MODE costs match the knob's positions,
// and the room left follows the pedal's own admission rules (firmware/protocol/slots.c).
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { addCost, chainCost, costList, costText, loadedCost, percent, refusal, ringAdmits, ringRule, roomFor, CLEARCOAT_48K, RING, tailCap } from '../../web/dsp_cost.js';
const cat = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
const { block, base, limit } = cat.dsp, E = 255;
assert.ok(base > 0 && base < limit && limit < block);
for (const [id, e] of Object.entries(cat.effects)) {
  assert.ok(Number.isInteger(e.load) && e.load > 0 && e.load < block, `${id} ${e.short}`);
  const quality = e.params.findIndex(p => p.name === 'QUALITY');
  if (quality >= 0) assert.equal(e.loadBy?.param, quality, `${e.short}: QUALITY has its costs`);
  if (e.loadBy) assert.equal(e.loadBy.costs.length, e.params[e.loadBy.param].labels.length, e.short);
  assert.match(costText(cat, e), /≈\d+/);
}
const by = s => Object.entries(cat.effects).find(([, e]) => e.short === s);
// STD before HQ whatever the switch's order; a costlier HQ.
assert.match(costText(cat, by('REVERB')[1]), /^STD ≈31% · HQ ≈42%$/);   // pedal-measured 2026-12-17, STD 2026-12-22
assert.match(costText(cat, by('NAM')[1]), /^STD ≈16% · HQ ≈29%$/);   // pedal-measured 2026-12-21
assert.match(costText(cat, by('SPACE')[1]), /^≈11–17% DSP$/);
assert.match(costList(cat, by('SPACE')[1]), /^ROOM ≈11% DSP, HALL/);
// 2026-12-22: WHAMMY by INTERVAL and HARMNY by VOICE; the default is what adding the block costs.
for (const [s, name] of [['WHAMMY', 'INTERVAL'], ['HARMNY', 'VOICE']]) {
  const e = by(s)[1], p = e.params[e.loadBy.param];
  assert.equal(p.name, name);
  assert.equal(e.loadBy.costs[p.initial - p.min], e.load, s);
}
// The chain: the empty board's cost, then each block at its present quality.
const none = Array(9).fill(E), [rt, rev] = by('REVERB'), types = [Number(rt), ...none.slice(1)];
assert.equal(chainCost(cat, none), base);
const std = [...rev.params.map(p => p.initial)], hq = [...std]; hq[rev.loadBy.param] = 1;
assert.equal(chainCost(cat, types, { 0: { type: Number(rt), values: std } }), base + rev.loadBy.costs[0]);
assert.equal(chainCost(cat, types, { 0: { type: Number(rt), values: hq } }), base + rev.loadBy.costs[1]);
assert.equal(chainCost(cat, types, { 0: { type: 4, values: [1] } }), base + rev.load, 'values of another effect are not used');
assert.equal(loadedCost(rev, undefined), rev.load);
// Room: the block being replaced gives its cost back; a NAM is admitted at STANDARD when ENHANCED does not fit.
const [ot, oct] = by('OCTAVE'), [nt, nam] = by('NAM'), full = [Number(ot), ...none.slice(1)];
assert.equal(roomFor(cat, full, {}, 0).left, percent(cat, limit - base));
assert.equal(roomFor(cat, full, {}, 0).fits(ot, oct), true);
assert.equal(roomFor(cat, full, {}, 1).fits(ot, oct), false);
assert.equal(addCost(nt, nam), Math.min(...nam.loadBy.costs));
// One delay-memory effect at a time (DIGI, SHIMMER, REVERSE, LOFI ...), whatever the DSP left; REVERB has its own room.
// 2026-12-20: except a tail delay (DIGI, TAPE, BBD, PING) beside an owner that leaves room (SHIMMER, LOFI ...).
const id = s => Number(by(s)[0]), chain = (...s) => [...s.map(id), ...Array(9 - s.length).fill(E)];
for (const s of ['TAPE', 'BBD', 'PING', 'DELAY', 'DUALECHO', 'TAPESTOP']) assert.deepEqual(refusal(cat, chain('DIGI'), {}, 1, id(s)), { kind: 'shared', with: id('DIGI') }, s);
for (const s of ['REVERSE', 'LOFI', 'DUCKVERB', 'SHIMMER', 'FREEZE', 'PITCHDLY', 'VERBITY2', 'CLEARCOAT']) {
  assert.equal(refusal(cat, chain('DIGI'), {}, 1, id(s)), null, s);
  assert.equal(refusal(cat, chain(s), {}, 1, id('TAPE')), null, s);
  if (s !== 'DUCKVERB') assert.deepEqual(refusal(cat, chain(s), {}, 1, id('DELAY')), { kind: 'shared', with: id(s) }, s);
  // the pedal's MEMORY IN USE popup names the block that cannot share with the new one (editor_client.h editor_holder)
  assert.deepEqual(refusal(cat, chain(s, 'DIGI'), {}, 2, id('PING')), { kind: 'shared', with: id('DIGI') }, s);
  assert.deepEqual(refusal(cat, chain(s, 'DIGI'), {}, 2, id('LOFI')), s === 'DUCKVERB' ? null : { kind: 'shared', with: id(s) }, s);
}
assert.deepEqual(refusal(cat, chain('SHIMMER', 'ANTDLY'), {}, 2, id('DIGI')), { kind: 'tail', with: id('ANTDLY') }, 'no tail delay beside ANT DELAY');
assert.deepEqual(refusal(cat, chain('SHIMMER', 'DIGI'), {}, 2, id('ANTDLY')), { kind: 'tail', with: id('DIGI') }, 'nor ANT DELAY beside a tail delay');
// GRAIN and PAD use the delay memory but neither as a tail delay nor as an owner: alone only.
for (const g of ['GRAIN', 'PAD']) for (const s of ['DIGI', 'TAPE', 'SHIMMER', 'FREEZE', 'VERBITY2', 'GRAIN', 'PAD']) {
  assert.deepEqual(refusal(cat, chain(s), {}, 1, id(g)), { kind: 'shared', with: id(s) }, `${g} beside ${s}`);
  if (s !== g) assert.deepEqual(refusal(cat, chain(g), {}, 1, id(s)), { kind: 'shared', with: id(g) }, `${s} beside ${g}`);
}
for (const g of ['GRAIN', 'PAD']) assert.deepEqual(refusal(cat, chain(g), {}, 1, id('ANTDLY')), { kind: 'tail', with: id(g) }, g);
assert.equal(refusal(cat, chain('GRAIN'), {}, 0, id('PAD')), null, 'replacing one with the other');
assert.equal(refusal(cat, chain('GRAIN', 'SPACE', 'CHORUS'), {}, 3, id('WHAMMY')), null, 'GRAIN, a reverb and two modulation-memory blocks');
// ringAdmits is frost_ring_admits over the catalog's flags: every pair of delay-memory types, as the firmware's tables say.
const ring = Object.entries(cat.effects).filter(([, e]) => e.room === 2 || e.ringTail).map(([t]) => Number(t));
const tails = new Set(['DIGI', 'TAPE', 'BBD', 'PING'].map(id)), owners = new Set(['SHIMMER', 'FREEZE', 'REVERSE', 'LOFI', 'DUCKVERB', 'PITCHDLY', 'VERBITY2', 'CLEARCOAT'].map(id));
for (const a of ring) for (const b of ring) {
  const ant = [a, b].filter(t => t === id('ANTDLY')).length, other = [a, b].find(t => t !== id('ANTDLY'));
  const want = ant === 2 ? false : ant === 1 ? !!cat.effects[other].leavesTail : [a, b].includes(id('DUCKVERB')) || (tails.has(a) && owners.has(b)) || (tails.has(b) && owners.has(a));
  assert.equal(ringAdmits(cat, [a, b]), want, `${cat.effects[a].short} + ${cat.effects[b].short}`);
}
assert.equal(ringAdmits(cat, [id('SHIMMER'), id('DIGI'), id('TAPE')]), false, 'three on the ring');
assert.equal(ringAdmits(cat, [id('SHIMMER'), id('DIGI'), id('ANTDLY')]), false);
assert.deepEqual(refusal(cat, chain('SHIMMER'), {}, 1, id('LOFI')), { kind: 'shared', with: id('SHIMMER') }, 'two owners');
assert.equal(refusal(cat, chain('DIGI'), {}, 0, id('LOFI')), null, 'replacing the delay itself is fine');
assert.equal(refusal(cat, chain('DIGI'), {}, 1, id('SPACE')), null);
// 2026-12-20 (option 2): with no REVERB, SPACE or SPRING, DUCKVERB plays from the reverb memory beside any other delay-memory
// effect, or a pair; a reverb added then is refused (DUCKVERB holds its memory). Beside one tail delay it stays the owner.
for (const s of ['DELAY', 'SHIMMER', 'FREEZE', 'LOFI', 'VERBITY2', 'CLEARCOAT', 'DUALECHO', 'DUCKVERB']) {
  assert.equal(refusal(cat, chain('DUCKVERB'), {}, 1, id(s)), null, s);
  assert.equal(refusal(cat, chain(s), {}, 1, id('DUCKVERB')), null, s);
  assert.deepEqual(refusal(cat, chain('DUCKVERB', s), {}, 2, id('SPACE')), { kind: 'shared', with: id('DUCKVERB') }, s);
  assert.deepEqual(refusal(cat, chain('SPACE', s), {}, 2, id('DUCKVERB')), { kind: 'shared', with: id(s) }, s);
}
assert.equal(refusal(cat, chain('SHIMMER', 'DIGI'), {}, 2, id('DUCKVERB')), null, 'a pair and DUCKVERB');
assert.equal(refusal(cat, chain('DUCKVERB', 'DIGI'), {}, 2, id('SPRING')), null, 'the old pair keeps the reverb memory free');
assert.deepEqual(ringRule(cat, chain('DUCKVERB', 'DIGI')), { ok: true, pair: true, moved: false });
assert.deepEqual(ringRule(cat, chain('DUCKVERB', 'SHIMMER', 'DIGI')), { ok: true, pair: true, moved: true });
// ANT DELAY (109) takes the delay memory's free end: beside SHIMMER and the reverbs that leave it, never beside one that fills it, one at a time.
for (const s of ['SHIMMER', 'FREEZE', 'REVERSE', 'LOFI', 'DUCKVERB', 'PITCHDLY']) {
  assert.equal(refusal(cat, chain(s), {}, 1, id('ANTDLY')), null, s);
  assert.equal(refusal(cat, chain('ANTDLY'), {}, 1, id(s)), null, s);
}
for (const s of ['DIGI', 'TAPE', 'VERBITY2', 'CLEARCOAT']) {
  assert.deepEqual(refusal(cat, chain(s), {}, 1, id('ANTDLY')), { kind: 'tail', with: id(s) }, s);
  assert.deepEqual(refusal(cat, chain('ANTDLY'), {}, 1, id(s)), { kind: 'tail', with: id('ANTDLY') }, s);
}
assert.deepEqual(refusal(cat, chain('SHIMMER', 'ANTDLY'), {}, 2, id('ANTDLY')), { kind: 'shared', with: id('ANTDLY') });
assert.equal(refusal(cat, chain('SHIMMER', 'ANTDLY'), {}, 0, id('LOFI')), null, 'swapping the partner keeps ANT DELAY');
// 2026-12-17: the clean amps' code is 1,600 bytes and the lead amps' 3,472 (was 4,440 for all seven): the full chains use a lead amp
assert.equal(refusal({ ...cat, codePool2: undefined }, chain('UK-800', 'IR', 'OBSESS', 'MOUSE'), {}, 4, id('LOFI'))?.kind, 'memory');
assert.equal(refusal(cat, chain('UK-800', 'NAM', 'OCTAVE', 'MOUSE'), {}, 4, id('LOFI'))?.kind, 'memory', 'both pools full');
assert.equal(refusal(cat, chain('US-DLX', 'US-DBL'), {}, 2, id('CHIME')), null, 'the amp heads share their code');
// The second pool (firmware with codePool2): the same chain fits, but an effect never crosses from one pool to the other.
const two = { ...cat, codePool: 10496, codePool2: 7168 };
assert.equal(refusal(two, chain('UK-800', 'IR', 'OBSESS', 'MOUSE'), {}, 4, id('LOFI')), null);
const sized = (pool, pool2, ...sizes) => ({ rooms: [], codePool: pool, codePool2: pool2, effects: Object.fromEntries(sizes.map((n, i) => [i, { code: [i, n] }])) });
assert.equal(refusal(sized(100, 60, 60, 60, 40), [0, 1, E], {}, 2, 2), null, 'an uneven split that fits');
assert.equal(refusal(sized(100, 60, 70, 70), [0, E], {}, 1, 1)?.kind, 'memory', '140 of 160, but neither fits the second pool');
assert.equal(refusal(sized(100, undefined, 60, 60), [0, E], {}, 1, 1)?.kind, 'memory', 'one pool as before');
// 2026-12-20 (ring parts): a tail delay beside an owner runs a bigger copy of its code (ringCode); alone, its own code.
{ const ring = { rooms: [0, 0, 2], codePool: 100, codePool2: undefined, effects: { 0: { code: [0, 40] }, 1: { room: 2, tailDelay: 1, code: [1, 30], ringCode: ['1r', 50] }, 2: { room: 2, tailOwner: 1, code: [2, 20] } } };
  assert.equal(refusal(ring, [0, E, E], {}, 1, 1), null, 'the delay alone: 40 + 30');
  assert.equal(refusal(ring, [0, 1, E], {}, 2, 2)?.kind, 'memory', 'beside the owner: 40 + 50 + 20');
  assert.equal(refusal({ ...ring, codePool: 110 }, [0, 1, E], {}, 2, 2), null, 'exactly 110'); }
assert.equal(refusal(cat, chain('OCTAVE', 'SPACE'), {}, 2, id('CALI'))?.kind, 'dsp');
{ const e = by('SHIMMER')[1], [c] = e.loadBy.costs;
  assert.equal(costText(cat, { ...e, loadBy: { ...e.loadBy, costs: [c, c] } }), `≈${percent(cat, c)}% DSP`, 'the same cost at both qualities is said once'); }
// A catalog without costs (an older effects.json) shows nothing.
assert.equal(roomFor({ effects: {} }, none, {}, 0), null); assert.equal(costText({ effects: {} }, rev), '');
console.log(`${Object.keys(cat.effects).length} effects carry a DSP cost; limit ${percent(cat, limit)}%`);
// 2026-12-20: a tail delay's TIME beside its owner (slot_editor.h tail_cap_ms, "165MAX" on the pedal). The values are
// engine/metadata.h's own, from a C build of frost_ring_tail_start/_len/_most (all 50 owner, QUALITY and delay cases agreed).
{ const cap = (owner, tail, ov = {}, tv = {}) => tailCap(cat, chain(owner, tail), { 0: { type: id(owner), values: ov }, 1: { type: id(tail), values: tv } }, 1);
  assert.deepEqual(cap('SHIMMER', 'DIGI'), { p: 2, ms: 304, owner: id('SHIMMER') }, 'the pedal shows 304MAX');
  assert.equal(cap('SHIMMER', 'DIGI', { 6: 1 }).ms, 165, 'SHIMMER HQ');
  assert.equal(cap('SHIMMER', 'TAPE').ms, 304);
  assert.equal(cap('SHIMMER', 'TAPE', { 6: 1 }, { 7: 1 }).ms, 331, 'TAPE STD: half the rate, twice the time');
  assert.equal(cap('SHIMMER', 'PING').ms, 152);
  assert.equal(cap('SHIMMER', 'BBD', { 6: 1 }).ms, 92, 'BBD: a power-of-two ring of 2,048 words');
  assert.equal(cap('REVERSE', 'DIGI').ms, 630, 'REVERSE STD');
  assert.equal(cap('REVERSE', 'DIGI', { 4: 1 }).ms, 258, 'REVERSE HQ');
  assert.equal(tailCap(cat, chain('SHIMMER', 'DIGI', 'DUCKVERB'), {}, 1).ms, 304, 'DUCKVERB on the reverb memory leaves the pair alone');
  assert.equal(cap('DUCKVERB', 'DIGI'), null, 'DUCKVERB leaves 17,992 words: no cap under 800 ms');
  assert.equal(cap('LOFI', 'DIGI').ms, 630);
  assert.equal(cap('LOFI', 'BBD'), null, 'BBD reaches its own 300 ms');
  assert.equal(cap('VERBITY2', 'DIGI', { 5: 0 }).ms, 70, 'VERBITY2 HQ');
  assert.equal(cap('VERBITY2', 'DIGI', { 5: 1 }).ms, 605, 'VERBITY2 STD leaves more');
  assert.equal(cap('CLEARCOAT', 'DIGI', { 3: 0 }).ms, 560, 'CLEARCOAT STD');
  assert.equal(cap('CLEARCOAT', 'DIGI', { 3: 1 }).ms, 120, 'CLEARCOAT HQ');
  assert.equal(tailCap(cat, chain('DIGI'), {}, 0), null, 'alone: the whole ring');
  assert.equal(tailCap(cat, chain('SHIMMER', 'DIGI'), {}, 0), null, 'the owner has no cap');
  assert.equal(tailCap(cat, chain('SHIMMER', 'DIGI'), {}, 1).ms, 304, 'values not read yet: the defaults'); }
// The tables follow engine/metadata.h (frost_ring_tail_start, frost_ring_owner_q, frost_ring_tail_time_p, FROST_RING_WORDS).
{ const h = readFileSync(new URL('../../engine/metadata.h', import.meta.url), 'utf8');
  assert.equal(Number(h.match(/#define FROST_RING_WORDS (\d+)u/)[1]), RING.words);
  const body = h.slice(h.indexOf('unsigned frost_ring_room('), h.indexOf('unsigned frost_ring_owner_q('));
  const word = { FROST_SHIMMER: 'SHIMMER', FROST_FREEZE: 'FREEZE', FROST_REVERSE: 'REVERSE', FROST_PITCHDLY: 'PITCHDLY', FROST_LOFI: 'LOFI', FROST_DUCKVERB: 'DUCKVERB', FROST_VERBITY2: 'VERBITY2', FROST_CLEARCOAT: 'CLEARCOAT' };
  const words = v => Number(/^FROST/.test(v) ? h.match(new RegExp(`#define ${v} (\\d+)u`))[1] : v.replace('u', ''));
  let seen = 0;
  for (const m of body.matchAll(/case (FROST_\w+):return FROST_RING_ROOM\((\w+),(\w+),(\d)u\)/g)) {
    const t = id(word[m[1]]), q0 = words(m[2]), q1 = words(m[3]), k = Number(m[4]); seen++;
    if (k === 7) { assert.equal(q0, q1); assert.equal(RING.start[t], q0, m[1]); } else assert.deepEqual(t === 75 ? CLEARCOAT_48K : RING.byQuality[t], [k, q0, q1], m[1]);   // regular Frost's CLEARCOAT keeps its own words
  }
  assert.equal(seen, 8); assert.equal(seen, Object.keys(RING.start).length + Object.keys(RING.byQuality).length);
  assert.match(h, /frost_ring_tail_time_p\(unsigned tail\)\{return tail==FROST_DD3\?2u:0u;\}/);
  assert.deepEqual(Object.keys(RING.tails).map(Number).sort((a, b) => a - b), [...tails].sort((a, b) => a - b));
  for (const t of tails) assert.ok(['TIME', 'RATE'].includes(cat.effects[t].params[RING.tails[t]].name) && cat.effects[t].params[RING.tails[t]].unit === 'MS', cat.effects[t].short);
  for (const [t, e] of Object.entries(cat.effects)) { assert.equal(!!e.tailDelay, tails.has(Number(t)), e.short); assert.equal(!!e.tailOwner, owners.has(Number(t)), e.short); } }
