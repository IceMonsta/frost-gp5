// Effect usage: which effects the presets on the pedal use, and which none does. Counted in this browser from the
// preset records the Presets page already reads (store.js presets): no firmware change, nothing sent anywhere.
// It tells what the stored sounds are built from, not how long each one was played (that would need counters in the
// firmware).
import { readPresetRecord } from './demo_store.js?v=1.19.0';
import { playedBlock } from './gain_filters.js?v=1.19.0';

const EMPTY = 255;

/** The blocks of one preset record as { slot, name, types, enabled }: types are what the pedal plays (an earlier
 *  preset's merged effects become their current type, as gain_filters.js playedBlock does when it loads). */
export function presetBlocks(slot, rec) {
  const d = readPresetRecord(rec, { floats: true });
  return { slot, name: d.name, types: d.types.map((t, k) => (t === EMPTY ? t : playedBlock(t, d.values[k] || []).type)), enabled: d.enabled };
}

/** Every effect a user can pick (effects.json picker), without the empty slot. */
export function pickable(catalog) {
  return [...new Set((catalog?.picker || []).flat())].filter(t => t !== EMPTY && catalog.effects[t]);
}

/**
 * Usage of each effect across `presets` ([{ slot, name, types, enabled }], see presetBlocks).
 * onlyOn: count a block only when it is switched on in the preset.
 * Returns { presets, effects, unused, categories }:
 *  - effects: the effects found, most used first: { type, name, short, category, presets (how many presets use it),
 *    on (how many have it switched on), blocks (blocks in all, a preset may hold it twice), uses: [{ slot, name, on }] }
 *  - unused: the pickable effects no preset uses (with onlyOn: none has switched on), in picker order
 *  - categories: per family { category, name, color, used, total, presets }
 */
export function effectUsage(catalog, presets, { onlyOn = false } = {}) {
  const found = new Map();
  for (const p of presets) {
    const seen = new Map();   // type -> on in this preset
    p.types.forEach((t, k) => {
      if (t === EMPTY || (onlyOn && !p.enabled[k])) return;
      const e = found.get(t) || { type: t, name: catalog?.effects[t]?.name || `EFFECT ${t}`, short: catalog?.effects[t]?.short || String(t), category: catalog?.effects[t]?.category ?? -1, presets: 0, on: 0, blocks: 0, uses: [] };
      e.blocks++; found.set(t, e);
      seen.set(t, (seen.get(t) || false) || !!p.enabled[k]);
    });
    for (const [t, on] of seen) { const e = found.get(t); e.presets++; if (on) e.on++; e.uses.push({ slot: p.slot, name: p.name, on }); }
  }
  const order = pickable(catalog), rank = new Map(order.map((t, i) => [t, i]));
  const effects = [...found.values()].sort((a, b) => b.presets - a.presets || b.on - a.on || (rank.get(a.type) ?? 1e9) - (rank.get(b.type) ?? 1e9));
  for (const e of effects) e.uses.sort((a, b) => a.slot - b.slot);
  const unused = order.filter(t => !found.has(t)).map(t => ({ type: t, name: catalog.effects[t].name, short: catalog.effects[t].short, category: catalog.effects[t].category }));
  const categories = (catalog?.categories || []).map((name, c) => {
    const all = order.filter(t => catalog.effects[t].category === c), used = all.filter(t => found.has(t));
    return { category: c, name, color: catalog.colors?.[c] || null, used: used.length, total: all.length, presets: presets.filter(p => p.types.some((t, k) => t !== EMPTY && (!onlyOn || p.enabled[k]) && catalog.effects[t]?.category === c)).length };
  });
  return { presets: presets.length, effects, unused, categories };
}

/** The usage as CSV text (one row per pickable or found effect), for a spreadsheet. */
export function usageCsv(usage, catalog) {
  const q = s => (/[",\n]/.test(s) ? `"${s.replace(/"/g, '""')}"` : s);
  const rows = [['effect', 'family', 'presets', 'switched on', 'blocks', 'preset slots']];
  for (const e of usage.effects) rows.push([e.name, catalog?.categories?.[e.category] || '', e.presets, e.on, e.blocks, e.uses.map(u => String(u.slot + 1).padStart(2, '0')).join(' ')]);
  for (const e of usage.unused) rows.push([e.name, catalog?.categories?.[e.category] || '', 0, 0, 0, '']);
  return rows.map(r => r.map(x => q(String(x))).join(',')).join('\n') + '\n';
}
