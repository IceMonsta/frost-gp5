// What each effect costs the pedal's DSP, in the same percent the pedal's screen shows (100 % = one audio block's time).
// The costs come from the firmware's own admission table (engine/load_budget.h) through effects.json: catalog.dsp
// { block, base, limit } and, per effect, `load` (what the pedal counts when it is added) and `loadBy` { param, costs }
// for the effects whose QUALITY or MODE changes the cost. They are approximate: some are emulator estimates.
const EMPTY = 255;
const WORDS = { ENHANCED: 'HQ', STANDARD: 'STD' };

/** Cycles as whole percent of the block; null when the catalog carries no costs. */
export const percent = (catalog, cycles) => catalog?.dsp ? Math.round(cycles * 100 / catalog.dsp.block) : null;
/** The cost of a loaded effect, with its present QUALITY / MODE when `values` is known. */
export function loadedCost(eff, values) {
  if (!eff) return 0;
  if (eff.shaped && values && eff.flat.some(([p, lo, hi]) => values[p] < lo || values[p] > hi)) return eff.shaped;
  const v = eff.loadBy ? values?.[eff.loadBy.param] : undefined;
  return (v === undefined ? undefined : eff.loadBy.costs[Math.round(v)]) ?? eff.load ?? 0;
}
/** The least the pedal needs free to add the effect: its table cost, except that a NAM starts in STANDARD on a full chain. */
export const addCost = (type, eff) => Number(type) === 33 && eff.loadBy ? Math.min(...eff.loadBy.costs) : eff.load ?? 0;
/** Cycles of the chain. vals: the slots' { type, values } as read from the pedal; skip: a slot to leave out. */
export function chainCost(catalog, types, vals = {}, skip = null) {
  return types.reduce((sum, t, s) => s === skip || t === EMPTY ? sum
    : sum + loadedCost(catalog.effects[t], vals?.[s]?.type === t ? vals[s].values : undefined), catalog.dsp?.base ?? 0);
}
/** The 48 kHz firmware's NAM: the model plays on the pedal's second processor, outside the DSP percent. */
export const offDspText = 'The model runs on the pedal\'s second processor and is not in this percent.';
/** "≈15% DSP", "STD ≈24% · HQ ≈40%" (the lighter first) or, over more than two modes, "≈15–25% DSP". Empty without costs. */
export function costText(catalog, eff) {
  if (!catalog?.dsp || eff?.load == null) return '';
  const by = eff.loadBy, pc = c => percent(catalog, c);
  if (eff.shaped) return `≈${pc(eff.load)}–${pc(eff.shaped)}% DSP`;
  if (!by) return `≈${Math.max(1, pc(eff.load))}% DSP`;
  if (by.costs.length > 2) return `≈${pc(Math.min(...by.costs))}–${pc(Math.max(...by.costs))}% DSP`;
  const p = eff.params[by.param];
  if (new Set(by.costs.map(pc)).size === 1) return `≈${pc(by.costs[0])}% DSP`;   // the switch changes the sound, not the cost
  return by.costs.map((c, i) => ({ c, word: WORDS[p.labels[i]] || p.labels[i] }))
    .sort((a, b) => (b.word === 'STD') - (a.word === 'STD') || a.c - b.c).map(o => `${o.word} ≈${pc(o.c)}%`).join(' · ');
}
/** Every position of the switch that changes the cost, for its tooltip: "ROOM ≈15% DSP, HALL ≈15% DSP, ...". */
export function costList(catalog, eff) {
  const by = eff?.loadBy;
  if (!catalog?.dsp || !by) return '';
  return by.costs.map((c, i) => `${WORDS[eff.params[by.param].labels[i]] || eff.params[by.param].labels[i]} ≈${percent(catalog, c)}% DSP`).join(', ');
}
/** The room for an effect in slot s (what is there now is replaced): percents, and whether the pedal should take it. */
export function roomFor(catalog, types, vals, s) {
  if (!catalog?.dsp) return null;
  const left = catalog.dsp.limit - chainCost(catalog, types, vals, s);
  return { used: percent(catalog, chainCost(catalog, types, vals)), left: Math.max(0, percent(catalog, left)), limit: percent(catalog, catalog.dsp.limit),
    fits: (type, eff) => addCost(type, eff) <= left };
}
/**
 * The delay memory's rule for a whole chain, as engine/metadata.h frost_ring_step / frost_ring_admits /
 * frost_ring_layout_of: { ok, pair, moved }. Two delay-memory effects (room 2) share it only as a tail delay (DIGI,
 * TAPE, BBD, PING) beside an owner that leaves room, and without ANT DELAY; ANT DELAY (ringTail) joins at most one
 * that leaves its tail free. 2026-12-20 (option 2): one DUCKVERB (duckMoves) plays from the reverb memory instead when
 * no reverb (room 4) is on the board, beside another delay-memory effect, unless it is the owner beside one tail delay.
 */
export function ringRule(catalog, types) {
  let a = 0, d = 0, k = 0, tail = false, owner = false, fills = false, rev = false;
  for (const t of types) {
    const e = catalog.effects[t];
    if (!e) continue;
    if (e.ringTail) a++;
    if (e.room === 4) rev = true;
    if (e.room !== 2) continue;
    if (e.duckMoves) { k++; continue; }
    d++;
    if (e.tailDelay) tail = true;
    if (e.tailOwner) owner = true;
    if (!e.leavesTail) fills = true;
  }
  const moved = k > 0 && !rev && d + k >= 2 && !(k === 1 && d === 1 && tail) ? 1 : 0, users = d + k - moved;
  const ok = a <= 1 && (users <= 1 ? !(a && fills) : users === 2 && !a && tail && (owner || k > moved));
  return { ok, pair: users === 2, moved: moved === 1 };
}
/**
 * Whether the types' code fits the pedal's effect memory: effects with the same code (the amp heads) are counted once.
 * With a second pool (codePool2) the code may be shared out between the two, and no effect crosses from one to the other.
 */
function codeFits(catalog, types) {
  // 2026-12-20: a tail delay beside an owner runs a bigger copy of its code, ringCode (firmware.h
  // FROST_OVL_RING_MODULES), and so does a DUCKVERB on the reverb memory; every other chain counts each effect's own code.
  const { pair, moved } = ringRule(catalog, types);
  const code = t => ((catalog.effects[t]?.duckMoves ? moved : pair) && catalog.effects[t]?.ringCode) || catalog.effects[t]?.code;
  const sizes = [...new Map(types.map(code).filter(Boolean)).values()], total = sizes.reduce((a, b) => a + b, 0);
  let first = new Set([0]);   // every amount the first pool can be filled to
  for (const n of sizes) first = new Set([...first, ...[...first].map(u => u + n).filter(u => u <= catalog.codePool)]);
  return total - Math.max(...first) <= (catalog.codePool2 || 0);
}
/** Whether these types may share the delay memory (ringRule). */
export const ringAdmits = (catalog, types) => ringRule(catalog, types).ok;
const onRing = e => e?.room === 2 || !!e?.ringTail;
/**
 * The block the pedal names in its MEMORY IN USE popup when `type` cannot join the delay memory beside `others` (in
 * slot order), as firmware/controller/editor_client.h editor_holder: the first that cannot share it with `type`
 * alone, else the first one on it (only all of them together refuse). A reverb is refused by the DUCKVERB that plays
 * from its memory.
 */
function ringHolder(catalog, others, type) {
  if (!onRing(catalog.effects[type])) return others.find(t => catalog.effects[t]?.duckMoves);
  const on = others.filter(t => onRing(catalog.effects[t]));
  return on.find(u => !ringAdmits(catalog, [type, u])) ?? on[0];
}
/**
 * Why the pedal would refuse effect `type` in slot s, or null. The same checks as the firmware's route admission
 * (firmware/protocol/route_large.c, firmware.h frost_ovl_fits, engine/load_budget.h):
 *  { kind: 'shared', with } the effect `with` (a type on the board) already uses the memory both need,
 *  { kind: 'tail', with } ANT DELAY and `with` cannot share the delay memory (ANT DELAY needs its free end),
 *  { kind: 'onecab', with } the 48 kHz firmware plays one capture and one cabinet: one NAM and one IR block (route_large.c),
 *  { kind: 'memory' } the chain's effect code would not fit (CHAIN TOO BIG), { kind: 'dsp' } too heavy (DSP LIMIT).
 * `with` is the block the pedal's MEMORY IN USE popup names.
 */
export function refusal(catalog, types, vals, s, type) {
  const eff = catalog?.effects[type], others = types.filter((t, i) => i !== s && t !== EMPTY);
  if (!eff || types[s] === Number(type)) return null;
  if (catalog.rate === 48000 && ONE_EACH.has(Number(type)) && others.includes(Number(type))) return { kind: 'onecab', with: Number(type) };
  const same = eff.room && eff.room !== 2 ? others.filter(t => catalog.effects[t]?.room === eff.room) : [];
  if (eff.room && catalog.rooms && same.length >= catalog.rooms[eff.room]) return { kind: 'shared', with: same[0] };
  // The delay memory's rule (ringRule); a reverb (room 4) also counts, as it keeps DUCKVERB on the delay memory.
  if ((onRing(eff) || eff.room === 4) && !ringAdmits(catalog, [...others, Number(type)])) {
    const u = ringHolder(catalog, others, Number(type)), ant = onRing(eff) && !!eff.ringTail !== !!catalog.effects[u]?.ringTail;
    return { kind: ant ? 'tail' : 'shared', with: u };
  }
  if (catalog.codePool && !codeFits(catalog, [...others, Number(type)])) return { kind: 'memory' };
  return roomFor(catalog, types, vals, s)?.fits(type, eff) === false ? { kind: 'dsp' } : null;
}
/*
 * A tail delay's longest TIME beside its owner (engine/metadata.h frost_ring_tail_start, _tail_len, _tail_most and
 * firmware/controller/slot_editor.h tail_cap_ms, which shows it as "165MAX"). Ring words each owner keeps from the
 * start, by type; SHIMMER, REVERSE, VERBITY2 and CLEARCOAT by their QUALITY [parameter, words at 0, words at 1].
 */
const NAM = 33, IR = 3, ONE_EACH = new Set([NAM, IR]);
/** The order the 48 kHz firmware gives a chain: its IR block right after its NAM (engine/metadata.h frost_pair_order).
 *  Empty blocks may stay between them; regular Frost keeps any order. */
export function pairOrder(catalog, types, order) {
  if (catalog?.rate !== 48000) return [...order];
  const out = [...order], nam = out.findIndex(s => types[s] === NAM), ir = out.findIndex(s => types[s] === IR);
  if (nam < 0 || ir < 0 || (ir > nam && out.slice(nam + 1, ir).every(s => types[s] === EMPTY))) return out;
  const [slot] = out.splice(ir, 1); out.splice(out.findIndex(s => types[s] === NAM) + 1, 0, slot);
  return out;
}
export const RING = {
  words: 22088, tails: { 17: 2, 18: 0, 42: 0, 60: 0 },   // DIGI, BBD, TAPE, PING: the TIME parameter
  start: { 70: 17634, 96: 16384, 72: 8192, 74: 4096 },   // FREEZE, PITCHDLY, LOFI, DUCKVERB
  byQuality: { 68: [6, 15360, 18432], 71: [4, 8192, 16384], 73: [5, 20520, 8736], 75: [3, 9728, 19424] },   // SHIMMER, REVERSE (0 STD, 1 HQ), VERBITY2 (0 HQ, 1 STD), CLEARCOAT (0 STD, 1 HQ)
};
const BBD = 18, TAPE = 42, PING = 60;
export const CLEARCOAT_48K = [3, 10586, 21142];   // the 48 kHz firmware's; the other owners keep the same words
/**
 * { p, ms, owner } when the delay in slot s is a tail delay beside an owner and its TIME (parameter p) stops at ms
 * there, or null. TIME keeps its range and its value; the pedal plays at most ms (a tap halves to fit).
 */
export function tailCap(catalog, types, vals, s) {
  const t = types?.[s], p = RING.tails[t];
  if (p === undefined || !catalog?.effects[t]) return null;
  let ring = types.map((u, i) => [u, i]).filter(([u]) => catalog.effects[u]?.room === 2);
  if (ringRule(catalog, types).moved) { const d = ring.find(([u]) => catalog.effects[u].duckMoves); ring = ring.filter(r => r !== d); }   // it plays from the reverb memory
  if (ring.length !== 2) return null;
  const [owner, o] = ring.find(([, i]) => i !== s) ?? [];
  const value = (slot, type, k) => (vals?.[slot]?.type === type ? vals[slot].values?.[k] : undefined) ?? catalog.effects[type]?.params[k]?.initial ?? 0;
  const at48 = catalog.rate === 48000, q = at48 && owner === 75 ? CLEARCOAT_48K : RING.byQuality[owner];
  const start = q ? (value(o, owner, q[0]) > 0.5 ? q[2] : q[1]) : RING.start[owner];
  if (start === undefined) return null;
  let len = Math.max(0, RING.words - start);
  if (t === BBD) { let m = 8192; while (m > len) m >>= 1; len = m; }
  let most = len > 3 ? len - 3 : 0;
  if (t === PING) most >>= 1;
  if (t === BBD) most -= Math.floor(most / 512);
  most = Math.min(most, at48 ? (t === PING ? 9600 : t === BBD ? 7200 : 19200) : t === PING ? 8820 : t === BBD ? 6615 : 17640);
  const ms = Math.floor(most * (t === TAPE && value(s, t, 7) === 1 ? 40 : 20) / (at48 ? 480 : 441));
  return ms < catalog.effects[t].params[p].max ? { p, ms, owner } : null;
}
