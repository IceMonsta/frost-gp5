// Replacing a block (LiveChain.setType, 7E 17 then 7E 18 until the chain reads ready): a reply lost on the link
// (Bluetooth drops one now and then; each costs the full reply time-out) must not turn into "the pedal did not accept
// that effect" when the pedal did take it, and a refusal says its real cause (LiveChain.why). Host evidence only.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
const catalog = JSON.parse(readFileSync(new URL('../../web/effects.json', import.meta.url)));
globalThis.fetch = async () => ({ json: async () => catalog });
globalThis.document = { documentElement: { dataset: {} }, addEventListener() {}, getElementById: () => null };
const { LiveChain, LiveView, typeRefusalText } = await import('../../web/live.js?v=1.19.0');

const N = 9, E = 255, sleep = ms => new Promise(r => setTimeout(r, ms));
/** A pedal with an empty chain. lose(q, i) -> true drops the i-th reply to q (after `cost` ms, as a time-out would).
 *  The route takes `rebuild` answered polls; refuse: 0 none, 1 CHAIN TOO BIG, 2 DSP LIMIT; busy: polls that read not editable
 *  before 7E 17 is taken (7E 17 answers 0 meanwhile). */
function pedal({ lose = () => false, cost = 30, rebuild = 2, refuse = 0, inUse = false, busy = 0, never = false } = {}) {
  const types = Array(N).fill(E), st = { refusals: 7, refused: 0, rebuilding: 0, busy, asked: [], sent: 0 };
  const chain = () => {
    const editable = !st.busy && !st.rebuilding && !never, r = [0x7e, 0x18, 1, ...types, ...types.map((_, i) => i), ...Array(N).fill(0), 1, 0, 0, 0, editable ? 1 : 0, st.refusals, st.refused];
    if (st.busy) st.busy--;
    if (st.rebuilding && !--st.rebuilding && st.want != null) {
      if (refuse || inUse) { st.refusals++; st.refused = refuse; } else types[st.want.s] = st.want.t;   // inUse: MEMORY IN USE (error 6, code 0)
      st.want = null;
    }
    return Uint8Array.from(r);
  };
  const ask = async q => {
    const i = st.asked.filter(x => x === q[1]).length; st.asked.push(q[1]);
    let reply;
    if (q[1] === 0x18) reply = chain();
    else if (q[1] === 0x17) {
      const ok = !st.busy && !st.rebuilding && !never;
      if (ok) { st.sent++; st.want = { s: q[2], t: q[3] }; st.rebuilding = rebuild; }
      reply = Uint8Array.from([0x7e, 0x17, ok ? 1 : 0]);
    }
    if (lose(q[1], i)) { await sleep(cost); return null; }
    return reply;
  };
  const live = new LiveChain(ask);
  return { live, st, types };
}
const fast = { delay: async () => {} };

// 1. Plain USB: an empty chain takes the effect.
{ const { live, types } = pedal(); assert.equal(await live.setType(0, 34, fast), true); assert.equal(types[0], 34); assert.equal(live.why, null); }

// 2. The 7E 17 reply is lost but the pedal took the effect: read the chain, do not report a refusal, do not send it twice.
{ const { live, st, types } = pedal({ lose: (c, i) => c === 0x17 && i === 0 });
  assert.equal(await live.setType(0, 34, fast), true); assert.equal(types[0], 34); assert.equal(st.sent, 1); }

// 3. A chain read lost on the link costs longer than the whole wait used to (Bluetooth: 4 s against 3 s): still confirmed.
{ const { live } = pedal({ lose: (c, i) => c === 0x18 && i === 1, cost: 80 });
  assert.equal(await live.setType(0, 34, { timeout: 50, delay: async () => {} }), true); }

// 4. The pedal is busy for a moment (7E 17 answers 0): wait until the chain reads editable, then send it again.
{ const { live, st, types } = pedal({ busy: 3 });
  assert.equal(await live.setType(0, 34, fast), true); assert.equal(types[0], 34); assert.equal(st.sent, 1); }

// 5. DSP LIMIT and CHAIN TOO BIG: false, with the cause.
for (const [refuse, why] of [[2, 'limit'], [1, 'memory']]) {
  const { live, types } = pedal({ refuse });
  assert.equal(await live.setType(0, 34, fast), false); assert.equal(live.why, why); assert.equal(types[0], E);
}
// 2026-12-20: MEMORY IN USE (a block holds the delay memory): the counter moves with no code. Not 'other'.
{ const { live, types } = pedal({ inUse: true });
  assert.equal(await live.setType(0, 34, fast), false); assert.equal(live.why, 'shared'); assert.equal(types[0], E); }

// 6. Still busy when the wait runs out: 'busy'. Every reply lost: 'link', bounded.
{ const { live } = pedal({ never: true }); assert.equal(await live.setType(0, 34, { timeout: 30, delay: () => sleep(5) }), false); assert.equal(live.why, 'busy'); }
{ const { live } = pedal({ lose: () => true, cost: 5 }); const t0 = Date.now();
  assert.equal(await live.setType(0, 34, { timeout: 30, delay: () => sleep(5) }), false); assert.equal(live.why, 'link'); assert.ok(Date.now() - t0 < 1000); }

// 7. The messages say the cause; the old catch-all text is gone.
const texts = ['busy', 'limit', 'memory', 'shared', 'link', 'other', null].map(typeRefusalText);
assert.equal(new Set(texts).size, 7);
for (const t of texts) assert.ok(t && !/chain would not fit\)/.test(t), t);
assert.match(typeRefusalText('limit'), /DSP LIMIT/); assert.match(typeRefusalText('memory'), /CHAIN TOO BIG/); assert.match(typeRefusalText('shared'), /MEMORY IN USE/);
assert.match(typeRefusalText('link'), /did not answer|reply/i);
// act() shows the cause the pedal gave when the caller has no reason of its own.
{ const shown = []; const v = Object.create(LiveView.prototype);
  const live = { why: 'old', chain: async () => null }, fail = why => async () => { live.why = why; return false; };
  Object.assign(v, { live, ui: { refused: t => shown.push(t), edited() {} } });
  assert.equal(await v.act(fail('link'), 'effect'), false); assert.deepEqual(shown, [typeRefusalText('link')]);
  shown.length = 0; await v.act(fail('link'), 'effect', false, 'estimate'); assert.deepEqual(shown, [typeRefusalText('link')]);   // a lost link is not a DSP estimate
  shown.length = 0; await v.act(fail('limit'), 'effect', false, 'estimate'); assert.deepEqual(shown, ['estimate']);              // the page's estimate says more
  shown.length = 0; await v.act(async () => false, 'effect'); assert.deepEqual(shown, [typeRefusalText(null)]); }                  // a stale cause is cleared

// Every new text has its Spanish and Portuguese.
for (const lang of ['es', 'pt-BR']) {
  const src = readFileSync(new URL(`../../web/lang/${lang}.js`, import.meta.url), 'utf8');
  for (const t of texts) assert.ok(src.includes(JSON.stringify(t)) || src.includes(`'${t.replace(/'/g, "\\'")}'`), `${lang}: ${t}`);
}
console.log('effect replacement over a lossy link passed');
