// Live effect editing (firmware/controller/live_host.h, 7E 14..18; 7E 1F order and
// 7E 20 save in slot_editor.h): the pedal's
// editor does the work, so the pedal screen, SAVE and the DSP stay in sync.
// effects.json is generated from the firmware catalog (tools/export_effects.py).
import { gearKind, gearSvg, inkOn, knobSvg, toggleSvg, gearShape, niceName, pedalLayout, knobCells, switchCells, switchY, sliderCells, sliderGeom, eqLabel, PANEL, isNam, isCabKnob, namCells } from './gear.js?v=1.18.19';
import { isColor, isPoster, paint, effectColor, colorFace, colorKnobHtml, toggleHtml, displaySvg, modelSvg, SCREEN, sliderXs, switchText, cabSpots, knobLabel, leverName, LEVER, LEVER_NUT, SCREEN_COLORS, hqFirst } from './color.js?v=1.18.19';
import { keepName } from './i18n.js?v=1.18.19';
import { loadFavorites, saveFavorites, toggleFavorite, sortFavoritesFirst } from './favorites.js?v=1.18.19';
import { addCost, costList, costText, loadedCost, offDspText, pairOrder, percent, refusal, roomFor, RING, tailCap } from './dsp_cost.js?v=1.18.19';
import { chainPaths, railLevels, IN, OUT } from './chain_paths.js?v=1.18.19';
import { TUNER_NAME, tunerArt } from './tuner_view.js?v=1.18.19';
import { fitSwitch, oldPair, useOldPairs, wholeCatalog } from './gain_filters.js?v=1.18.19';
import { ICONS } from './color_icons.js?v=1.18.19';
import { tempo as globalTempo } from './tempo.js?v=1.18.19';
import { effectInfo, useNativeInfo, infoButton, likeBlock, likeText } from './effect_info.js?v=1.18.19';
/** "SQUASH on" (Color skins: "Squash on"; short codes such as NR or DST stay as they are). */
const workbench = () => typeof document !== 'undefined' && document.documentElement?.dataset?.skin === 'frost';
const stateText = (eff, on) => workbench() ? (on ? 'ON' : 'OFF') : `${eff.short.length > 3 ? niceName(eff.short) : eff.short} ${on ? 'on' : 'off'}`;
const EMPTY = 255;
const LANE_TIPS = { A: 'Path A: the blocks before the SPLIT', B: 'Path B: the blocks after the SPLIT, from the clean guitar', 'A+B': 'Joins paths A and B: the blocks after it play on both' };
const SPLIT = 84, RAINSEL = 79;   // effects/split: the first RAINSEL after a SPLIT joins its two paths (engine/effect.c frost_split_join)
/** 1 when block `slot` comes after a SPLIT that no RAINSEL has joined yet (order[position] = slot), whatever the block is. */
export function splitOpen(types, order, slot) {
  let open = false;
  for (const s of order) { if (s === slot) return open; if (types[s] === SPLIT) open = true; else if (types[s] === RAINSEL) open = false; }
  return false;
}
/** The RAINSEL at `slot` joins a SPLIT's paths A and B: the blocks after it play on both (the pedal's chain reads A+B). */
export const joinsSplit = (types, order, slot) => types[slot] === RAINSEL && splitOpen(types, order, slot);
const JOIN_NAME = 'Join A+B';
/** Words that find an effect in the effects lists: its names and family, and "join" for the RAINSEL that joins a SPLIT. */
const findText = t => { const e = catalog.effects[t]; return `${e.name} ${e.short} ${catalog.categories[e.category]} ${likeText(t)}${t === RAINSEL ? ' join merge a+b unir' : ''}`.toLowerCase(); };
let catalog = null;
const read = async file => (await fetch(file, { cache: 'no-cache' })).json();
export async function loadCatalog() {
  if (!catalog) { const c = await read('effects.json'); catalog ??= c; }
  return catalog;
}
/** The 48 kHz firmware with native NAM is connected: its own effects-48k.json is loaded (`rate` 48000). */
export const isNative = () => catalog?.rate === 48000;
/** Describe the effects of the connected firmware. The catalog object stays the same one, as other views hold on to it.
 *  Returns whether it changed. */
export async function useCatalog(native) {
  await loadCatalog();
  if (!!native === isNative()) return false;
  const next = await read(native ? 'effects-48k.json' : 'effects.json');
  wholeCatalog(catalog);
  for (const key of Object.keys(catalog)) delete catalog[key];
  Object.assign(catalog, next); useNativeInfo(native); return true;
}
const NAM = 33, IR = 3;
/** Whether the pedal answers a cabinet for the block: the IR block, and on the 48 kHz firmware the NAM block, whose
 *  number is 0 (none) but in a full preset of before the separate IR block. */
export const hasCab = type => type === IR || (type === NAM && isNative());
const two = i => String(i).padStart(2, '0');
const i16 = (b, o) => { const v = b[o] | (b[o + 1] << 8); return v & 0x8000 ? v - 0x10000 : v; };

export class LiveChain {
  /** ask(payload) -> reply payload or null (pedal.js MidiPedal.ask). */
  constructor(ask) { this.ask = ask; this.revision = null; }
  async chain() {
    const r = await this.ask([0x7e, 0x18]);
    if (!r || r.length < 26) return null;
    // 9-slot work: N slots = (length - 10) / 3 (28 bytes for six, 37 for nine); older replies are six slots.
    const n = r.length >= 37 && (r.length - 10) % 3 === 0 ? (r.length - 10) / 3 : 6, at = 3 + 3 * n;
    this.slotCount = n; this.irSlots = n > 6 ? 42 : 63;
    const rev = (r[at] | (r[at + 1] << 8) | (r[at + 2] << 16) | (r[at + 3] << 24)) >>> 0;
    // beta.12: refusal counter and why (1 CHAIN TOO BIG, 2 DSP LIMIT) after the editable flag.
    return { ready: !!r[2], types: [...r.slice(3, 3 + n)], order: [...r.slice(3 + n, 3 + 2 * n)], enabled: [...r.slice(3 + 2 * n, 3 + 3 * n)], revision: rev, editable: !!r[at + 4],
      refusals: r.length >= at + 7 ? r[at + 5] : null, refused: r.length >= at + 7 ? r[at + 6] : 0 };
  }
  async slot(s) {
    const r = await this.ask([0x7e, 0x14, s]);
    if (!r || r.length < 24) return null;
    const count = r[7], values = []; if (count > 10 || r.length < 8 + 2 * count) return null; for (let i = 0; i < count; i++) values.push(i16(r, 8 + 2 * i));
    return { type: r[4], enabled: !!r[5], position: r[6], values };
  }
  async setParam(s, p, v) { const r = await this.ask([0x7e, 0x15, s, p, v & 255, (v >> 8) & 255]); return !!(r && r[2]); }
  /** The preset's CTL group (the blocks the footswitch switches together in FOOTSWITCH CTL), a mask of slots: 7E 23 ->
   *  7E 23 1 lo hi. null when the firmware does not answer it (CTL from the website needs a Frost firmware with 7E 23). */
  async ctl() { const r = await this.ask([0x7e, 0x23]); const m = r && r.length >= 5 && r[1] === 0x23 && r[2] === 1 ? r[3] | (r[4] << 8) : null; if (m != null) this.ctlSeen = m; return m; }
  /** Put slot `s` in the CTL group or take it out (7E 23 lo hi, the whole mask -> 7E 23 ok), as the block's CTL row on the pedal. */
  async setCtl(mask) { const r = await this.ask([0x7e, 0x23, mask & 255, (mask >> 8) & 255]); const ok = !!(r && r[1] === 0x23 && r[2] === 1); if (ok) this.ctlSeen = mask; return ok; }
  async setEnabled(s, on) { const r = await this.ask([0x7e, 0x16, s, on ? 1 : 0]); return !!(r && r[2]); }
  /** Replace block `s`. A queued route can still report ready before the DSP starts rebuilding it.
   *  Wait until editing resumes, then verify the resulting type (an accepted queue can still hit a DSP limit).
   *  A lost reply (Bluetooth drops one now and then, and each costs the whole reply time-out: 4 s there, more than
   *  the 3 s this used to wait) says nothing about the effect: the chain is read instead of reporting a refusal, and
   *  the time a lost reply took is not counted against `timeout`, which only bounds a pedal that keeps answering
   *  "busy". 7E 17 is safe to send again while the block still holds the old effect.
   *  On false, `why` says the cause (typeRefusalText): busy, limit (DSP LIMIT), memory (CHAIN TOO BIG), shared (MEMORY
   *  IN USE: a block in the chain holds the memory it needs), link (the
   *  replies kept going missing) or other (the block holds something else: another controller changed it). */
  async setType(s, type, { timeout = 6000, delay = ms => new Promise(r => setTimeout(r, ms)), lostMax = 4 } = {}) {
    this.why = null; if (this.cabSeen) delete this.cabSeen[s];
    let until = Date.now() + timeout, lost = 0, sends = 0, accepted = false, busy = false;
    const read = async () => {   // the chain, or null when its reply went missing (that time is given back)
      const t = Date.now(), c = await this.chain();
      if (!c) { lost++; until += Date.now() - t; }
      return c;
    };
    const seen = (await read())?.refusals;   // the refusal counter before: a new refusal names DSP LIMIT or CHAIN TOO BIG
    while (lost < lostMax) {
      if (!accepted && sends < 3) {
        sends++;
        const t = Date.now(), r = await this.ask([0x7e, 0x17, s, type]);
        if (r && r[2]) accepted = true;
        else if (r) busy = true;                      // not editable this moment: wait until it is, then send again
        else { lost++; until += Date.now() - t; }     // reply lost: the chain read tells whether it landed
      }
      let c = null;
      while (lost < lostMax && Date.now() < until) {
        c = await read();
        if (c?.ready && c.editable) break;
        c = null; await delay(40);
      }
      if (!c) break;
      if (c.types[s] === type) return true;
      // A new refusal with no DSP LIMIT / CHAIN TOO BIG code is the MEMORY IN USE popup (editor error 6, which the 7E 18
      // reply leaves at 0): another block holds the delay, reverb or modulation memory the effect needs.
      if (seen != null && c.refusals != null && c.refusals !== seen) { this.why = c.refused === 2 ? 'limit' : c.refused ? 'memory' : 'shared'; return false; }
      if (accepted || sends >= 3) { this.why = accepted ? 'other' : busy ? 'busy' : 'link'; return false; }
    }
    this.why = lost >= lostMax ? 'link' : 'busy';
    return false;
  }
  /** order[position] = slot, a permutation of 0..N-1 (7E 1F; Frost 32p or later). */
  async setOrder(order) { const r = await this.ask([0x7e, 0x1f, ...order]); return !!(r && r.length === 3 && r[2] === 1); }
  /** Save the live sound as preset `index` (0..59) named `name` (7E 20, the pedal's PRESETS -> SAVE). */
  async savePreset(index, name, { timeout = 20000, delay = ms => new Promise(r => setTimeout(r, ms)) } = {}) {
    if (!Number.isInteger(index) || index < 0 || index >= 60) throw new Error('Preset must be 1–60.');
    const label = [...new TextEncoder().encode((name || '').replace(/[^ -~]/g, '?').slice(0, 16))];
    const r = await this.ask([0x7e, 0x20, index, ...label]);
    if (!r) throw new Error('Saving from the website needs a newer Frost firmware. Save on the pedal: PRESETS → SAVE.');
    if (r[2] !== 1) throw new Error('The pedal is busy and did not start saving. Finish the current operation and try again.');
    const until = Date.now() + timeout;
    do {
      await delay(150);
      const s = await this.ask([0x7e, 0x20]);
      if (s && s.length >= 6 && s[2] === 1 && !s[3]) {
        if (s[4]) throw new Error(s[6] === 5 ? 'The pedal could not write the preset to its storage (storage busy or full). Try again in a moment.'
          : 'The pedal could not read the current sound back to save it (the sound kept changing). Try again in a moment.');
        return true;
      }
    } while (Date.now() < until);
    throw new Error('Saving did not finish. Read the presets again to check the result.');
  }
  async presetStatus() {
    const r = await this.ask([0x7e, 0x1c]);
    if (!r || r.length !== 10 || r[2] !== 1) return null;
    return { current: r[3], queued: r[4], busy: !!r[5], error: r[6], bypass: !!r[7], volume: r[8], ready: !!r[9] };
  }
  async loadPreset(index, { timeout = 15000, delay = ms => new Promise(r => setTimeout(r, ms)) } = {}) {
    if (!Number.isInteger(index) || index < 0 || index >= 60) throw new Error('Preset must be 1–60.');
    this.cabSeen = {}; this.ctlSeen = undefined;   // the preset brings its own cabinets and CTL group
    if (!await this.presetStatus()) throw new Error('Patch loading needs Frost 0.1.0-beta.2 or newer.');
    // A recall is sent once. Poll completion; never repeat a timed-out load.
    const r = await this.ask([0x7e, 0x1d, index]);
    if (!r || r[2] !== 1) throw new Error('The pedal did not accept the preset. Reconnect and read its current sound.');
    const until = Date.now() + timeout;
    do {
      const s = await this.presetStatus();
      if (!s) throw new Error('Lost contact during preset loading. Reconnect to check the current sound.');
      if (s.queued === 255 && !s.busy) {
        if (s.error === 3) throw new Error('The pedal refused this preset: together its effects would overload the audio processor (DSP LIMIT). Replace a heavy effect (OCTAVE, NAM capture, a high-gain amp head, a reverb) and save it again.');
        if (s.error === 2) throw new Error('The pedal refused this preset: its effects do not fit together in the effect memory of the pedal. Replace one of the larger effects (NAM capture, OBSESS, OCTAVE, amp head, ENVWAH, MOUSE) and save it again.');
        if (s.error) throw new Error('Preset loading failed on the pedal.');
        if (s.current === index && s.ready) return s;
        if (s.current !== index) throw new Error('Another controller changed the preset. Read the pedal again.');
      }
      await delay(100);
    } while (Date.now() < until);
    throw new Error('The pedal is still busy. Exit the tuner or finish the current operation, then read it again.');
  }
  async cab(s) {
    const r=await this.ask([0x7e,0x19,s]);
    if(!r || r.length!==25 || !r[2])return null;
    (this.cabSeen ??= {})[s]=r[4];   // the last cabinet seen per slot, kept for the unsaved-edits draft
    return {number:r[4],busy:!!r[5],error:!!r[6],exists:!!r[7],override:!!r[24],name:new TextDecoder().decode(r.slice(8,24)).replace(/\0.*$/s,'')};
  }
  /** The IR block: 0 built in, 1.. stored cabinet. A NAM's own cab there: 0 none, 1 built in. */
  async setCab(s,cab) { if(!Number.isInteger(cab) || cab<0 || cab>63)return false;let r=await this.ask([0x7e,0x1a,s,cab]);
    for(let i=0;i<4 && r && !r[2];i++){await new Promise(done=>setTimeout(done,50));r=await this.ask([0x7e,0x1a,s,cab]);}   // refused while another change is still loading
    const ok=!!(r && r[2]);if(ok)(this.cabSeen ??= {})[s]=cab;return ok; }
  async hasCabControl() { const r=await this.ask([0x7e,0x19,255]);return !!(r && r.length===3 && r[0]===0x7e && r[1]===0x19); }
}

/** What the page says when the pedal did not keep an effect in a block, by LiveChain.why (setType's cause). */
export function typeRefusalText(why) {
  switch (why) {
    case 'limit': return 'The pedal refused that effect: with it the chain would overload the audio processor (DSP LIMIT). Remove or change a heavy block first.';
    case 'memory': return 'The pedal refused that effect: it does not fit in the effect memory next to the other blocks (CHAIN TOO BIG). Remove a large block first.';
    case 'shared': return 'The pedal refused that effect: another block in the chain already uses the memory it needs (MEMORY IN USE). Replace that block first.';
    case 'busy': return 'The pedal stayed busy (a preset loading, the tuner or another edit) and did not take that effect. Try again in a moment.';
    case 'link': return 'The pedal did not answer in time, so the website could not confirm the new effect (USB or Bluetooth replies went missing). The chain was read again; check the block and the connection.';
    case 'other': return 'The pedal did not keep that effect in this block: the block holds something else now (another edit may have changed it). Try again.';
    default: return 'The pedal did not take that change. The chain was read again; try once more.';
  }
}

export function formatValue(p, v) {
  if (p.labels) return p.labels[v - p.min] ?? String(v);
  const x = v / p.scale, digits = p.scale >= 100 ? 2 : p.scale >= 10 ? 1 : 0;
  return x.toFixed(digits) + (p.unit ? ' ' + p.unit.toLowerCase().replace('db', 'dB').replace('hz', 'Hz').replace('ms', 'ms') : '');
}

/** Short value for the little knobs on a pedal: 0.8, 200, 12k, -3 (the unit and the full value stay in the title/aria). */
export function compactValue(p, v) {
  if (p.labels) return p.labels[v - p.min] ?? String(v);
  let x = v / p.scale; const hz = /^hz$/i.test(p.unit || '');
  if (hz && Math.abs(x) >= 1000) return `${+(x / 1000).toFixed(Math.abs(x) >= 10000 ? 0 : 1)}k`;
  const a = Math.abs(x);
  return String(a >= 100 ? Math.round(x) : +x.toFixed(a >= 10 ? 1 : 2));
}

const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };

/**
 * The live editor: a six-block chain strip and an inspector for the selected
 * slot, kept in sync with the pedal by polling 7E 18 / 7E 14.
 * ui: { state(text), edited(), refused(text), lost(), limit(kind), changed(chain) }
 * limit(1 | 2): the pedal refused a chain (CHAIN TOO BIG / DSP LIMIT), as its popup.
 */
/** A pedal family's code, for a tag too narrow for its name (catalog.categories order). */
const FAMILY_CODE = ['OD', 'DST', 'DLY', 'REV', 'MOD', 'EQ', 'CAB', 'AMP', 'PIT'];   // the firmware picker's tags (slot_editor.h)
const WORKBENCH_FAMILY = ['DRIVE', 'DIST', 'DELAY', 'REVERB', 'MOD', 'DYN/EQ', 'UTILITY', 'AMP', 'PITCH'];
const workbenchIcon = eff => {
  const amp = '<rect x="6" y="13" width="36" height="28" rx="3"/><path d="M6 23h36M13 13V9h22v4M12 29h24M12 34h24"/><circle cx="13" cy="18" r="1"/><circle cx="20" cy="18" r="1"/><circle cx="27" cy="18" r="1"/>';
  const layers = '<path d="m7 16 17-9 17 9-17 9zM7 24l17 9 17-9M7 32l17 9 17-9"/>';
  const wave = '<path d="M8 24h4M17 16v16M24 9v30M31 16v16M36 24h4"/>';
  const pedal = '<rect x="13" y="6" width="22" height="36" rx="4"/><circle cx="20" cy="14" r="2"/><circle cx="28" cy="14" r="2"/><path d="M18 22h12M18 26h12"/><circle cx="24" cy="34" r="3"/>';
  const modulation = '<path d="m7 27 23-14 11 7-23 14zM7 27v6l11 7 23-14v-6M18 34v6M15 24l13-8"/>';
  const glyph = eff.category === 7 ? amp : eff.category === 3 || eff.category === 2 ? layers : eff.category === 5 || eff.short === 'GATE' ? wave : eff.category === 0 || eff.category === 1 ? pedal : eff.category === 4 ? modulation : ICONS[eff.short] || ICONS.EQ;
  return `<svg viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true" focusable="false">${glyph}</svg>`;
};
let workbenchKnobId = 0;
const workbenchKnobSvg = () => {
  const id = ++workbenchKnobId, ticks = Array.from({length: 13}, (_, i) => {
    const a = (-135 + 22.5 * i) * Math.PI / 180;
    return `M${60 + 52 * Math.sin(a)} ${60 - 52 * Math.cos(a)}l${4 * Math.sin(a)} ${-4 * Math.cos(a)}`;
  }).join('');
  return `<svg class="knob-svg workbench-knob" viewBox="0 0 120 120" aria-hidden="true" focusable="false"><defs><radialGradient id="wbcap${id}" cx="32%" cy="20%"><stop stop-color="#425965"/><stop offset=".55" stop-color="#263b47"/><stop offset="1" stop-color="#101c25"/></radialGradient></defs><path d="${ticks}" stroke="var(--knob-tick)" stroke-width="1.4"/><circle cx="60" cy="62" r="44" fill="#0006"/><circle cx="60" cy="60" r="42" fill="url(#wbcap${id})" stroke="var(--stroke2)" stroke-width="2"/><circle class="knob-arc" cx="60" cy="60" r="43" pathLength="1" transform="rotate(135 60 60)" fill="none" stroke="var(--blue)" stroke-width="3.2" stroke-linecap="round" style="stroke-dasharray:calc(var(--pct) * .75) 1"/><g class="knob-pointer"><path d="M60 56V27" stroke="var(--blue)" stroke-width="3.6" stroke-linecap="round"/></g></svg>`;
};
export class LiveView extends EventTarget {
  constructor(strip, inspector, ui) {
    super();
    Object.assign(this, { strip, inspector, ui, live: null, timer: null, busy: false, paused: false, misses: 0, selected: null, inspType: null, pending: new Map(), vals: {}, hist: { undo: [], redo: [] } });
    strip.addEventListener('keydown', e => this.key(e));
    try { this.buildStage(); } catch { /* no page around it (tests) */ }
    // Ctrl+Z / Ctrl+Shift+Z / Ctrl+Y anywhere on the page (text fields keep their own undo).
    if (typeof document !== 'undefined' && document.addEventListener) document.addEventListener('keydown', e => this.histKey(e));
    // A skin change redraws the board (the Color skins have their own gear art and Title Case names).
    if (typeof document !== 'undefined' && document.addEventListener) document.addEventListener('skinchange', () => { if (this.live && this.chainState) this.render(this.chainState); });
    if (typeof document !== 'undefined' && document.addEventListener) document.addEventListener('pointerdown', e => { if (this.moreSlot != null && !e.target?.closest?.('.morepop, .block-more')) this.closeMore(); }, true);
    this.fxCategory = -1; this.fxPage = 0; this.favorites = null;   // fxCategory -2 = the ★ Favorites chip, -3 = the categories (an empty block's first step)
    this.fxSearch = document.getElementById('fx-search');
    this.fxResults = document.getElementById('fx-results');
    this.fxSearch.addEventListener('input', () => { this.fxPage = 0; this.renderLibrary(); });
    // The library is a dialog over the rig, shown a page at a time (no scrolling list).
    this.fxDialog = document.getElementById('fx-dialog');
    const on = (id, fn) => { const b = document.getElementById(id); if (b) b.onclick = fn; };
    on('fx-close', () => this.closeLibrary());
    on('fx-prev', () => { this.fxPage--; this.renderLibrary(); });
    on('fx-next', () => { this.fxPage++; this.renderLibrary(); });
    // The chain is sized to the space it has: every block fits, whatever the window.
    if (typeof ResizeObserver === 'function' && strip.parentElement) new ResizeObserver(() => { this.layoutChain(); if (this.fxDialog?.open) this.renderLibrary(); }).observe(strip.parentElement);
    // Skin · Frost: the effects palette beside the chain; its effects are dragged into the chain (free chain, up to N blocks).
    this.palette = document.getElementById('fx-palette'); this.fxpCategory = -1;
    this.fxpSearch = document.getElementById('fxp-search');
    this.fxpSearch?.addEventListener('input', () => this.renderPalette());
    // Insert, move or replace: where a drag over the chain lands is worked out from the pointer across the whole row (the gaps
    // between the blocks included), so an effect can go before the first block, between any two, or after the last one.
    const row = strip.parentElement;
    if (row?.addEventListener) {
      row.addEventListener('dragover', e => {
        if (!workbench() || (this.dragEffect == null && this.dragging == null) || !this.chainState?.editable) return;
        const t = this.dropTarget(e.clientX);
        this.showDrop(t);
        if (!t) return;
        e.preventDefault(); e.dataTransfer.dropEffect = this.dragEffect != null ? 'copy' : 'move';
      });
      row.addEventListener('dragleave', e => { if (workbench() && !row.contains(e.relatedTarget)) this.showDrop(null); });
      row.addEventListener('drop', e => {
        if (!workbench()) return;
        const t = this.dropTarget(e.clientX), from = this.dragging, fx = this.dragEffect;
        e.preventDefault(); this.clearDrag();
        if (!t) return;
        if (fx != null) { if (t.replace != null) this.loadInto(t.replace, fx); else this.insertAt(fx, t.k); }
        else if (from != null) this.placeAt(from, t.k);
      });
    }
  }
  /** The blocks the player sees, in signal order: the loaded effects (an empty block passes the sound through, so where
   *  it sits changes nothing). */
  filledOrder(c = this.chainState) { return (c?.order || []).filter(s => c.types[s] !== EMPTY && !!catalog?.effects[c.types[s]]); }
  /** Where a drag at screen x lands: {k} the gap before the k-th loaded block (k = count: after the last), or {replace: slot}
   *  for an effect over the middle of a block (or anywhere on one when every block is in use). null: nowhere. */
  dropTarget(x) {
    const c = this.chainState; if (!c) return null;
    const cards = [...this.strip.children].filter(b => !b.hidden && !b.classList.contains('tail') && !b.classList.contains('empty'));
    const fx = this.dragEffect != null, full = this.filledOrder(c).length >= c.order.length;
    let t = { k: cards.length };
    for (let i = 0; i < cards.length; i++) {
      const r = cards[i].getBoundingClientRect(), slot = Number(cards[i].dataset.slot);
      if (x < r.left) { t = { k: i }; break; }
      if (x > r.right) continue;
      const f = (x - r.left) / (r.width || 1);
      if (fx && (full || (f > .28 && f < .72))) return slot === this.dragging ? null : { replace: slot };
      t = { k: f < .5 ? i : i + 1 }; break;
    }
    if (fx && full) return null;   // every block in use: an effect can only replace one
    if (!fx) {   // moving a block: dropping it next to itself changes nothing
      const at = cards.findIndex(b => Number(b.dataset.slot) === this.dragging);
      if (at < 0 || t.k === at || t.k === at + 1) return null;
    }
    return t;
  }
  /** The insertion line between two blocks, or the outline of the block an effect would replace. */
  showDrop(t) {
    const row = this.strip.parentElement; if (!row) return;
    for (const b of this.strip.children) b.classList.remove('dropinto', 'dropbefore', 'dropafter');
    let caret = row.querySelector(':scope > .drop-caret');
    if (!t || t.replace != null) {
      caret?.remove();
      if (t) this.strip.querySelector(`[data-slot="${t.replace}"]`)?.classList.add('dropinto');
      return;
    }
    const cards = [...this.strip.children].filter(b => !b.hidden && !b.classList.contains('empty'));
    const tail = this.strip.querySelector('.block.tail'), rr = row.getBoundingClientRect();
    const prev = cards[t.k - 1]?.getBoundingClientRect(), next = (cards[t.k] || tail)?.getBoundingClientRect();
    const x = prev && next ? (prev.right + next.left) / 2 : prev ? prev.right + 9 : next ? next.left - 9 : rr.left + rr.width / 2;
    const ref = next || prev;
    if (!caret) { caret = el('div', 'drop-caret'); caret.setAttribute('aria-hidden', 'true'); row.append(caret); }
    caret.style.left = `${Math.round(x - rr.left + row.scrollLeft)}px`;
    if (ref) { caret.style.top = `${Math.round(ref.top - rr.top + row.scrollTop)}px`; caret.style.height = `${Math.round(ref.height)}px`; }
  }
  /** `chooseCategory`: start on the categories (an empty block); else on the category of the block's effect. */
  openLibrary(chooseCategory = false) {
    if (chooseCategory && this.paletteShown()) {   // adding: the palette beside the chain is the library
      this.fxpSearch?.focus({ preventScroll: true });
      this.palette.classList.remove('flash'); void this.palette.offsetWidth; this.palette.classList.add('flash');
      return;
    }
    if (!this.fxDialog) { this.fxSearch.focus(); return; }
    const eff = catalog?.effects[this.chainState?.types[this.selected]];
    this.fxCategory = chooseCategory ? -3 : eff && this.chainState.types[this.selected] !== EMPTY ? eff.category : this.fxCategory === -3 ? -1 : this.fxCategory;
    this.fxSearch.value = '';
    if (!this.fxDialog.open) this.fxDialog.showModal();
    this.fxPage = 0; this.renderLibrary(); this.fxSearch.focus();
  }
  closeLibrary() { if (this.fxDialog?.open) this.fxDialog.close(); }
  paletteShown() { return workbench() && !!this.palette && (typeof this.palette.getClientRects !== 'function' || this.palette.getClientRects().length > 0); }
  /** Skin · Frost: the effects beside the chain, by family, each dragged into the chain or clicked to follow the selected block. */
  renderPalette() {
    const list = document.getElementById('fxp-list'), filters = document.getElementById('fxp-filters');
    if (!catalog || !this.chainState || !list || !filters || !workbench()) return;
    const c = this.chainState, used = this.filledOrder(c).length, total = c.order.length, full = used >= total;
    const count = document.getElementById('fxp-count'), hint = document.getElementById('fxp-hint');
    if (count) { count.textContent = `${used} / ${total} blocks`; count.classList.toggle('full', full); }
    if (hint) hint.textContent = !c.editable ? 'The pedal is busy. Adding effects resumes when it is idle.'
      : full ? `All ${total} blocks are in use. Drop an effect onto a block to replace it, or remove one first.`
      : 'Drag an effect between blocks to insert it, or onto a block to replace it. Click to add it after the selected block.';
    if (!filters.children.length) ['All', ...WORKBENCH_FAMILY].forEach((name, i) => {
      const b = el('button', 'fxp-filter', i ? name : 'All'); b.type = 'button'; b.dataset.category = i - 1;
      if (i) { b.title = catalog.categories[i - 1] || name; const d = el('span', 'fx-dot'); d.style.background = effectColor(catalog, i - 1); b.prepend(d); }
      b.onclick = () => { this.fxpCategory = i - 1; this.renderPalette(); };
      filters.append(b);
    });
    for (const b of filters.children) b.setAttribute('aria-pressed', Number(b.dataset.category) === this.fxpCategory);
    const q = (this.fxpSearch?.value || '').trim().toLowerCase();
    const ids = [...new Set(catalog.picker.flat())].filter(t => { const e = catalog.effects[t]; return e && t !== EMPTY && (this.fxpCategory < 0 || e.category === this.fxpCategory) && findText(t).includes(q); });
    ids.sort((a, b) => catalog.effects[a].category - catalog.effects[b].category);
    const scroll = list.scrollTop; list.replaceChildren();
    let group = null;
    for (const t of ids) {
      const e = catalog.effects[t];
      if (this.fxpCategory < 0 && e.category !== group) {   // "All": a heading per family
        group = e.category; const h = el('div', 'fxp-group', catalog.categories[group]); h.setAttribute('role', 'presentation');
        h.style.setProperty('--effect-color', effectColor(catalog, group)); list.append(h);
      }
      const b = el('button', 'fxp-item'); b.type = 'button'; b.dataset.effect = t; b.setAttribute('role', 'listitem');
      b.style.setProperty('--effect-color', effectColor(catalog, e.category));
      b.disabled = !c.editable; b.draggable = c.editable;
      const icon = el('span', 'fxp-icon'); icon.innerHTML = workbenchIcon(e);
      const info = el('span', 'fxp-info'); info.append(el('strong', '', niceName(e.name)), el('small', '', catalog.categories[e.category]));
      const about = infoButton(t, catalog);
      b.append(el('span', 'fxp-grip'), icon, info, ...(about ? [about] : []), el('span', 'fxp-add', '+'));
      b.title = full ? `${niceName(e.name)}: drag onto a block to replace it` : `${niceName(e.name)}: drag into the chain, or click to add it after the selected block`;
      b.setAttribute('aria-label', `Add ${e.name}`);
      b.ondragstart = ev => { this.dragEffect = t; this.dragging = null; b.classList.add('dragging'); ev.dataTransfer.effectAllowed = 'copy'; ev.dataTransfer.setData('text/plain', e.name); };
      b.ondragend = () => this.clearDrag();
      b.onclick = () => {
        const f = this.filledOrder(), at = f.indexOf(this.selected);
        this.insertAt(t, at < 0 ? f.length : at + 1);
      };
      list.append(b);
    }
    if (!ids.length) list.append(el('p', 'fx-no-results', 'No matching effects. Try another search or family.'));
    list.scrollTop = scroll;
  }
  /** The rig board: INPUT, the blocks in signal order and OUTPUT in one row. */
  buildStage() {
    const strip = this.strip, signal = strip.parentElement;
    if (!signal?.classList) return;
    signal.classList.add('board');
    // The undo/redo/Compare/Save tools sit on the title line, beside the preset switcher.
    const bar = document.querySelector('#view-live .editor-heading .headingbuttons');
    for (const id of ['edit-tools', 'savebox']) { const t = document.getElementById(id); if (bar && t && t.parentElement !== bar) bar.append(t); }
    this.buildTempoControl(bar);
  }
  /** The one global tempo (web/tempo.js), compact, in the heading beside the preset tools: the BPM, TAP, and
   *  'Send to pedal'. The same BPM drives the Metronome and the Looper; a change here updates them live. */
  buildTempoControl(bar) {
    const host = isPoster() ? document.querySelector('.topright') : bar;   // poster: the tempo pill up top with the status/skin pills; other skins: in the heading beside the preset tools
    if (!host || host.querySelector('.edtempo')) return;
    const store = this.ui?.tempoStore || globalTempo;
    this.tempoStore = store;
    const box = el('div', 'edtempo');
    box.setAttribute('role', 'group'); box.setAttribute('aria-label', 'Tempo');
    box.innerHTML = `<label class="edtempobpm"><span>Tempo</span><input type="number" min="30" max="300" step="1" data-role="edbpm" aria-label="Tempo in BPM" title="The tempo of the Metronome and the Looper, 30 to 300 BPM"></label><button class="edtap" type="button" data-role="edtap" title="Tap the tempo: the average of the last taps sets the BPM">TAP</button><label class="edsend" title="When on and the GP-5 is connected, a tempo change is tapped to the pedal: it sets the delay times and modulation rates of the current chain to the tap note"><input type="checkbox" data-role="edsend"><span>Send to pedal</span></label>`;
    const input = box.querySelector('[data-role="edbpm"]'), send = box.querySelector('[data-role="edsend"]');
    input.value = store.bpm;
    send.checked = store.sendToPedal;
    input.onchange = () => { store.setBpm(input.value); input.value = store.bpm; };
    box.querySelector('[data-role="edtap"]').onclick = () => { const bpm = store.tap(performance.now()); if (bpm !== null) input.value = bpm; };
    send.onchange = e => store.setSendToPedal(e.target.checked);
    store.subscribe(bpm => { if (document.activeElement !== input) input.value = bpm; });
    store.subscribeSend(on => { send.checked = on; });
    if (host === bar) bar.append(box); else host.prepend(box);
    this._edTempo = box;
  }
  /** Blocks in the board, sized from the room in it: every block, the amp and the cabinet included, is a pedal (a tall 100 x 175
   *  box; the Color skins have three widths). Under the minimum the row scrolls sideways inside the board instead of squeezing the pedals. */
  layoutChain() {
    const strip = this.strip, row = strip.parentElement, blocks = [...strip.children].filter(b => !b.hidden);
    if (!row || !blocks.length || !row.getBoundingClientRect) return;
    if (workbench()) {
      for (const b of blocks) { b.style.removeProperty('width'); b.style.removeProperty('height'); b.style.removeProperty('--bw'); }
      row.style.removeProperty('--gap'); strip.style.removeProperty('--gap');
      row.querySelector?.(':scope > svg.cables')?.remove();
      this.drawPaths();
      return;
    }
    const st = typeof getComputedStyle === 'function' ? getComputedStyle(row) : null;
    const padX = st ? (parseFloat(st.paddingLeft) || 0) + (parseFloat(st.paddingRight) || 0) : 32;
    const padT = st ? parseFloat(st.paddingTop) || 0 : 46, padB = st ? parseFloat(st.paddingBottom) || 0 : 58;
    const ends = [...row.children].filter(e => e !== strip).reduce((t, e) => t + (e.offsetWidth || 0), 0);
    const shape = b => gearShape(b.dataset.kind, b.dataset.size), n = blocks.length;
    const sum = blocks.reduce((t, b) => t + shape(b)[0] * shape(b)[1], 0), tallest = Math.max(...blocks.map(b => shape(b)[1]));
    const W = row.clientWidth - padX - ends - 6, H = row.clientHeight - padT - padB, minU = 196;
    let U = minU, gapPx = 18;
    for (let i = 0; i < 3; i++) {   // the gap follows the pedal size, and the size follows the room left after the gaps
      gapPx = isColor() ? Math.max(28, Math.round(0.14 * U)) : Math.max(14, Math.min(26, Math.round(0.07 * U)));   // the Color pedals stand apart, no jacks between them
      U = Math.max(minU, Math.min(H / tallest, (W - gapPx * (n + 1)) / sum, isPoster() ? Infinity : 380));   // the poster: as big as the board allows
    }
    row.style.setProperty('--gap', `${gapPx}px`); strip.style.setProperty('--gap', `${gapPx}px`);
    for (const b of blocks) { const [a, h] = shape(b); const w = Math.floor(a * h * U); b.style.width = `${w}px`; b.style.height = `${Math.round(h * U)}px`; b.style.setProperty('--bw', `${w}px`); }
    row.querySelector?.(':scope > svg.cables')?.remove();   // no patch cables between the blocks
    // Skin · Poster: the board photo (gear/poster-board.webp) scales with the pedals, so a pedal always covers the same share
    // of it: a pedal is two rail pitches tall (the red frame on the user's reference), here 48.2 % of the photo's height
    // (rails 168 px apart in its 732), centred on the gap between two rails at 58.2 % of its height (color-poster.css).
    // It always bleeds to every edge: when that scale would leave a band, the photo grows to the smallest size that covers
    // the board, and moves only as far as it can without uncovering an edge.
    const stage = isPoster() && row.closest?.('.rigstage'), first = blocks[0];
    if (stage && first) {
      const sr = stage.getBoundingClientRect(), br = first.getBoundingClientRect(), ASPECT = 1920 / 732, SHARE = 0.482, MID = 0.582;   // gear/poster-board.webp
      const ph = Math.max((br.height || U) / SHARE, sr.height, sr.width / ASPECT);
      const y = Math.min(0, Math.max(sr.height - ph, br.top - sr.top + br.height / 2 - ph * MID));
      stage.style.setProperty('--pp-board-h', `${Math.ceil(ph)}px`);
      stage.style.setProperty('--pp-board-y', `${Math.round(y)}px`);
    }
    this.drawPaths();
  }
  /** The routes of SPLIT, RAINSEL and LINESEL under the blocks (chain_paths.js): rails from INPUT, between blocks and
   *  to OUTPUT, drawn in the board's padding (made deep enough for them), scrolling with the row. */
  drawPaths() {
    const strip = this.strip, row = strip.parentElement;
    if (!row?.getBoundingClientRect || typeof document === 'undefined' || !document.createElementNS) return;
    row.querySelector?.(':scope > svg.paths')?.remove();
    const p = this.paths, els = (p?.slots || []).map(s => strip.querySelector?.(`.block[data-slot="${s}"]`));
    if (!p?.arcs.length || els.some(e => !e || e.hidden || !e.offsetParent)) {
      if (row.dataset.padB != null) { row.style.removeProperty('padding-bottom'); delete row.dataset.padB; }
      return;
    }
    const levels = railLevels(p.arcs, els.length), STEP = 13, rails = Math.max(...levels) + 1;
    if (row.dataset.padB == null) row.dataset.padB = String(parseFloat(getComputedStyle(row).paddingBottom) || 0);
    const pad = `${Number(row.dataset.padB) + rails * STEP + 8}px`;
    if (row.style.paddingBottom !== pad) row.style.paddingBottom = pad;
    const rr = row.getBoundingClientRect(), sx = row.scrollLeft, sy = row.scrollTop;
    // A block's bottom includes what hangs under it (the Poster skins' tag row), so the rails pass below that.
    const bottom = e => Math.max(e.getBoundingClientRect().bottom, ...[...e.querySelectorAll(':scope > *')].filter(k => k.offsetParent && !k.classList.contains('gear-halo')).map(k => k.getBoundingClientRect().bottom));
    const box = e => { const r = e.getBoundingClientRect(); return { l: r.left - rr.left + sx, r: r.right - rr.left + sx, b: bottom(e) - rr.top + sy, cx: (r.left + r.right) / 2 - rr.left + sx }; };
    const shown = e => e && e.offsetParent && e.getBoundingClientRect().width > 0;
    const blocks = els.map(box), low = Math.max(...blocks.map(b => b.b));
    const inEl = row.querySelector(':scope > .chainin'), outEl = row.querySelector(':scope > .chainout');
    const inB = shown(inEl) ? box(inEl) : null, outB = shown(outEl) ? box(outEl) : null, last = blocks[blocks.length - 1];
    // A rail leaves a block right of its centre and arrives left of it, so two routes at one block do not overlap.
    const end = (i, arrive) => i === IN ? (inB ? { x: inB.cx, y: inB.b } : { x: blocks[0].l - 8, y: low })
      : i === OUT ? (outB ? { x: outB.cx, y: outB.b } : { x: last.r + 8, y: low })
      : { x: blocks[i].cx + (arrive ? -10 : 10), y: blocks[i].b };
    const NS = 'http://www.w3.org/2000/svg', svg = document.createElementNS(NS, 'svg');
    svg.setAttribute('class', 'paths'); svg.setAttribute('aria-hidden', 'true');
    svg.setAttribute('width', row.scrollWidth); svg.setAttribute('height', row.scrollHeight);
    const TIPS = { clean: 'Path B starts again from the clean guitar', a: 'Path A goes round path B and joins it', dry: 'The clean guitar to the RAIN SELECTOR (DRY)', out: 'The LINE SELECTOR\'s send straight to the output (OUT LEVEL)' };
    p.arcs.forEach((a, k) => {
      const s = end(a.from, false), d = end(a.to, true), y = low + 9 + levels[k] * STEP;
      const g = document.createElementNS(NS, 'g'); g.setAttribute('class', `route ${a.kind}`);
      const path = document.createElementNS(NS, 'path');
      path.setAttribute('d', `M${s.x} ${s.y + 1}V${y}H${d.x}V${d.y + 3}M${d.x - 3.5} ${d.y + 8}L${d.x} ${d.y + 3}L${d.x + 3.5} ${d.y + 8}`);
      const label = document.createElementNS(NS, 'text'); label.setAttribute('x', Math.min(s.x, d.x) + 6); label.setAttribute('y', y - 3); label.textContent = a.label;
      const title = document.createElementNS(NS, 'title'); title.textContent = TIPS[a.kind];
      g.append(title, path, label); svg.append(g);
    });
    row.prepend(svg);
  }
  get attached() { return !!this.live; }
  /** native: the pedal runs the 48 kHz firmware with native NAM (store.js NATIVE_STORAGE). */
  async attach(ask, { native = false } = {}) {
    if (await useCatalog(native)) this.ui.effects?.();
    this.live = new LiveChain(ask); this.pending = new Map(); this.paramWork = null; this.controlDrag = null; this.misses = 0; this.vals = {}; this.clearHistory(); if (wholeCatalog(await loadCatalog())) this.ui.effects?.();
    // Loading a preset replaces the whole chain: what was edited before cannot be undone onto it.
    const load = this.live.loadPreset.bind(this.live), live = this.live;
    live.loadPreset = async (...a) => { try { return await load(...a); } finally { if (this.live === live) this.clearHistory(); } };
    const c = await this.live.chain();
    if (!c) { this.live = null; return false; }
    this.selected = c.order[0]; this.refusalsSeen = c.refusals; await this.render(c); this.poll(); return true;
  }
  detach() { this.ui?.tuner?.stop(); clearTimeout(this.timer); this.timer = null; this.live = null; this.chainState = null; this.pending = new Map(); this.paramWork = null; this.controlDrag = null; this.vals = {}; this.ctlMask = undefined; this.clearHistory(); this.strip.textContent = ''; this.inspector.textContent = ''; this.stripShown = null; }
  /** Pause polling. pause(true) returns a promise that settles when a poll and queued knob values already in flight are over: `await live.pause(true)` before a save, recall or upload so nothing overlaps. */
  pause(on) { this.paused = on; return on ? Promise.allSettled([this.inflight, this.paramWork, this.ctlWork]) : undefined; }
  /** The pedal's refusal count has moved: show its popup once (website edits and pedal edits alike). */
  noteRefusals(c) {
    if (c.refusals == null) return;
    if (this.refusalsSeen != null && c.refusals !== this.refusalsSeen && c.refused) this.ui.limit?.(c.refused);
    this.refusalsSeen = c.refusals;
  }
  /** Take the current count as seen (after a preset load that reports its own error). */
  async ackRefusals() { try { const c = await this.live?.chain(); if (c) this.refusalsSeen = c.refusals; } catch { /* next poll */ } }

  poll() {
    clearTimeout(this.timer);
    this.timer = setTimeout(async () => {
      if (!this.live) return;
      if (!this.busy && !this.paused && !this.pending.size) {
        const run = this.inflight = this.pollOnce();
        try { await run; } catch { /* next round */ } finally { if (this.inflight === run) this.inflight = null; }
        if (!this.live) return;
        if (this.lost) { this.lost = false; this.ui.lost(); return; }
      }
      this.poll();
    }, 1000);
  }
  /** One poll round; every step re-checks that the page has not paused (or detached) meanwhile. */
  async pollOnce() {
    const live = this.live, seq = this.edits || 0; let c = null;
    try { c = await live.chain(); } catch { c = null; }
    if (this.live !== live || this.paused || this.busy || this.pending.size || this.controlDrag || seq !== (this.edits || 0)) return;
    if (!c) { if (++this.misses >= 3) this.lost = true; return; }
    this.misses = 0; this.noteRefusals(c);
    try {
      const o = this.chainState, layout = !o || ['types', 'order', 'enabled'].some(k => o[k].join() !== c[k].join());
      // fw_editor_ready includes pending parameter writes. That brief acknowledgement window is not a menu lock.
      if (!layout && !c.editable && Date.now() - (this.lastParamAt || 0) < 250) return;
      const changed = this.changed(c);
      if (layout || o.editable !== c.editable) {
        if (o && (o.types.join() !== c.types.join() || o.order.join() !== c.order.join())) this.clearHistory();
        await this.render(c, true);
      } else await this.refresh(c);   // a parameter revision must not replace the knob under the pointer
      if (changed) this.ui.changed?.(c);
    } catch { /* next round */ }
  }
  changed(c) {
    const o = this.chainState;
    return !o || o.revision !== c.revision || o.editable !== c.editable || ['types', 'order', 'enabled'].some(k => o[k].join() !== c[k].join());
  }

  /** Read every non-empty block (in parallel) into this.vals, so the pedals can show their own knobs. */
  async loadValues(c, detect = false) {
    if (!this.live) return;
    this.vals ??= {};
    const live = this.live, seq = this.edits || 0, seen = [];
    for (const s of c.order) {
      if (this.live !== live || (this.paused && !this.owned)) return;      // paused (not by the caller) or detached mid-way: stop asking the pedal
      if (!catalog.effects[c.types[s]]) { delete this.vals[s]; continue; }
      let d = null; try { d = await live.slot(s); } catch { d = null; }
      if (d && d.type === NAM && isNative()) try { await live.cab(s); } catch { /* the last one seen stays */ }   // faceEff
      if (d) { seen.push([s, d]); fitSwitch(catalog, d.type, d.values.length); if (useOldPairs(catalog, oldPair(d.type, d.values.length))) this.ui.effects?.(); }   // an earlier Frost: its own GAIN, HPF, LPF and BOOST
    }
    if (this.live !== live || (detect && (seq !== (this.edits || 0) || this.busy || this.pending.size || this.controlDrag || this.paused))) return;
    // A slot the history touches that moved without this page: the pedal was edited elsewhere, undo would write stale values.
    const quiet = detect && seq === (this.edits || 0) && !this.busy && !this.pending.size && !this.stepping && !this.locked;
    for (const [s, d] of seen) {
      const o = this.vals[s];
      if (quiet && o && (o.type !== d.type || o.enabled !== d.enabled || o.values.join() !== d.values.join()) && [...this.hist.undo, ...this.hist.redo].some(e => e.kind !== 'order' && (e.edits || [e]).some(x => x.s === s))) this.clearHistory();
      this.vals[s] = d;
    }
    this.loadedAt = Date.now();
    this.syncCaps();   // an owner's QUALITY read from the pedal moves a tail delay's cap
    this.emitHistory();   // the edit tools follow the values read (All BASS / All GTR)
  }
  /** A 48 kHz NAM that still has a cab of its own (cabSeen: the last answer). */
  ownCab(s) { return isNative() && this.chainState?.types?.[s] === NAM && this.live?.cabSeen?.[s] > 0; }
  /** The effect in block s as its pedal is drawn: with the cab's controls when a NAM has a cab of its own. */
  faceEff(s) { const eff = catalog.effects[this.chainState?.types?.[s]]; return eff && this.ownCab(s) ? { ...eff, ownCab: true } : eff; }
  /** The controls laid over a pedal's art: knobs on the recessed panel (labels under them), two-way switches under it.
   *  Positions are in pedal units; css (rig.css) turns a unit into 1cqw of the block. */
  pedalKit(s, eff, values, editable) {
    if (isColor()) return this.colorKit(s, eff, values, editable);
    const lay = pedalLayout(eff), kit = el('div', 'pedalkit'), nam = isNam(eff) && namCells(eff), cells = nam ? nam.knobs : knobCells(lay.knobs.length), cols = lay.knobs.length <= 3 ? lay.knobs.length : lay.knobs.length === 4 ? 2 : 3;
    const place = (f, x, y, k) => { f.style.setProperty('--x', x); f.style.setProperty('--y', y); if (k) f.style.setProperty('--k', k); const inp = f.querySelector?.('input,select'), sw = f.querySelector?.('.pswitch'); if (inp) inp.disabled = !editable; if (sw) sw.disabled = !editable; kit.append(f); };
    // The cabinet: the IR (CAB) selector on top of its panel and its knobs under it, the two centred together in the panel.
    // The NAM capture: the model selector on top, GAIN / LEVEL / QUALITY in row 1, BASS / MIDDLE / TREBLE in row 2 (gear.js namCells).
    const cab = this.chainState?.types?.[s] === 3 && cells.length, PICK = nam ? { ...nam.pick } : { h: 12, gap: 5, margin: 4 };
    if (cab) { const k = cells[0].k, top = PANEL.y + (PANEL.h - (k * 0.86 + 7 + PICK.gap + PICK.h)) / 2; PICK.y = top; for (const c of cells) c.y = top + PICK.h + PICK.gap; }
    lay.knobs.forEach((pi, j) => {
      const p = eff.params[pi], f = this.field(s, pi, p, values[pi] ?? p.initial, true), lab = f.querySelector?.('.knoblabel');
      if (lab) lab.textContent = p.name.replace(/\s+/g, '').slice(0, cols > 2 ? 6 : 8);
      if (isCabKnob(eff, pi)) f.classList.add('cabknob');
      place(f, cells[j].x, cells[j].y, cells[j].k);
    });
    if (cab || nam) {   // placed by hand: place() would enable the select before the pedal has said which CAB is loaded
      const pick = nam ? this.namPick(s, values[0] ?? eff.params[0].initial, editable) : this.cabPick(s, editable);
      pick.style.setProperty('--x', PANEL.x + PANEL.w / 2); pick.style.setProperty('--y', PICK.y.toFixed(2));
      pick.style.setProperty('--pw', PANEL.w - 2 * PICK.margin); pick.style.setProperty('--ph', PICK.h);
      kit.append(pick);
      if (nam?.cab) {
        const own = this.cabPick(s, editable);
        for (const [k, v] of [['--x', PANEL.x + PANEL.w / 2], ['--y', nam.cab.y], ['--pw', PANEL.w - 2 * PICK.margin], ['--ph', PICK.h]]) own.style.setProperty(k, v);
        kit.append(own);
      }
    }
    const xs = sliderCells(lay.sliders.length);
    lay.sliders.forEach((pi, j) => { const p = eff.params[pi]; const g = sliderGeom(), f = this.sliderField(s, pi, p, values[pi] ?? p.initial); f.style.setProperty('--sh', g.h); place(f, xs[j], g.top); });
    const sc = switchCells(lay.toggles.length);
    lay.toggles.forEach((pi, j) => { const p = eff.params[pi]; place(this.field(s, pi, p, values[pi] ?? p.initial, true), nam ? nam.toggle.x : sc[j], nam ? nam.toggle.y : switchY()); });
    return kit;
  }
  /** The Color pedal's working controls (color.js colorFace: millimetres; here 1 mm = 100 / W cqw). */
  colorKit(s, eff, values, editable) {
    const lay = pedalLayout(eff), F = colorFace(lay), u = 100 / F.W, kit = el('div', 'pedalkit colorkit');
    kit.style.setProperty('--w', F.W); kit.style.setProperty('--swt', F.swText);
    const place = (f, x, y, k) => { f.style.setProperty('--x', (x * u).toFixed(3)); f.style.setProperty('--y', (y * u).toFixed(3)); if (k) f.style.setProperty('--k', (k * u).toFixed(3)); const inp = f.querySelector?.('input,select'), sw = f.querySelector?.('.pswitch'); if (inp) inp.disabled = !editable; if (sw) sw.disabled = !editable; kit.append(f); };
    lay.knobs.forEach((pi, j) => {
      const p = eff.params[pi], c = F.knobs[j], f = this.field(s, pi, p.labels ? { ...p, knob: true } : p, values[pi] ?? p.initial, true), lab = f.querySelector?.('.knoblabel'), kn = f.querySelector?.('.knob');
      if (lab) lab.textContent = knobLabel(p);
      if (kn) kn.innerHTML = colorKnobHtml();
      if (c.up !== undefined) f.classList.add(c.up ? 'label-up' : 'label-down');
      if (isCabKnob(eff, pi)) f.classList.add('cabknob');
      place(f, c.x, c.y - c.k / 2, c.k);
      if (pi === lay.display && F.display) {   // the tap tempo control (delay time, modulation rate) on the pedal's display follows its knob
        const box = el('div', 'colordisplay'), inp = f.querySelector?.('input'), out = f.querySelector?.('output'), show = () => { const cap = inp && this.timeCap(s, pi, Number(inp.value)); box.innerHTML = displaySvg(cap ? cap.ms : inp?.value ?? p.initial, p); box.title = cap ? cap.why : ''; };   // a tail delay past its room: the time it plays
        show();
        if (out && typeof MutationObserver === 'function') new MutationObserver(show).observe(out, { childList: true, characterData: true, subtree: true });
        const D = F.display; box.style.left = `${D.x * u}cqw`; box.style.top = `${D.y * u}cqw`; box.style.width = `${D.w * u}cqw`; box.style.height = `${D.h * u}cqw`; kit.append(box);
      }
    });
    if (lay.model && F.display) {   // the NAM capture: its model list opens from the screen at the top
      const D = F.display, box = el('div', 'colordisplay nampick'), face = el('div', 'namface'), sel = this.modelSelect(s, values[0] ?? eff.params[0].initial, false);
      const show = () => { const i = Number(sel.value), m = this.ui.models?.() || {}; face.innerHTML = modelSvg(i, m[i]?.label || (i === 0 ? (isNative() ? 'No capture' : 'Built-in default') : isNative() && this.ui.filesUnknown?.() ? 'Stored' : 'Empty'), D.w, D.h); sel.title = sel.options[sel.selectedIndex]?.text || ''; };
      sel.addEventListener('sync', show); sel.addEventListener('change', show); sel.disabled = !editable;
      box.style.left = `${D.x * u}cqw`; box.style.top = `${D.y * u}cqw`; box.style.width = `${D.w * u}cqw`; box.style.height = `${D.h * u}cqw`;
      box.append(face, sel); kit.append(box); show();
      if (F.cab) {   // the 48 kHz firmware: the NAM block's own cab, on the second screen
        const C = F.cab, pick = this.cabScreen(s, editable, C.w, C.h);
        pick.style.width = `${C.w * u}cqw`; pick.style.height = `${C.h * u}cqw`; place(pick, C.x + C.w / 2, C.y);
      }
    }
    if (lay.pick >= 0 && F.display) {   // a long list of named choices (CLEARCOAT's rooms): the list opens from the screen, like the cabinet's IR
      const pi = lay.pick, p = eff.params[pi], D = F.display, box = el('div', 'colordisplay nampick'), face = el('div', 'namface'), sel = el('select');
      p.labels.forEach((l, k) => sel.add(new Option(l, p.min + k)));
      sel.id = `m-${s}-${pi}`; sel.value = values[pi] ?? p.initial; sel.dataset.p = pi; sel.disabled = !editable; sel.setAttribute('aria-label', knobLabel(p));
      const show = () => { const l = p.labels[Number(sel.value) - p.min] ?? ''; face.innerHTML = modelSvg(-1, l, D.w, D.h); sel.title = `${p.name}: ${l}`; };
      sel.addEventListener('sync', show); sel.addEventListener('change', () => { show(); this.queue(s, pi, Number(sel.value)); });
      box.style.left = `${D.x * u}cqw`; box.style.top = `${D.y * u}cqw`; box.style.width = `${D.w * u}cqw`; box.style.height = `${D.h * u}cqw`;
      box.append(face, sel); kit.append(box); show();
    }
    const xs = sliderXs(lay.sliders.length, F.W);
    lay.sliders.forEach((pi, j) => { const p = eff.params[pi], f = this.sliderField(s, pi, p, values[pi] ?? p.initial); f.style.setProperty('--sh', (F.slider.h * u).toFixed(3)); place(f, xs[j], F.slider.top); });
    lay.toggles.forEach((pi, j) => {
      const p = eff.params[pi], c = F.switches[j], f = this.field(s, pi, p, values[pi] ?? p.initial, true), sw = f.querySelector?.('.pswitch'), lab = f.querySelector?.('.knoblabel'), [up, down] = switchText(p);
      if (sw) sw.innerHTML = toggleHtml();
      if (lab) lab.textContent = up;
      if (eff.loadBy?.param === pi) (sw || f).title = costList(catalog, eff);
      f.append(el('span', 'swdown', down)); place(f, c.x, c.y - (F.swH || 14) / 2);
    });
    // a lever (color.js LEVER, colorFace levers): the bat points at the choice, the choices listed beside it; a press on a
    // choice picks it, a press on the bat moves to the next one (round). Value, keyboard and 'sync' stay on a <select>.
    (lay.selectors || []).forEach((pi, j) => {
      const p = eff.params[pi], L = F.levers[j], n = p.labels.length, cq = mm => `${(mm * u).toFixed(3)}cqw`, id = `m-${s}-${pi}`;
      const f = el('div', 'field leverfield'), inp = el('select', 'togglevalue'), name = el('label', 'levername', leverName(p)), bat = el('button', 'lever');
      p.labels.forEach((l, k) => inp.add(new Option(l, p.min + k)));
      inp.id = id; inp.value = values[pi] ?? p.initial; inp.dataset.p = pi; inp.disabled = !editable; name.htmlFor = id;
      f.style.left = cq(L.x); f.style.top = cq(L.y); f.style.width = cq(L.w); f.style.height = cq(L.h);
      name.style.fontSize = cq(LEVER.name); name.style.top = cq(L.name.y - L.y - LEVER.name * .8);
      const b = LEVER.bat, bh = b * LEVER_NUT.h;
      bat.type = 'button'; bat.innerHTML = toggleHtml(); bat.disabled = !editable; bat.tabIndex = -1;
      Object.assign(bat.style, { left: cq(L.piv.x - L.x - b * LEVER_NUT.x), top: cq(L.piv.y - L.y - bh * LEVER_NUT.y), width: cq(b), height: cq(bh), transformOrigin: `${LEVER_NUT.x * 100}% ${LEVER_NUT.y * 100}%` });
      const opts = p.labels.map((l, k) => {
        const o = el('button', 'leveropt', l), O = L.opts[k];
        o.type = 'button'; o.tabIndex = -1; o.disabled = !editable; o.style.fontSize = cq(LEVER.opt); o.style.left = cq(O.x - L.x); o.style.top = cq(O.y - L.y - LEVER.opt * .6);
        o.onclick = e => { e.stopPropagation(); set(k); };
        if (eff.loadBy?.param === pi) o.title = costList(catalog, eff).split(', ')[k] || '';
        return o;
      });
      const show = () => {
        const v = Math.round(Number(inp.value) - p.min), t = `${p.name}: ${p.labels[v] ?? ''}`;
        bat.style.transform = `rotate(${(L.opts[v] || L.opts[0]).a.toFixed(1)}deg)`; bat.title = t; bat.setAttribute('aria-label', t);
        opts.forEach((o, k) => o.setAttribute('aria-pressed', String(k === v)));
      };
      const set = k => { if (inp.disabled) return; inp.value = p.min + k; show(); this.queue(s, pi, Number(inp.value)); };
      bat.onclick = e => { e.stopPropagation(); set((Math.round(Number(inp.value) - p.min) + 1) % n); };
      inp.addEventListener('change', () => { show(); this.queue(s, pi, Number(inp.value)); });
      inp.addEventListener('sync', show);
      f.append(name, inp, bat, ...opts); show(); kit.append(f);
    });
    return kit;
  }
  /** The Color cabinet: VOL, LOW CUT and HIGH CUT knobs at the top and the IR (CAB) selector on its screen. */
  cabKit(s, eff, values, editable) {
    const kit = el('div', 'pedalkit cabkit colorkit'), spots = cabSpots(), CK = spots.knobs, CP = spots.pick;
    const place = (f, x, y, k) => { f.style.setProperty('--x', x); f.style.setProperty('--y', y); if (k) f.style.setProperty('--k', k); kit.append(f); };
    eff.params.slice(0, 3).forEach((p, i) => {
      const f = this.field(s, i, p, values[i] ?? p.initial, true), inp = f.querySelector?.('input'), lab = f.querySelector?.('.knoblabel');
      if (inp) inp.disabled = !editable;
      kit.style.setProperty('--w', spots.w); f.classList.add('label-up'); if (lab) lab.textContent = knobLabel(p);
      const kn = f.querySelector?.('.knob'); if (kn) kn.innerHTML = colorKnobHtml();
      place(f, CK[i].x, CK[i].y, CK[i].k);
    });
    // the IR list over the screen: the screen shows the chosen IR like the NAM capture's model (number small, name big)
    place(this.cabScreen(s, editable, spots.w - 2 * SCREEN.cab, SCREEN.h), CP.x, CP.y);
    return kit;
  }
  /** The cabinet list over a screen of w x h mm that shows the chosen one, like the NAM capture's model screen. */
  cabScreen(s, editable, w, h) {
    const pick = this.cabPick(s, editable), sel = pick.querySelector?.('select'), face = el('div', 'namface');
    const show = () => { const t = sel?.options?.[sel.selectedIndex]?.text || '', m = /^(\d+)\s*·\s*(.*)$/.exec(t); face.innerHTML = modelSvg(m ? Number(m[1]) : t === 'No cab' ? -1 : 0, m ? m[2] : t.replace('…', '').trim(), w, h); };
    if (sel) { sel.addEventListener('change', () => setTimeout(show)); sel.addEventListener('cabfill', show); }
    pick.classList.add('facepick'); pick.prepend(face); show();
    return pick;
  }
  /** The NAM model selector on the capture pedal (legacy drawn-gear layout): the cabinet's screen style, on top of the panel. It is
   *  the same list as the strip's and the Color screen's (modelSelect), so queue() and the poll's 'sync' keep it equal to the pedal. */
  namPick(s, value, editable) {
    const pick = el('div', 'field cabpick nampick'), sel = this.modelSelect(s, value, false);
    sel.disabled = !editable; pick.append(sel);
    const title = () => { sel.title = `NAM model: ${sel.options[sel.selectedIndex]?.text || ''}`; };
    sel.addEventListener('sync', title); sel.addEventListener('change', title); title();
    return pick;
  }
  /** The IR (CAB) selector on a cabinet pedal (every skin): "00 · Built in", the stored cabinets and "Add a cabinet…". It
   *  registers its refill in this.cabFace, so the poll (syncCabs) and refreshCabNames keep it up to date. */
  cabPick(s, editable) {
    const pick = el('div', 'field cabpick'), sel = el('select'); sel.disabled = true; sel.setAttribute('aria-label', 'Cabinet IR (CAB)');
    sel.add(new Option('CAB …', '')); pick.append(sel);
    this.cabFace ??= {};
    const nam = this.chainState?.types?.[s] === NAM; if (nam) sel.setAttribute('aria-label', 'Cab after the NAM capture');
    this.live?.cab(s).then(cab => {
      if (sel.isConnected === false) return;   // the board was drawn again meanwhile
      if (!cab) { sel.options[0].text = nam ? 'CAB: set on the pedal' : 'CAB: needs IR firmware'; sel.title = this.noCabText(); sel.dispatchEvent(new Event('cabfill')); return; }
      const fill = c => {
        const keep = sel.value;
        sel.textContent = '';
        for (const [i, text, own] of this.cabChoices(s, c)) if (own || i === 0 || (nam && i === 1) || c.number === i) sel.add(new Option(own || !/Empty/.test(text) ? text : `${text.slice(0, 5)}Empty`, i));
        if (this.ui.addFile && !nam) sel.add(new Option('Add a cabinet…', 'add'));
        if (nam) pick.parentNode?.querySelectorAll?.('.cabknob').forEach(f => { const none = c.number === 0, inp = f.querySelector?.('input'); f.classList.toggle('nocab', none); if (inp) inp.disabled = none || !editable; f.title = none ? 'Choose a cab to use this control.' : ''; });
        sel.value = c.number; sel.dataset.now = c.number; sel.disabled = !editable; sel.title = nam ? `Cab after the capture: ${sel.options[sel.selectedIndex]?.text || ''}` : `CAB ${String(c.number).padStart(2, '0')}${c.exists ? ` · ${c.name}` : ''}`;
        if (keep !== '' && keep !== String(c.number)) sel.blur?.();
        sel.dispatchEvent(new Event('cabfill'));   // the Color cabinet's screen shows the IR picked
      };
      let last = cab; const refill = c => { last = c || last; fill(last); };
      refill(cab); this.cabFace[s] = refill;
      sel.onchange = () => {
        if (sel.value === 'add') { sel.value = sel.dataset.now; this.ui.addFile('cabs', s); return; }
        this.act(() => this.live.setCab(s, Number(sel.value)), 'cabinet', true);
      };
    }).catch(() => { sel.options[0].text = 'CAB unavailable'; });
    return pick;
  }
  /** Poll: the IR selectors on the cabinet pedals follow the pedal (a CAB picked there, a cabinet loading). One being used is left alone. */
  async syncCabs(c) {
    for (const [k, fill] of Object.entries(this.cabFace || {})) {
      const s = Number(k);
      if (!hasCab(c.types?.[s]) || this.busy || this.paused || this.pending.size) continue;
      let cab = null; try { cab = await this.live?.cab(s); } catch { cab = null; }
      if (cab && c.types[s] === NAM && !cab.number) { delete this.cabFace[s]; this.redraw(); continue; }   // its own cab is gone
      if (cab && !this.busy && !this.paused && !document.activeElement?.closest?.('.cabpick')) try { fill(cab); } catch { /* a board drawn again since */ }
    }
  }
  /** The cabinet list changed (read from the pedal after the board was drawn, or a cabinet added or removed): the IR
   *  selectors on the cabinets list them again. One being used right now is left alone. */
  refreshCabNames() {
    if (typeof document !== 'undefined' && document.activeElement?.closest?.('.cabpick')) return;   // its list is open: the next poll refreshes it
    for (const fill of Object.values(this.cabFace || {})) try { fill(); } catch { /* a board drawn again since */ }
    this.strip?.querySelectorAll?.('.nampick select').forEach(sel => { if (document.activeElement !== sel) sel.dispatchEvent(new Event('sync')); });   // the NAM model screens list the models just read
  }
  closeMore(focusBack = false) {
    const pop = this.strip?.querySelector?.('.morepop'); if (!pop) return;
    const b = pop.closest('.block'); pop.remove(); b?.classList.remove('more-open');
    const btn = b?.querySelector('.block-more'); btn?.setAttribute('aria-expanded', 'false'); if (focusBack) btn?.focus({ preventScroll: true });
    this.moreSlot = null;
  }
  /** "More controls": what did not fit on the pedal (choices, extra knobs, the NAM model or cabinet pick) and Replace / Remove, in a
   *  small popover over the block. It closes on Escape, on a click elsewhere and when the board is drawn again. */
  async openMore(b, s) {
    const same = this.moreSlot === s && b.querySelector('.morepop');
    this.closeMore(); if (same) return;
    const c = this.chainState, type = c?.types[s], eff = catalog && this.faceEff(s); if (!eff) return;
    const d = this.vals?.[s] ?? await this.live.slot(s), values = d?.values || [], inStrip = s === this.stripSlot();   // no skin shows the strip now (stripOn)
    const rest = pedalLayout(eff).rest, idx = inStrip ? [] : rest;   // the strip already has every control of its block
    const pop = el('div', 'morepop'); pop.setAttribute('role', 'group'); pop.setAttribute('aria-label', `More controls: ${eff.name}`);
    const head = el('div', 'morehead'), close = el('button', 'morex', '✕'); close.type = 'button'; close.setAttribute('aria-label', 'Close'); close.onclick = e => { e.stopPropagation(); this.closeMore(true); };
    head.append(el('b', '', niceName(eff.name)), close);
    const body = el('fieldset', 'morebody'); body.disabled = !c.editable;
    // The NAM model selector is on the capture pedal itself (pedalKit, namPick) in every skin, so it is not repeated here.
    // legacy drawn-gear layout: the CAB selector is on the cabinet pedal itself (pedalKit), so it is not repeated here.
    if ((type === IR || this.ownCab(s)) && !inStrip && isColor()) { const cab = await this.live.cab(s); body.append(cab ? this.cabField(s, cab) : el('p', 'noparams', this.noCabText())); }
    const knobs = el('div', 'moreknobs');
    for (const i of idx) knobs.append(this.field(s, i, eff.params[i], values[i] ?? eff.params[i].initial));
    if (knobs.children.length) body.append(knobs);
    if (!body.children.length) body.append(el('p', 'noparams', inStrip && (rest.length || type === 33 || type === 3) ? 'Its other controls are in the strip below.' : 'Everything is on the pedal.'));
    const acts = el('div', 'moreacts'), swap = el('button', 'btn small ghost', 'Replace effect'), rm = el('button', 'btn small danger', 'Remove');
    swap.type = rm.type = 'button'; swap.disabled = rm.disabled = !c.editable;
    swap.onclick = async e => { e.stopPropagation(); this.closeMore(); await this.select(s); this.openLibrary(); };
    rm.onclick = async e => { e.stopPropagation(); this.closeMore(); this.removeBlock(c, s, eff); };
    acts.append(swap, rm);
    pop.append(head, body, acts);
    if (this.chainState !== c || !b.isConnected) return;
    b.append(pop); b.classList.add('more-open');
    const sr = this.strip.parentElement?.getBoundingClientRect?.(), pr = pop.getBoundingClientRect();   // keep the popover inside the board
    if (sr) {
      let dx = 0, dy = 0; if (pr.right > sr.right - 8) dx = sr.right - 8 - pr.right; if (pr.left + dx < sr.left + 8) dx = sr.left + 8 - pr.left;
      if (!isColor()) {   // it grows to its content (rig.css): lift it when it would pass the bottom of the board, cap it with a scroll when the board is too short
        const room = sr.height - 16, h = Math.min(pr.height, room); if (pr.height > room) pop.style.maxHeight = `${Math.floor(room)}px`;
        if (pr.top + h > sr.bottom - 8) dy = sr.bottom - 8 - (pr.top + h); if (pr.top + dy < sr.top + 8) dy = sr.top + 8 - pr.top;
      }
      if (dx || dy) pop.style.translate = `${Math.round(dx)}px ${Math.round(dy)}px`;
    }
    b.querySelector('.block-more')?.setAttribute('aria-expanded', 'true'); this.moreSlot = s;
    (body.querySelector('input,select') || swap).focus?.({ preventScroll: true });
  }
  /** render() from inside an operation that paused polling (exclusive() in app.js: a recall, Compare): that operation owns
   *  the pedal, so the knob values are read now instead of showing the old ones until the next poll. */
  /** Empty a block, once the player says yes. */
  async removeBlock(c, s, eff) {
    const pos = c.order.indexOf(s), what = workbench() ? 'It leaves the chain and the blocks after it close up.' : `Block ${pos + 1} becomes empty.`;
    const yes = this.ui.confirm ? await this.ui.confirm(`Remove ${eff.name}?`, `${what} Like every live edit, this is not saved until you save a preset on the pedal.`) : confirm(`Remove ${eff.name}?`);
    if (!yes) return;
    const f = this.filledOrder(c), i = f.indexOf(s), next = f[i + 1] ?? f[i - 1];
    await this.loadInto(s, EMPTY);
    if (workbench() && next != null && this.chainState?.types[s] === EMPTY && this.selected === s) await this.select(next);   // keep an effect selected
  }
  async renderOwned(c) { this.owned = true; try { return await this.render(c); } finally { this.owned = false; } }
  /** Draw the board again as it is (the tuner pedal came or went). */
  redraw() { if (this.live && this.chainState) this.render(this.chainState); }
  async render(c, detect = false) {
    const seq = this.edits || 0;
    const mark = this.renderMark = (this.renderMark || 0) + 1;
    try { await this.loadValues(c, detect); } catch { /* the pedals show their default knob values */ }
    await this.loadCtl();
    if (mark !== this.renderMark || !this.live || (detect && (seq !== (this.edits || 0) || this.paused || this.busy || this.pending.size || this.controlDrag))) return;
    this.chainState = c;
    this.ui.state(c.editable ? 'Live: changes apply immediately.' : 'The pedal is busy (a menu or transfer). Editing resumes when it is idle.');
    if (!c.order.includes(this.selected)) this.selected = c.order[0];
    const was = document.activeElement, back = was && this.strip.contains?.(was) ? { slot: was.closest?.('.block')?.dataset.slot, sw: was.classList?.contains('block-sw') } : null;
    this.strip.textContent = ''; this.cabFace = {};   // the IR selectors of the board drawn now register again
    // Skin · Poster shows one free place only (the first): another appears as pedals fill the board, up to the ninth block
    const spare = isPoster() ? c.order.filter(s => !catalog.effects[c.types[s]]).slice(1) : [];
    // and that free place is always the last one on the board, wherever a pedal was removed (an empty block passes the
    // sound through, so its place in the chain changes nothing); the pedals keep their order and their chain numbers
    // Skin · Frost (free chain): the loaded effects close up in signal order, then one "Add effect" card while a block is free.
    // Effects are inserted anywhere from the palette (insertAt); empty blocks stay hidden wherever they sit in the pedal's order.
    const filled = this.filledOrder(c), tail = c.order.find(s => !filled.includes(s));
    const shown = workbench() ? [...filled, ...(tail != null ? [tail] : [])]
      : isPoster() ? [...c.order.filter(s => catalog.effects[c.types[s]]), ...c.order.filter(s => !catalog.effects[c.types[s]])] : c.order;
    if (workbench() && !shown.includes(this.selected)) this.selected = shown[0];
    this.shownOrder = shown;
    // The routes the selectors make (chain_paths.js): the loaded blocks in signal order; empty ones pass the sound through.
    { const slots = shown.filter(s => catalog.effects[c.types[s]]), r = chainPaths(slots.map(s => c.types[s])); this.paths = { slots, ...r }; this.lanes = new Map(slots.map((s, i) => [s, r.lanes[i]])); }
    if (this.ui.tuner?.shown) this.strip.append(this.ui.tuner.element());   // before the chain; not one of its blocks
    shown.forEach(s => {
      const pos = workbench() ? shown.indexOf(s) : c.order.indexOf(s);
      const type = c.types[s], eff = this.faceEff(s), empty = !eff, on = !!c.enabled[s], kind = gearKind(type, eff), join = joinsSplit(c.types, c.order, s);
      const shownName = join ? JOIN_NAME : eff ? niceName(eff.name) : '';
      // A group, not a button: it holds the switch, the model name and the knobs, which are buttons and inputs themselves.
      const b = el('div', 'block' + (empty ? ' empty' : on ? '' : ' off') + (empty && workbench() ? ' tail' : '') + (s === this.selected ? ' active' : ''));
      b.setAttribute('role', 'group'); b.tabIndex = 0; b.dataset.slot = s; b.dataset.kind = kind; if (!empty) b.dataset.cat = eff.category;
      if (!empty && isColor()) b.dataset.size = pedalLayout(eff).size;
      if (s === this.selected) b.setAttribute('aria-current', 'true');
      if (!empty) { b.style.setProperty('--effect-color', effectColor(catalog, eff.category)); b.style.setProperty('--ink', inkOn(catalog.colors[eff.category])); }
      b.setAttribute('aria-label', `Block ${pos + 1}: ${empty ? 'empty' : `${eff.name}, ${on ? 'on' : 'off'}`}`);
      const art = el('span', 'gear-art'); if (!workbench()) art.innerHTML = gearSvg(type, eff, empty ? '' : catalog.colors[eff.category], on, { bare: true });
      b.append(el('span', 'gear-halo'), art);
      const lane = this.lanes.get(s);
      if (lane) { const tag = el('span', `block-path ${lane === 'A+B' ? 'ab' : lane.toLowerCase()}`, lane); tag.title = LANE_TIPS[lane]; b.append(tag); b.dataset.lane = lane; }
      if (workbench()) {
        const meta = el('div', 'workbench-meta');
        const family = empty ? '+' : kind === 'cab' ? 'CAB' : kind === 'capture' ? 'NAM' : kind === 'amp' ? 'AMP' : WORKBENCH_FAMILY[eff.category] || 'FX';
        if (eff) {
          const ctl = el('button', 'btn ghost small block-tagsw chain-ctl', 'CTL');
          ctl.type = 'button'; ctl.dataset.slot = s; ctl.setAttribute('role', 'switch');
          ctl.setAttribute('aria-label', `${eff.name} in the CTL group`); this.paintCtl(ctl, c);
          ctl.onclick = e => { e.stopPropagation(); this.toggleCtl(s); };
          meta.append(ctl);
        } else meta.append(el('span', '', `${filled.length} / ${c.order.length}`));
        meta.append(el('span', '', family));
        const name = el('strong', 'workbench-name', empty ? 'Add effect' : shownName);
        if (!empty) keepName(name);
        b.title = empty ? 'Add an effect at the end of the chain (or drag one here from the effects list)' : join ? `${eff.name}: joins the two paths of the SPLIT before it` : eff.name;
        b.append(meta, name);
        if (empty) b.append(el('span', 'workbench-drophint', 'or drop one here'));
        if (eff) { const icon = el('span', 'workbench-icon'); icon.innerHTML = workbenchIcon(eff); b.insertBefore(icon, name); }
      }
      // Under the first free place: what the whole chain takes of the DSP.
      if (empty && catalog.dsp && (isPoster() || workbench()) && s === shown.find(x => !catalog.effects[c.types[x]])) { const sum = el('span', 'block-total'); sum.append('Total ', el('span', 'block-sum')); b.append(sum); this.paintTotal(b); }
      if (empty && isPoster()) { if (spare.includes(s)) b.hidden = true; }   // the grey pedal (knob, footswitch, "empty slot") is all picture: a click opens the effects
      else if (empty) b.append(el('span', 'gear-chip', `${pos + 1}`), el('span', 'gear-name', 'Empty slot'));
      else {
        // Under the pedal: its model, a button that opens the picker.
        const model = el('button', 'block-model'); model.type = 'button'; model.disabled = !c.editable;
        model.title = `${niceName(eff.name)} - change the effect model (M)`; model.setAttribute('aria-label', `${eff.name}: choose another effect`);
        model.append(el('span', 'block-dot'), el('span', 'block-model-name', shownName), el('span', 'block-caret', '▾'));
        model.onclick = async e => { e.stopPropagation(); await this.select(s); this.openLibrary(); };
        // Under the model: the switch and its state, and the button for the controls that did not fit on the pedal.
        const foot = el('div', 'block-foot'), row = el('div', 'block-state');
        const sw = el('button', 'block-sw'); sw.type = 'button'; sw.setAttribute('role', 'switch'); sw.setAttribute('aria-checked', on);
        sw.setAttribute('aria-label', `${eff.name} on`); sw.title = 'Switch this block on or off (Space)'; sw.disabled = !c.editable;
        sw.append(el('span', 'block-sw-thumb'));
        sw.onclick = e => { e.stopPropagation(); if (this.selected !== s) this.select(s); this.toggle(s, sw.getAttribute('aria-checked') !== 'true'); };
        const more = el('button', 'block-more', '⋯'); more.type = 'button'; more.title = 'More controls'; more.setAttribute('aria-label', `More controls: ${eff.name}`); more.setAttribute('aria-haspopup', 'true'); more.setAttribute('aria-expanded', 'false');
        more.onclick = e => { e.stopPropagation(); if (this.selected !== s) this.select(s); this.openMore(b, s); };
        // Every block (the amp and the cabinet too) is a pedal, switched with the footswitch drawn on it: no slide switch under it.
        row.append(el('span', 'block-state-text', stateText(eff, on)), more);
        if (workbench()) row.prepend(sw);
        foot.append(row);
        b.append(model, foot);
        if (isPoster()) {   // Skin · Poster: no state line under the tag; beside it a bin empties the block, and ⋯ stays only for a pedal with more controls than it shows
          const bin = el('button', 'block-trash'); bin.type = 'button'; bin.disabled = !c.editable;
          bin.title = `Remove ${niceName(eff.name)}`; bin.setAttribute('aria-label', `Remove ${eff.name}`);
          bin.innerHTML = '<svg viewBox="0 0 20 20" width="15" height="15" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3.5 5.5h13M8 5.5V3.8h4v1.7M5.2 5.5l.9 11h7.8l.9-11M8.4 8.5v5.5M11.6 8.5v5.5"/></svg>';
          bin.onclick = e => { e.stopPropagation(); this.removeBlock(c, s, eff); };
          // the tag is the family's code as the pedal's screen shows it (DLY), with the firmware's colour for the dot; it still opens the effects
          const cat = Math.max(0, Math.min(8, eff.category | 0)), fam = String(catalog.categories?.[eff.category] || '').split(' /')[0], code = join ? 'A+B' : FAMILY_CODE[eff.category] || fam.slice(0, 3);
          b.style.setProperty('--pp-dot', SCREEN_COLORS[cat]);
          model.replaceChildren(el('span', 'block-dot'), el('span', 'block-fam', code));
          if (catalog.dsp) { const dsp = el('span', 'block-dsp'); dsp.append(el('span', 'block-dspn'), el('span', 'block-dspu', ' DSP')); model.append(dsp); }
          model.title = `${join ? `${niceName(eff.name)}, joins the SPLIT's two paths` : niceName(eff.name)} (${fam.toLowerCase()})${catalog.dsp ? `, ${costText(catalog, eff)}` : ''}${eff.offDsp ? `. ${offDspText}` : ''} - change the effect (M)`; model.setAttribute('aria-label', `${eff.name}, ${fam.toLowerCase()}: choose another effect`);
          this.paintDsp(b, s);
          // what the tag has room for, the fullest first: the cost with "DSP" and CTRL on the switch, without CTRL, the bare
          // percent, that without the dot, no cost, and then the code without the dot
          const famEl = model.querySelector('.block-fam'), over = () => famEl.scrollWidth > famEl.clientWidth + 1, fit = () => { for (const [ctrl, ...hide] of [[true], [false], [false, 'nounit'], [false, 'nounit', 'tight'], [false, 'nounit', 'nodsp'], [false, 'nounit', 'nodsp', 'short']]) { b.classList.toggle('tagctrl', ctrl); for (const k of ['nounit', 'tight', 'nodsp', 'short']) model.classList.toggle(k, hide.includes(k)); if (!over()) break; } };
          requestAnimationFrame(fit);
          if (typeof ResizeObserver === 'function') new ResizeObserver(fit).observe(model);
          // then the CTL switch: the block in the preset's CTL group or not (the footswitch switches the group in FOOTSWITCH CTL)
          const tsw = el('button', 'block-tagsw'); tsw.type = 'button'; tsw.setAttribute('role', 'switch'); tsw.dataset.slot = s;
          tsw.setAttribute('aria-label', `${eff.name} in the CTL group`);
          tsw.append(el('span', 'tagswlabel', 'CTRL'), el('span', 'tagswtrack'));
          this.paintCtl(tsw, c);
          tsw.onclick = e => { e.stopPropagation(); this.toggleCtl(s); };
          b.append(tsw, bin);
          if (isColor() && (pedalLayout(eff).rest || []).length) { more.classList.add('side'); b.append(more); b.classList.add('has-more'); }
        }
        if (!isColor() && !workbench()) {   // gear.js pedalSvg: the footswitch at (50, 153) of a 100 x 175 pedal, 1 unit = 1cqw
          sw.classList.add('footsw'); sw.style.left = '50cqw'; sw.style.top = '153cqw'; sw.style.width = sw.style.height = '24cqw';
          b.append(sw);
        }
        if (isColor()) {   // the footswitch on the picture is the switch (a wide pedal has two: the second one presses the first)
          const F = colorFace(pedalLayout(eff)), u = 100 / F.W;
          F.feet.forEach((f, i) => {
            const p = i ? el('button', 'foot2') : sw;
            if (i) { p.type = 'button'; p.tabIndex = -1; p.setAttribute('aria-hidden', 'true'); p.disabled = !c.editable; p.onclick = e => { e.stopPropagation(); sw.click(); }; }
            p.classList.add('footsw'); p.style.left = `${(f.x * u).toFixed(2)}cqw`; p.style.top = `${(f.y * u).toFixed(2)}cqw`; p.style.width = p.style.height = `${(f.k * u).toFixed(2)}cqw`;
            b.append(p);
          });
        }
        // The working knobs and switches sit ON the pedal's panel (same controls as the amp strip's); the Color cabinet has its own.
        if (!workbench()) {
          if (kind === 'cab' && isColor()) b.append(this.cabKit(s, eff, this.vals?.[s]?.values || [], c.editable));
          else b.append(this.pedalKit(s, eff, this.vals?.[s]?.values || [], c.editable));
        }
        // A press on a control must not start dragging the pedal (and so must not reorder the chain).
        b.addEventListener('pointerdown', e => {
          if (!e.target.closest?.('.block-foot, .block-model, .pedalkit, .morepop, .footsw, .block-tagsw')) return;
          b.draggable = false;
          const restore = () => { b.draggable = c.editable; removeEventListener('pointerup', restore, true); removeEventListener('pointercancel', restore, true); };
          addEventListener('pointerup', restore, true); addEventListener('pointercancel', restore, true);
        });
      }
      b.onclick = async () => {
        await this.select(s);
        if (empty && c.editable) this.openLibrary(true);
      };
      // Drag a block onto another position to reorder the chain (7E 1F).
      b.draggable = c.editable && !(empty && workbench());
      // An effect card dragged from the library onto a block loads it there (7E 15).
      b.ondragstart = e => {
        if (e.target !== b) { e.preventDefault(); return; }
        this.dragging = s; b.classList.add('dragging'); e.dataTransfer.effectAllowed = 'move'; e.dataTransfer.setData('text/plain', String(s));
      };
      b.ondragend = () => this.clearDrag();
      if (workbench()) {   // the row works out insert / move / replace for the whole chain (constructor, dropTarget)
        if (empty) b.setAttribute('aria-label', `Add an effect at the end of the chain (${filled.length} of ${c.order.length} blocks in use)`);
        b.onclick = async () => { await this.select(s); if (empty && c.editable) this.openLibrary(true); };
        this.strip.appendChild(b); return;
      }
      b.ondragover = e => {
        if (this.dragEffect != null) {
          if (!this.chainState?.editable) return;
          e.preventDefault(); e.dataTransfer.dropEffect = 'copy'; b.classList.add('dropinto'); return;
        }
        if (this.dragging == null || this.dragging === s) return;
        e.preventDefault(); e.dataTransfer.dropEffect = 'move';
        const after = c.order.indexOf(s) > c.order.indexOf(this.dragging);
        b.classList.toggle('dropafter', after); b.classList.toggle('dropbefore', !after);
      };
      b.ondragleave = e => { if (!b.contains(e.relatedTarget)) b.classList.remove('dropbefore', 'dropafter', 'dropinto'); };
      b.ondrop = e => {
        e.preventDefault(); const from = this.dragging, t = this.dragEffect; this.clearDrag();
        if (t != null) this.loadInto(s, t);
        else if (from != null && from !== s) this.moveTo(from, c.order.indexOf(s));
      };
      this.strip.appendChild(b);
    });
    this.moreSlot = null;
    this.layoutChain();
    if (typeof requestAnimationFrame === 'function') requestAnimationFrame(() => this.layoutChain());   // once the page has laid the board out
    this.renderLibrary(); this.renderPalette();
    if (back) { const blk = this.strip.querySelector(`[data-slot="${back.slot}"]`); (back.sw ? blk?.querySelector('.block-sw') : blk)?.focus?.({ preventScroll: true }); }
    await this.renderInspector();
    try { this.dispatchEvent(new CustomEvent('render')); } catch { /* no event target */ }
  }
  clearDrag() {
    this.dragging = null; this.dragEffect = null;
    for (const x of this.strip.children) x.classList.remove('dragging', 'dropbefore', 'dropafter', 'dropinto');
    for (const x of this.fxResults.children) x.classList.remove('dragging');
    for (const x of document.getElementById('fxp-list')?.children || []) x.classList.remove('dragging');
    this.strip.parentElement?.querySelector?.(':scope > .drop-caret')?.remove();
  }
  /** Skin · Frost: put effect `t` into the chain at gap `k` of the loaded blocks (0: first, count: last). It goes into a free
   *  block (7E 17), which then moves to that place (7E 1F); the loaded blocks close up and the free ones follow them. */
  async insertAt(t, k) {
    if (this.locked) { this.ui.refused?.('Press Compare to go back to your edits before changing the effect.'); return false; }
    if (this.busy || this.paused || this.pending.size || !this.chainState?.editable) { this.ui.refused?.('The pedal is busy; try again in a moment.'); return false; }
    const c = this.chainState, filled = this.filledOrder(c), free = c.order.filter(s => !filled.includes(s));
    if (!free.length) { this.ui.refused?.(`All ${c.order.length} blocks are in use. Drop the effect onto a block to replace it, or remove one first.`); return false; }
    const s = free[0], was = [...c.order]; let to = [...filled];
    to.splice(Math.max(0, Math.min(filled.length, k)), 0, s); to.push(...free.slice(1));
    to = pairOrder(catalog, c.types.map((u, i) => (i === s ? t : u)), to);
    this.selected = s;
    let placed = true;
    const ok = await this.act(async () => {
      if (!await this.live.setType(s, t)) return false;
      if (to.join() !== was.join()) placed = await this.live.setOrder(to);
      return true;
    }, 'effect', true);
    if (!ok) return false;
    this.joinLevels(s);
    if (placed) this.record({ kind: 'insert', s, p: 0, from: was, to, type: t });
    else { this.record({ kind: 'type', s, p: 0, from: EMPTY, to: t, before: null }); this.ui.refused?.('The effect was added, but the pedal did not move it into place. Drag it where you want it.'); }
    return true;
  }
  /** Skin · Frost: move loaded block `slot` to gap `k` of the loaded blocks (as dropTarget counts them). */
  placeAt(slot, k) {
    const c = this.chainState, filled = this.filledOrder(c), from = filled.indexOf(slot);
    if (from < 0) return;
    const rest = filled.filter(s => s !== slot); rest.splice(Math.max(0, Math.min(rest.length, k > from ? k - 1 : k)), 0, slot);
    return this.sendOrder(slot, [...rest, ...c.order.filter(s => !filled.includes(s))]);
  }
  /** Move block `slot` one place earlier (-1) or later (+1) among the blocks shown: past the neighbouring effect, not a hidden empty block. */
  nudge(slot, dir) {
    const c = this.chainState, list = workbench() ? this.filledOrder(c) : c.order, i = list.indexOf(slot);
    const pair = isNative() && dir > 0 && c.types[slot] === NAM && c.types[list[i + 1]] === IR;   // the IR block goes along: past the effect after it
    const n = list[i + (pair ? 2 : dir)];
    if (i < 0 || n == null) return;
    return this.moveTo(slot, c.order.indexOf(n));
  }
  /** Load effect type `t` into block `s` (library click or drop); the block becomes selected. */
  async loadInto(s, t) {
    if (this.locked) { this.ui.refused?.('Press Compare to go back to your edits before changing the effect.'); return; }
    if (this.busy || this.paused || this.pending.size || !this.chainState?.editable) { this.ui.refused?.('The pedal is busy; try again in a moment.'); return; }
    if (this.selected !== s) await this.select(s);
    const from = this.chainState.types[s];
    if (from === t) return;
    this.fxResults.setAttribute('aria-busy', 'true');
    const before = this.snap(s, from), no = refusal(catalog, this.chainState.types, this.vals, s, t);
    try { if (await this.act(() => this.live.setType(s, t), 'effect', true, no && this.refusalText(no, t, undefined, s))) { this.record({ kind: 'type', s, p: 0, from, to: t, before }); this.joinLevels(s); } } finally { this.fxResults.removeAttribute('aria-busy'); }
  }
  /** A RAINSEL just put after an open SPLIT joins its two paths: DRY (path A) and WET (path B) go to 100, so joining keeps
   *  SPLIT's levels (the pedal does the same when the RAINSEL is picked on it). */
  joinLevels(s) {
    const c = this.chainState;
    if (!c || !joinsSplit(c.types, c.order, s)) return;
    for (const p of [0, 1]) if (this.vals?.[s]?.values[p] !== 100) this.queue(s, p, 100, false);
  }
  /** The slot's type, switch and knob values as last seen, to put back after an undo/redo of a type change. */
  snap(s, type) { const d = this.vals?.[s]; return d && d.type === type ? { type, enabled: d.enabled, values: [...d.values] } : null; }
  async restore(s, snap) {
    if (!snap) return;
    const d = this.vals?.[s];
    if (d && d.type !== snap.type) return;
    snap.values.forEach((v, i) => { if (d?.values[i] !== v) this.queue(s, i, v, false); });
    if (d?.enabled !== snap.enabled) await this.toggle(s, snap.enabled, { record: false });
  }
  /** Move block `slot` to chain position `pos` (0..N-1); the other blocks keep their order. */
  moveTo(slot, pos) {
    const was = this.chainState.order, last = was.length - 1, order = was.filter(x => x !== slot);
    order.splice(Math.max(0, Math.min(last, pos)), 0, slot);
    return this.sendOrder(slot, order);
  }
  /** Send a new block order (moving `slot`, which becomes selected) and remember it for undo. */
  sendOrder(slot, order) {
    const was = this.chainState.order, asked = order.join();
    order = pairOrder(catalog, this.chainState.types, order);
    if (order.join() !== asked && (this.chainState.types[slot] !== NAM || order.join() === was.join())) this.ui.refused?.('The IR block stays right after the NAM, so they play in one pass.', '');
    if (order.join() === was.join()) return;
    this.selected = slot;
    const done = this.act(() => this.live.setOrder(order), 'order', true);
    done.then(ok => { if (ok) this.record({ kind: 'order', s: slot, p: 0, from: [...was], to: order }); });
    return done;
  }
  /**
   * Switch block `s` on or off: the inspector's switch, the pedal's own switch and the Space key all come here.
   * The pedal and the inspector change at once; the chain is read back (and redrawn) when the pedal has answered.
   */
  toggle(s, on, { record = true } = {}) {
    if (!this.live || !this.chainState?.editable || !catalog?.effects[this.chainState.types[s]]) return false;
    const was = this.vals?.[s]?.enabled ?? !!this.chainState.enabled[s];
    if (was === on) return true;   // already in that state: nothing to do, nothing to record
    if (this.vals?.[s]) this.vals[s].enabled = on;
    this.paintSwitch(s, on);
    const done = this.act(() => this.live.setEnabled(s, on), 'switch', true);
    if (record) done.then(ok => { if (ok) this.record({ kind: 'switch', s, p: 0, from: was, to: on }); });
    return done;
  }
  /** Read the preset's CTL group (once a connection finds the firmware does not answer 7E 23, it is not asked again). */
  async loadCtl() {
    if (!this.live || this.ctlMask === null || this.ctlWork) return;
    let m = null; try { m = await this.live.ctl(); } catch { /* old firmware */ }
    if (m == null && this.ctlMask !== undefined) return;   // a lost reply: keep the last mask
    this.ctlMask = m;
    for (const root of [this.strip, this.inspector]) for (const t of root?.querySelectorAll?.('.block-tagsw') || []) this.paintCtl(t, this.chainState);
  }
  /** The CTL switch under a pedal: on when its block is in the group; off and disabled without 7E 23 in the firmware. */
  paintCtl(t, c) {
    const s = Number(t.dataset.slot), known = this.ctlMask != null;
    t.setAttribute('aria-checked', known && !!((this.ctlMask >> s) & 1));
    t.disabled = !known || !c?.editable;
    t.title = known ? 'CTL: the footswitch switches this pedal with the rest of the CTL group (GLOBAL SETTINGS > FOOTSWITCH: CTL)'
      : 'CTL from the website needs a newer Frost firmware. On the pedal: open the block, CTL, ON.';
  }
  toggleCtl(s) {
    if (this.ctlMask == null || !this.live) return Promise.resolve();
    const live = this.live;
    // Quick assignments to different cards must build on each accepted mask.
    const task = Promise.resolve(this.ctlWork).then(async () => {
      if (this.live !== live || this.ctlMask == null) return;
      const next = this.ctlMask ^ (1 << s);
      let ok = false; try { ok = await live.setCtl(next); } catch { /* not sent */ }
      if (this.live !== live) return;
      if (ok) { this.ctlMask = next; this.ui.edited?.(); }
      else this.ui.refused?.('The pedal did not take the CTL change. Try again when it is idle.');
      for (const root of [this.strip, this.inspector]) for (const t of root?.querySelectorAll?.('.block-tagsw') || []) this.paintCtl(t, this.chainState);
    }).finally(() => { if (this.ctlWork === task) this.ctlWork = null; });
    this.ctlWork = task; return task;
  }
  /** Show block `s` on or off on its pedal and, when selected, in the inspector. */
  paintSwitch(s, on) {
    const b = this.strip?.querySelector?.(`[data-slot="${s}"]`), eff = catalog?.effects[this.chainState?.types[s]];
    if (b) {
      b.classList.toggle('off', !on);
      b.querySelector('.block-sw')?.setAttribute('aria-checked', on);
      const t = b.querySelector('.block-state-text'); if (t && eff) t.textContent = stateText(eff, on);
      if (eff) b.setAttribute('aria-label', `Block ${this.chainState.order.indexOf(s) + 1}: ${eff.name}, ${on ? 'on' : 'off'}`);
    }
    if (this.stripSlot() === s) this.paintStrip(on);
  }
  /** The strip's switch, its ON/OFF caption and the bypassed look. */
  paintStrip(on) {
    this.switchEl?.setAttribute('aria-checked', on);
    if (this.switchText) this.switchText.textContent = on ? 'ON' : 'OFF';
    this.inspector.querySelector?.('.pedalface')?.classList.toggle('bypassed', !on);
    this.inspector.querySelector?.('.stripled')?.classList.toggle('lit', !!on);
  }
  /** Show a parameter value on the other copy of its knob (the pedal's and the inspector's stay equal). */
  mirror(s, p, v) {
    const roots = [this.strip?.querySelector?.(`[data-slot="${s}"]`), this.stripSlot() === s ? this.inspector : null];
    for (const r of roots) {
      const inp = r?.querySelector?.(`[data-p="${p}"]`);
      if (inp && Number(inp.value) !== v) { inp.value = v; inp.dispatchEvent(new Event('sync')); }
    }
  }

  // ---- Undo / redo: the edits made on this page, sent back through the same protocol calls. ----
  get canUndo() { return !!this.hist?.undo.length; }
  get canRedo() { return !!this.hist?.redo.length; }
  emitHistory() { try { this.dispatchEvent(new CustomEvent('history', { detail: { canUndo: this.canUndo, canRedo: this.canRedo } })); } catch { /* no event target */ } }
  clearHistory() {
    const had = this.canUndo || this.canRedo;
    this.hist = { undo: [], redo: [] };
    if (had) this.emitHistory();
  }
  /** Remember an edit {kind: param|switch|type|order, s, p, from, to} or {kind: many, edits: [{s, p, from, to}]}. Turns of one control within 1 s become one step. */
  record(e) {
    const h = this.hist ??= { undo: [], redo: [] }, now = Date.now(), last = h.undo[h.undo.length - 1];
    if (last && (e.kind === 'param' || e.kind === 'switch') && last.kind === e.kind && last.s === e.s && last.p === e.p && now - last.at < 1000) {
      last.to = e.to; last.at = now;
      if (last.from === last.to) h.undo.pop();
    } else { h.undo.push({ ...e, at: now }); if (h.undo.length > 200) h.undo.shift(); }
    h.redo.length = 0;
    this.emitHistory();
  }
  undo() { return this.step('undo'); }
  redo() { return this.step('redo'); }
  async step(dir) {
    const h = this.hist, src = dir === 'undo' ? h?.undo : h?.redo, dst = dir === 'undo' ? h?.redo : h?.undo;
    if (!src?.length || !this.live || !this.chainState?.editable || this.paused || this.busy || this.pending?.size || this.controlDrag || this.stepping || this.locked) return false;   // paused: an exclusive device operation; locked: Compare
    this.stepping = true;
    const e = src.pop(), v = dir === 'undo' ? e.from : e.to; let ok = true;
    try {
      if (e.kind === 'order') ok = await this.act(() => this.live.setOrder(v), 'order', true);
      else if (e.kind === 'insert') {   // an effect put into a free block, then moved into place: both steps, in reverse to undo
        if (dir === 'redo') this.selected = e.s;
        ok = await this.act(async () => dir === 'undo'
          ? await this.live.setType(e.s, EMPTY) && await this.live.setOrder(e.from)
          : await this.live.setType(e.s, e.type) && await this.live.setOrder(e.to), 'effect', true);
      } else if (e.kind === 'many') {
        for (const x of dir === 'undo' ? [...e.edits].reverse() : e.edits) this.queue(x.s, x.p, dir === 'undo' ? x.from : x.to, false);
      } else {
        if (this.selected !== e.s) await this.select(e.s);
        if (e.kind === 'param') this.queue(e.s, e.p, v, false);
        else if (e.kind === 'switch') ok = (await this.toggle(e.s, v, { record: false })) !== false;
        else {
          if (dir === 'undo') e.after = this.snap(e.s, e.to);
          ok = await this.act(() => this.live.setType(e.s, v), 'effect', true);
          if (ok) await this.restore(e.s, dir === 'undo' ? e.before : e.after);
        }
      }
    } catch { ok = false; } finally { this.stepping = false; }
    (ok ? dst : src).push(e); e.at = 0;           // the next edit of this control starts a new step
    this.emitHistory();
    return ok;
  }
  histKey(e) {
    if (!(e.ctrlKey || e.metaKey) || e.altKey || !this.live || !this.chainState || this.locked) return;
    const k = String(e.key).toLowerCase(), dir = k === 'z' ? (e.shiftKey ? 'redo' : 'undo') : k === 'y' && !e.shiftKey ? 'redo' : null;
    if (!dir || !this.strip.getClientRects?.().length) return;
    if (e.target?.closest?.('input:not([type="range"]), textarea, select, [contenteditable="true"], dialog')) return;
    e.preventDefault(); this[dir]();
  }
  key(e) {
    const t = e.target, blk = t.closest?.('.block');
    if (t.closest?.('.morepop')) { if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); this.closeMore(true); } return; }   // the popover keeps its own keys
    if (t.closest?.('input, select, textarea') || e.ctrlKey || e.metaKey) return;          // a knob's own arrow keys, text fields, shortcuts
    const slot = blk ? Number(blk.dataset.slot) : this.selected;
    if ((e.key === ' ' || e.key === 'Spacebar') && !t.closest?.('button') && !e.altKey) {   // Space: switch the block (a focused button keeps its own)
      e.preventDefault();
      if (!this.chainState || slot == null) return;
      if (!catalog?.effects[this.chainState.types[slot]]) { blk?.click(); return; }
      if (this.selected !== slot) this.select(slot);
      this.toggle(slot, !(this.vals?.[slot]?.enabled ?? !!this.chainState.enabled[slot]));
      return;
    }
    if (e.key === 'Enter' && t === blk) { e.preventDefault(); blk.click(); return; }
    if ((e.key === 'm' || e.key === 'M') && !e.altKey && this.chainState && slot != null && !t.closest?.('dialog')) {   // M: the model picker
      e.preventDefault(); this.select(slot).then(() => this.openLibrary(!catalog.effects[this.chainState.types[slot]])); return;
    }
    if (e.altKey && (e.key === 'ArrowLeft' || e.key === 'ArrowRight') && this.chainState?.editable) {   // Alt+arrow moves the block
      e.preventDefault();
      this.nudge(this.selected, e.key === 'ArrowLeft' ? -1 : 1)?.then(() => this.strip.querySelector(`[data-slot="${this.selected}"]`)?.focus());
      return;
    }
    if (!['ArrowLeft', 'ArrowRight', 'Home', 'End'].includes(e.key) || !this.chainState) return;
    const order = workbench() && this.shownOrder ? this.shownOrder : this.chainState.order, from = e.target.closest?.('.block')?.dataset.slot;
    const pos = order.indexOf(from != null ? Number(from) : this.selected);
    const last = order.length - 1, next = e.key === 'Home' ? 0 : e.key === 'End' ? last : Math.max(0, Math.min(last, pos + (e.key === 'ArrowLeft' ? -1 : 1)));
    e.preventDefault();
    this.select(order[next]).then(() => this.strip.querySelector(`[data-slot="${order[next]}"]`)?.focus());
  }
  async select(s) {
    this.selected = s;
    for (const b of this.strip.children) { const on = Number(b.dataset.slot) === s; b.classList.toggle('active', on); if (on) b.setAttribute('aria-current', 'true'); else b.removeAttribute('aria-current'); }
    this.renderLibrary();
    if (this.stripSlot() !== this.stripShown) await this.renderInspector();   // Frost follows selection; the legacy strip keeps its amp/cabinet rule
  }

  renderLibrary() {
    if (!catalog || !this.chainState) return;
    const c=this.chainState,s=this.selected,pos=c.order.indexOf(s),current=c.types[s];
    const filters=document.getElementById('fx-filters');
    if (!filters.children.length) ['★ Favorites','All',...catalog.categories].forEach((name,i)=>{
      const b=el('button','fx-filter',name);b.type='button';b.dataset.category=i-2;if(i===0)b.classList.add('fx-filter-fav');
      if(i>=2&&SCREEN_COLORS[i-2]){const d=el('span','fx-dot');d.style.background=SCREEN_COLORS[i-2];b.prepend(d);}   // the category's colour on the pedal's screen (shown on the poster skin)
      b.onclick=()=>{this.fxCategory=i-2;this.fxPage=0;this.renderLibrary();};filters.append(b);
    });
    const known=t=>!!catalog.effects[t]&&t!==EMPTY;
    if(!this.favorites){let st=null;try{st=globalThis.localStorage;}catch{}this.favorites=loadFavorites(st,known);}
    for(const b of filters.children)b.setAttribute('aria-pressed',Number(b.dataset.category)===this.fxCategory);
    const q=this.fxSearch.value.trim().toLowerCase();
    const favs=this.favorites,favOnly=this.fxCategory===-2;
    const hint=document.querySelector('#fx-dialog .fx-results-head > span:last-child'),choosing=this.fxCategory===-3&&!q;
    if(hint)hint.textContent=choosing?'Pick a category to see its effects':'Click an effect to load it into the selected block';
    if(choosing){this.renderCategories(pos);return;}
    const ids=sortFavoritesFirst([...new Set(catalog.picker.flat())].filter(t=>{const e=catalog.effects[t];return e&&t!==EMPTY&&(favOnly?favs.includes(t):(this.fxCategory<0||e.category===this.fxCategory))&&findText(t).includes(q);}),favs);
    document.getElementById('fx-count').textContent=`${ids.length} effects`;
    const room=roomFor(catalog,c.types,this.vals,s);
    this.fxResults.replaceChildren();
    for(const t of ids){
      const e=catalog.effects[t],b=el('button','fx-card'),isFav=favs.includes(t);b.type='button';b.dataset.effect=t;b.style.setProperty('--effect-color',effectColor(catalog,e.category));b.disabled=!c.editable;if(t===current){b.classList.add('current');b.setAttribute('aria-current','true');}
      // Drag the card onto any block in the chain to load it there.
      b.draggable=c.editable;
      b.ondragstart=ev=>{this.dragEffect=t;this.dragging=null;b.classList.add('dragging');ev.dataTransfer.effectAllowed='copy';ev.dataTransfer.setData('text/plain',e.name);};
      b.ondragend=()=>this.clearDrag();
      const art=el('span','fx-mini');art.setAttribute('aria-hidden','true');art.innerHTML=gearSvg(t,e,catalog.colors[e.category],true);
      const info=el('span','fx-info');info.append(el('strong','',niceName(e.name)),el('small','',catalog.categories[e.category]));
      const cost=costText(catalog,e),no=refusal(catalog,c.types,this.vals,s,t),why=no&&this.refusalText(no,t,room,s);
      if(cost){const load=el('span','fx-load',no?.kind==='onecab'?`One ${catalog.effects[no.with].short} block`:no?.kind==='shared'||no?.kind==='tail'?`Shares with ${catalog.effects[no.with].short}`:no?.kind==='memory'?'No memory left':cost);if(no)load.classList.add('tight');else if(e.offDsp)load.title=offDspText;info.append(load);}
      if(no)b.classList.add('wontfit');
      const star=el('button','fx-star',isFav?'★':'☆');star.type='button';star.setAttribute('aria-pressed',isFav);
      star.setAttribute('aria-label',`${isFav?'Remove':'Add'} ${niceName(e.name)} ${isFav?'from':'to'} favorites`);
      if(isFav)star.classList.add('on');
      // A press on the star must not start dragging the card: switch dragging off until the button is released.
      const dragOn=b.draggable;star.onpointerdown=()=>{b.draggable=false;addEventListener('pointerup',()=>{b.draggable=dragOn;},{once:true});};
      star.onkeydown=ev=>{if(ev.key==='Enter'||ev.key===' ')ev.stopPropagation();};
      star.onclick=ev=>{ev.stopPropagation();ev.preventDefault();this.toggleFavoriteEffect(t,star);};
      const about=infoButton(t,catalog);
      // The corner button tells what the effect does (Ignacio's call: it takes the place of the old "+"); a click on the card loads it.
      b.append(art,info,star,about||el('span','fx-add',t===current?'✓':'+'));
      b.setAttribute('aria-label',`${e.name}, ${t===current?'currently loaded':'load into slot '+(pos+1)}${cost?`, ${cost}`:''}${why?`. ${why}`:''}`);
      b.title=t===current?'Loaded in the selected block':why?`${why}${no.kind==='dsp'||!cost?'':` (${cost})`}`:'Click to load into the selected block, or drag onto any block';
      b.onclick=()=>{if(t!==current&&this.selected===s){this.closeLibrary();this.loadInto(s,t);}};
      this.fxResults.append(b);
    }
    const tuner=this.ui.tuner&&!favOnly&&(q?'adjabadja tuner utility'.includes(q):this.fxCategory<0||this.fxCategory===6);
    if(tuner){this.fxResults.append(this.tunerCard());document.getElementById('fx-count').textContent=`${ids.length+1} effects`;}
    if(!ids.length&&!tuner)this.fxResults.append(el('p','fx-no-results',favOnly&&!favs.length&&!q?'No favorites yet. Click the ☆ on an effect to keep it here.':'No matching effects. Try another search or category.'));
    this.paginate();
  }
  /** The tuner among the utilities: it goes on the board beside the chain and loads nothing on the pedal. */
  tunerCard() {
    const t=this.ui.tuner,b=el('button','fx-card'+(t.shown?' current':''));b.type='button';b.dataset.effect='tuner';b.style.setProperty('--effect-color',effectColor(catalog,6));
    const art=el('span','fx-mini'),info=el('span','fx-info');art.setAttribute('aria-hidden','true');art.innerHTML=tunerArt();
    info.append(el('strong','',niceName(TUNER_NAME)),el('small','',catalog.categories[6]),el('span','fx-load','No block, no DSP'));
    b.append(art,info,el('span','fx-add',t.shown?'✓':'+'));
    b.title='Adjabadja Tuner: listens to the GP-5 by USB. It takes no block of the chain and no DSP.';
    b.onclick=()=>{this.closeLibrary();if(!t.shown)t.add();else t.start();};
    return b;
  }
  /** A tail delay's TIME past the room beside its owner (dsp_cost.js tailCap): the pedal plays at most cap.ms and shows
   *  "165MAX"; the knob keeps its value. { text, short, why } for the knob's readout, or null. */
  timeCap(s, i, x) {
    const c = tailCap(catalog, this.chainState?.types, this.vals, s);
    if (!c || c.p !== i || !(x > c.ms)) return null;
    const p = catalog.effects[this.chainState.types[s]].params[i], max = formatValue(p, c.ms);
    return { text: `${max} MAX`, short: `${c.ms}MAX`,
      why: `${p.name} plays at most ${max} here: beside ${niceName(catalog.effects[c.owner].name)} the delay memory has room for no more. The knob keeps ${formatValue(p, x)}.` };
  }
  /** Redraw the TIME of a tail delay after the chain or its owner's QUALITY changed. */
  syncCaps() {
    if (typeof Event !== 'function') return;
    for (const root of [this.strip, this.inspector]) for (const inp of root?.querySelectorAll?.('[data-ring-time]') || []) inp.dispatchEvent(new Event('sync'));
  }
  /** Why the pedal would not take effect t here (dsp_cost.js refusal), in words. */
  refusalText(no,t,room=roomFor(catalog,this.chainState.types,this.vals,this.selected),skip=this.selected) {
    const name=u=>niceName(catalog.effects[u].name),types=this.chainState?.types||[];
    if(no.kind==='shared'){
      const other=name(no.with),n=catalog.rooms[catalog.effects[t].room];
      if(catalog.effects[t].room===2){   // the delay memory: a tail delay beside an owner (dsp_cost.js ringAdmits)
        const on=types.filter((u,i)=>i!==skip && catalog.effects[u]?.room===2);
        if(on.length>=2)return `The delay memory already holds ${name(on[0])} and ${name(on[1])}, the most it can share. Replace ${other} to use it.`;
        return `It uses the same delay memory as ${other}. Two effects share it only as DIGI, TAPE, BBD or PING beside SHIMMER, FREEZE, REVERSE, LOFI, VERBITY2, DUCKVERB, CLEARCOAT or PITCHDLY (the delay's TIME then stops at the room left). Replace ${other} to use it.`;
      }
      return n===1||n===undefined?`It uses the same memory as ${other}, and the pedal has room for only one of them. Replace ${other} to use it.`:`The pedal has room for ${n} effects of this kind, and the chain has them already.`;
    }
    if(no.kind==='tail'){   // ANT DELAY and a block that fills the delay memory's free end; name that block, not ANT DELAY
      const other=name(no.with),filler=catalog.effects[t].ringTail?no.with:Number(t);
      const owner=catalog.effects[filler]?.tailDelay?types.find((u,i)=>i!==skip && catalog.effects[u]?.tailOwner):undefined;
      if(owner!==undefined)return `ANT DELAY and ${name(filler)} would both play in the free end of the delay memory beside ${name(owner)}, and it holds only one of them. Replace ${other} to use it.`;
      return `ANT DELAY uses the free end of the delay memory, and ${name(filler)} needs all of it. ANT DELAY works beside SHIMMER, FREEZE, REVERSE, LOFI, DUCKVERB or PITCHDLY. Replace ${other} to use it.`;}
    if(no.kind==='onecab')return `This firmware plays one ${t===NAM?'NAM capture':'cabinet'} at a time, and the chain already has its ${catalog.effects[t].short} block.`;
    if(no.kind==='memory')return 'It does not fit in the effect memory beside the rest of this chain. Replace one of the larger effects first.';
    return `Probably too heavy for this chain: the pedal needs ≈${percent(catalog,addCost(t,catalog.effects[t]))}% DSP free to add it, and ≈${room.left}% is left.`;
  }
  /** The categories as cards (an empty block's first step): each shows its first effect and how many it has; a click shows them. */
  renderCategories(pos) {
    const all=[...new Set(catalog.picker.flat())].filter(t=>catalog.effects[t]&&t!==EMPTY);
    document.getElementById('fx-count').textContent=`${catalog.categories.length} categories`;
    this.fxResults.replaceChildren();
    catalog.categories.forEach((name,i)=>{
      const mine=all.filter(t=>catalog.effects[t].category===i);
      if(!mine.length)return;
      const e=catalog.effects[mine[0]],b=el('button','fx-card fx-catcard');b.type='button';b.dataset.category=i;b.style.setProperty('--effect-color',effectColor(catalog,i));
      const art=el('span','fx-mini');art.setAttribute('aria-hidden','true');art.innerHTML=gearSvg(mine[0],e,catalog.colors[i],true);
      const info=el('span','fx-info');info.append(el('strong','',name),el('small','',`${mine.length} effect${mine.length===1?'':'s'}`));
      b.append(art,info,el('span','fx-add','›'));
      b.setAttribute('aria-label',`${name}: ${mine.length} effects for slot ${pos+1}`);
      b.onclick=()=>{this.fxCategory=i;this.fxPage=0;this.renderLibrary();this.fxResults.querySelector?.('.fx-card')?.focus();};
      this.fxResults.append(b);
    });
    this.paginate();
  }
  /** Star or unstar an effect, remember it in this browser, and keep focus on its star. */
  toggleFavoriteEffect(t,star) {
    this.favorites=toggleFavorite(this.favorites,t);
    let st=null;try{st=globalThis.localStorage;}catch{}saveFavorites(st,this.favorites);
    this.renderLibrary();
    const again=this.fxResults.querySelector?.(`.fx-card[data-effect="${t}"] .fx-star`);if(again)again.focus();
    else if(star?.isConnected===false)this.fxSearch.focus();
  }
  /** Show the cards a page at a time: as many as fit in the dialog, with ◀ ▶ instead of a scrolling list. */
  paginate() {
    const box=this.fxResults,cards=[...box.querySelectorAll?.('.fx-card')||[]],page=document.getElementById('fx-page');
    const prev=document.getElementById('fx-prev'),next=document.getElementById('fx-next');
    for(const c of cards)c.hidden=false;
    if(!page||!this.fxDialog?.open||!cards.length||!box.clientWidth){if(page)page.textContent='';return;}
    const r=cards[0].getBoundingClientRect(),st=getComputedStyle(box),gx=parseFloat(st.columnGap)||0,gy=parseFloat(st.rowGap)||0;
    const cols=Math.max(1,Math.floor((box.clientWidth+gx)/(r.width+gx))),rows=Math.max(1,Math.floor((box.clientHeight+gy)/(r.height+gy)));
    const per=cols*rows,pages=Math.max(1,Math.ceil(cards.length/per));
    this.fxPage=Math.max(0,Math.min(this.fxPage,pages-1));
    cards.forEach((c,i)=>{c.hidden=Math.floor(i/per)!==this.fxPage;});
    page.textContent=`${this.fxPage+1} / ${pages}`;prev.disabled=this.fxPage===0;next.disabled=this.fxPage>=pages-1;
  }

  /** The block the bottom strip shows: the selected cabinet (legacy drawn-gear layout: with its CAB selector), else the amp
   *  (or NAM capture head) when the chain has one, otherwise the selected block. */
  stripSlot() {
    if (!this.stripOn()) return null;
    if (workbench()) return this.selected;
    const c = this.chainState;
    if (c?.types?.[this.selected] === 3) return this.selected;
    if (c?.order && catalog) {
      const a = c.order.find(s => { const k = gearKind(c.types[s], catalog.effects[c.types[s]]); return k === 'amp' || k === 'capture'; });
      if (a != null) return a;
    }
    return this.selected;
  }
  /** Whether the control panel is laid out. Frost shows its selected-block workbench;
   *  the drawn-gear skins hide the legacy strip and keep controls on their pedals. */
  stripOn() {
    if (isColor()) return false;
    const i = this.inspector;
    return !!i && (typeof i.getClientRects !== 'function' || i.getClientRects().length > 0);
  }
  /** The amp strip: the amp's controls in a row of large knobs (value above, name below), its name very large on the right, its switch at the far right. */
  async renderInspector() {
    if (workbench()) return this.renderWorkbenchInspector();
    if (this.stripSlot() == null) {   // no strip: leave it empty
      if (this.stripShown !== null || this.inspector?.children?.length) { this.inspector.textContent = ''; this.stripShown = null; }
      this.inspType = null; this.switchEl = null; this.switchText = null; this.cabSync = null; return;
    }
    const s = this.stripSlot(), d = await this.live?.slot(s);
    if (s !== this.stripSlot()) return;
    this.stripShown = s;
    this.inspector.textContent = '';
    if (d) (this.vals ??= {})[s] = d;
    if (!d) { this.inspType = null; this.switchEl = null; this.switchText = null; this.inspector.appendChild(el('p', 'noparams', 'Could not read this block from the pedal.')); return; }
    const c = this.chainState, eff = catalog.effects[d.type], pos = c.order.indexOf(s), kind = gearKind(d.type, eff), amp = kind === 'amp' || kind === 'capture';
    this.inspType = d.type;
    this.inspector.style.setProperty('--effect-color', eff ? catalog.colors[eff.category] : '#56606b');
    const head = el('div', 'inspectorhead'), title = el('div', 'bandtitle');
    const cat = eff ? catalog.categories[eff.category] : '';
    title.append(el('h2', '', eff ? niceName(eff.name) : 'Empty slot'), el('div', 'eyebrow', eff ? (kind === 'cab' ? 'Cabinet' : kind === 'amp' ? 'Amp head' : kind === 'capture' ? 'NAM capture' : cat) : `Block ${pos + 1}`));
    const box = el('fieldset', 'pedalface' + (eff ? '' : ' emptyface') + (eff && !d.enabled ? ' bypassed' : '')); box.disabled = !c.editable;
    box.dataset.kind = kind;
    if (eff) box.style.setProperty('--effect-color', catalog.colors[eff.category]);
    this.switchEl = null; this.switchText = null;
    const noun = amp ? 'amp' : kind === 'cab' ? 'cabinet' : 'effect';
    const browse = el('button', 'btn primary small browse-effects', eff ? (amp ? 'Change amp' : 'Replace effect') : 'Add Effect');
    browse.type = 'button'; browse.disabled = !c.editable; browse.onclick = async () => { if (this.selected !== s) await this.select(s); this.openLibrary(!eff); };
    if (eff) browse.title = `Pick another ${noun} model (opens the library for this block)`;
    const caption = el('span', 'stripcap', eff ? `${amp ? 'Amp' : kind === 'cab' ? 'Cabinet' : 'Effect'}, ${niceName(eff.name)}` : `Block ${pos + 1}`);
    let sw = null;
    const side = el('div', 'headbtns'); side.append(browse); head.append(caption, side);
    if (eff) {
      sw = el('button', 'switch'); sw.type = 'button'; sw.setAttribute('role', 'switch'); sw.setAttribute('aria-checked', d.enabled);
      sw.setAttribute('aria-label', `${eff.name} on`); sw.title = 'Switch this block on or off (Space)'; sw.disabled = !c.editable;
      sw.onclick = () => this.toggle(s, sw.getAttribute('aria-checked') !== 'true');
      this.switchEl = sw;
    }
    this.inspector.append(head, box);
    // Left: the amp's input jack, or what picks a model (NAM capture, cabinet). Middle: the knobs. Right: name, category and the switch.
    const left = el('div', 'stripleft');
    let cabNow = null;
    if (!eff) left.append(el('span', 'typeinfo', 'Choose an effect to fill this block. A new block starts switched off.'));
    else if (kind === 'amp') { const jack = el('div', 'stripinput'); jack.innerHTML = '<svg viewBox="0 0 40 40" aria-hidden="true" focusable="false"><circle cx="20" cy="20" r="15" fill="#0c0c0e" stroke="#ffffff30" stroke-width="2"/><circle cx="20" cy="20" r="10" fill="#d9dce0"/><circle cx="20" cy="20" r="5.5" fill="#0c0c0e"/></svg>'; jack.append(el('span', 'inputlabel', 'Input')); left.append(jack); }
    if (eff && d.type === 33) left.appendChild(this.modelField(s, d.values[0] ?? eff.params[0].initial));
    if (eff && hasCab(d.type)) {
      const cab = cabNow = await this.live.cab(s); if (s !== this.stripSlot()) return;
      if (d.type === IR || cab?.number) left.appendChild(cab ? this.cabField(s, cab) : el('p', 'noparams', this.noCabText()));
    }
    box.append(left);
    if (eff) {
      if (!eff.params.length) box.appendChild(el('p', 'noparams', 'This effect has no settings.'));
      const knobs = el('div', 'knobrow'); knobs.title = 'Drag a knob up or down or scroll on it (Shift: fine), double-click for the default, or use the arrow keys.';
      eff.params.forEach((p, i) => { if (d.type === 33 && i === 0) return; const f = this.field(s, i, p, d.values[i] ?? p.initial); if (isCabKnob(eff, i)) f.classList.add('cabknob'); knobs.appendChild(f); });
      knobs.style.setProperty('--n', Math.max(1, knobs.children.length)); this.showCabKnobs(s, cabNow, knobs);
      if (eff.params.length) box.appendChild(knobs); else box.appendChild(el('span', 'knobrow'));
      const right = el('div', 'stripright'), pw = el('div', 'stripsw');
      this.switchText = el('span', 'switchcap', d.enabled ? 'ON' : 'OFF');
      pw.append(el('span', 'stripled' + (d.enabled ? ' lit' : '')), sw, this.switchText);
      right.append(title, pw);
      box.append(right);
    }
  }
  /** Frost workbench: one selected block, its complete controls, and explicit actions. */
  async renderWorkbenchInspector() {
    const s = this.selected, c = this.chainState;
    if (!this.live || !c || s == null) return;
    const d = await this.live.slot(s);
    if (!workbench() || s !== this.selected || this.chainState?.types[s] !== c.types[s]) return;
    this.inspector.textContent = '';
    this.stripShown = s; this.inspType = d?.type ?? null; this.switchEl = null; this.switchText = null; this.cabSync = null;
    if (!d) { this.inspector.append(el('p', 'noparams', 'Could not read this block from the pedal.')); return; }
    (this.vals ??= {})[s] = d;
    const eff = catalog.effects[d.type], list = eff ? this.filledOrder(c) : [], pos = list.indexOf(s), color = eff ? catalog.colors[eff.category] : '#56606b';
    this.inspector.style.setProperty('--effect-color', color);
    const head = el('div', 'inspectorhead'), title = el('div', 'workbench-title'), actions = el('div', 'headbtns');
    title.append(el('div', 'eyebrow', eff ? `Block ${pos + 1} of ${list.length} · ${catalog.categories[eff.category]}` : `Free block · ${this.filledOrder(c).length} of ${c.order.length} in use`), keepName(el('h2', '', eff ? niceName(eff.name) : 'Empty slot'), !!eff));
    if (eff) {
      const icon = el('span', 'workbench-badge'); icon.innerHTML = workbenchIcon(eff); title.prepend(icon);
    }
    const action = (text, label, fn, disabled = false, className = 'btn ghost small') => {
      const b = el('button', className, text); b.type = 'button'; b.title = label; b.setAttribute('aria-label', label); b.disabled = !c.editable || disabled; b.onclick = fn; actions.append(b); return b;
    };
    const moveEarlier = action('', 'Move block earlier', () => this.nudge(s, -1), pos <= 0, 'btn ghost small move-block');
    const moveLater = action('', 'Move block later', () => this.nudge(s, 1), pos < 0 || pos === list.length - 1, 'btn ghost small move-block');
    const arrow = path => `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="${path}"/></svg>`;
    moveEarlier.innerHTML = arrow('m10 6-6 6 6 6M4 12h16'); moveLater.innerHTML = arrow('m14 6 6 6-6 6M4 12h16');
    if (eff) {
      const ctl = action('CTL', 'Include this block in the CTL group', () => this.toggleCtl(s), false, 'btn ghost small block-tagsw');
      ctl.dataset.slot = s; ctl.setAttribute('role', 'switch'); this.paintCtl(ctl, c);
      const sw = action('', `${eff.name} on`, () => this.toggle(s, this.switchEl.getAttribute('aria-checked') !== 'true'), false, 'btn ghost small workbench-power');
      sw.setAttribute('role', 'switch'); sw.setAttribute('aria-checked', d.enabled);
      this.switchText = el('span', '', d.enabled ? 'ON' : 'OFF'); sw.append(el('span', 'stripled' + (d.enabled ? ' lit' : '')), this.switchText); this.switchEl = sw;
    }
    action(eff ? 'Replace effect' : 'Add effect', eff ? 'Replace effect' : 'Add effect', () => this.openLibrary(!eff), false, 'btn primary small');
    if (eff) action('Remove', 'Remove this block', () => this.removeBlock(this.chainState, s, eff), false, 'btn ghost small danger');
    head.append(title, actions);
    const box = el('fieldset', 'pedalface workbench-controls' + (d.enabled ? '' : ' bypassed')); box.disabled = !c.editable;
    box.setAttribute('aria-label', eff ? `${eff.name} controls` : 'Empty slot');
    if (eff) {
      let cabNow = null;
      if (d.type === 33) box.append(this.modelField(s, d.values[0] ?? eff.params[0].initial));
      if (hasCab(d.type)) {
        const cab = cabNow = await this.live.cab(s);
        if (!workbench() || s !== this.selected) return;
        if (d.type === IR || cab?.number) box.append(cab ? this.cabField(s, cab) : el('p', 'noparams', this.noCabText()));
      }
      const knobs = el('div', 'knobrow');
      let qualityControl = null;
      eff.params.forEach((p, i) => {
        if (d.type === 33 && i === 0) return;
        const control = this.field(s, i, p, d.values[i] ?? p.initial);
        if (isCabKnob(eff, i)) { if (!isCabKnob(eff, i - 1)) knobs.append(el('span', 'cabbreak')); control.classList.add('cabknob'); }   // the cab's knobs on their own row, beside CAB
        if (p.name === 'QUALITY' && p.labels?.length === 2) { box.dataset.quality = 'true'; qualityControl = control; }
        else knobs.append(control);
      });
      knobs.style.setProperty('--n', Math.max(1, knobs.children.length)); this.showCabKnobs(s, cabNow, knobs);
      box.append(knobs);
      if (qualityControl) box.append(qualityControl);
      if (!eff.params.length) box.append(el('p', 'noparams', 'This effect has no settings.'));
    } else box.append(el('p', 'noparams', 'Choose an effect to fill this block. A new block starts switched off.'));
    this.inspector.append(head);
    if (eff && effectInfo(d.type)) this.inspector.append(this.aboutBlock(d.type));
    this.inspector.append(box);
    if (eff?.params.length) this.inspector.append(el('p', 'workbench-help', 'Drag a knob up or down or scroll on it (Shift: fine), double-click for the default, or use the arrow keys.'));
  }
  /** What the selected effect does and the pedals or plugins it resembles, with an "i" for the full panel. */
  aboutBlock(type) {
    const box = el('div', 'workbench-about'), text = el('p', 'workbench-abouttext', effectInfo(type).about);
    const more = infoButton(type, catalog, 'fx-infobtn workbench-aboutbtn');
    box.append(text);
    const like = likeBlock(type); if (like) box.append(like);
    if (more) box.append(more);
    return box;
  }
  /** Quality uses labelled buttons over the same stored select, including pedal-side sync. */
  qualityField(s, i, p, v) {
    const row = el('div', 'field quality-field'), inp = el('select'), group = el('div', 'quality-options'), note = el('p', 'quality-note');
    inp.id = `p-${s}-${i}`; inp.dataset.p = i; inp.hidden = true;
    p.labels.forEach((name, n) => inp.add(new Option(name, p.min + n))); inp.value = v;
    group.setAttribute('role', 'group'); group.setAttribute('aria-label', 'QUALITY');
    const buttons = p.labels.map((name, n) => {
      const b = el('button', 'btn ghost', name); b.type = 'button'; b.dataset.value = p.min + n;
      b.onclick = () => { if (inp.matches(':disabled')) return; inp.value = b.dataset.value; show(); this.queue(s, i, Number(inp.value)); };
      return b;
    });
    // Visual order is independent of wire values: ENHANCED is 0, STANDARD is 1.
    group.append(...buttons.slice().sort((a, b) => Number(b.textContent === 'STANDARD') - Number(a.textContent === 'STANDARD')));
    const show = () => {
      for (const b of buttons) b.setAttribute('aria-pressed', Number(b.dataset.value) === Number(inp.value));
      note.textContent = p.labels[Number(inp.value) - p.min] === 'STANDARD' ? 'Standard: lower DSP load, leaving more room for effects.' : 'Enhanced: 2× oversampling, using more DSP.';
    };
    inp.addEventListener('sync', show); inp.addEventListener('change', () => { show(); this.queue(s, i, Number(inp.value)); }); show();
    row.append(el('div', 'inputlabel', 'QUALITY'), group, note, inp); return row;
  }
  /** Frost binary controls share a native button and the stored select used by sync/undo. */
  workbenchToggleField(s, i, p, v) {
    const row = el('div', 'field frost-togglefield'), inp = el('select'), button = el('button', 'frost-toggle');
    const track = el('span', 'frost-toggletrack'), state = el('span', 'frost-togglestate');
    track.setAttribute('aria-hidden', 'true'); track.append(el('span', 'frost-togglethumb'));
    p.labels.forEach((name, n) => inp.add(new Option(name, p.min + n)));
    inp.id = `p-${s}-${i}`; inp.dataset.p = i; inp.hidden = true; inp.value = v;
    const positive = p.labels.findIndex(name => /^(on|yes|enabled)$/i.test(name)), active = positive < 0 ? 1 : positive;
    const show = () => {
      const current = p.labels[Number(inp.value) - p.min]; state.textContent = current;
      button.setAttribute('aria-checked', Number(inp.value) === p.min + active);
      button.setAttribute('aria-label', `${p.name}: ${current}`);
    };
    button.type = 'button'; button.setAttribute('role', 'switch'); button.append(track, state);
    button.onclick = () => { if (inp.matches(':disabled')) return; inp.value = Number(inp.value) === p.min ? p.min + 1 : p.min; show(); this.queue(s, i, Number(inp.value)); };
    inp.addEventListener('sync', show); inp.addEventListener('change', () => { show(); this.queue(s, i, Number(inp.value)); }); show();
    row.append(button, el('span', 'knoblabel', p.name), inp); return row;
  }
  modelField(s,value) {
    const row=el('label','picker'), sel=this.modelSelect(s,value);
    row.append(el('span','inputlabel','MODEL'),sel);
    return row;
  }
  /** The NAM model list: "00 · Built-in default", the model places and "Add a model…"; a pick is sent to the pedal. */
  modelSelect(s,value,withId=true) {
    const sel=el('select');
    if(withId)sel.id=`p-${s}-0`;sel.dataset.p=0;
    sel.setAttribute('aria-label','MODEL');
    const most=catalog.effects[NAM].params[0].max;   // 63 models, or the 48 kHz firmware's 55 captures
    for(let i=0;i<=most;i++)sel.add(new Option('',i));
    if(this.ui.addFile)sel.add(new Option(isNative()?'Add a capture…':'Add a model…','add'));
    const show=()=>{
      const models=this.ui.models?.() || {}, options=sel.options || sel.children;
      for(let i=0;i<=most;i++){options[i].text=`${two(i)} · ${models[i]?.label || (i===0?(isNative()?'No capture':'Built-in default'):isNative()?this.noName():'Empty — default fallback')}`;keepName(options[i],!!models[i]?.label);}
    };
    show();sel.value=value;
    sel.addEventListener('sync',()=>{value=Number(sel.value);show();});
    sel.addEventListener('change',()=>{
      if(sel.value==='add'){sel.value=value;this.ui.addFile('amps',s);return;}
      value=Number(sel.value);this.queue(s,0,value);
    });
    return sel;
  }
  /** What a number without a known file says: empty, or unknown on a 48 kHz build that cannot list its files. */
  noName() { return this.ui.filesUnknown?.() ? 'Stored capture (name not readable)' : 'Empty — no capture'; }
  noCabText() { return isNative() ? 'Choosing the cab here needs a newer build of the 48 kHz firmware. Choose it on the pedal.' : 'Cabinet selection requires the IR-control firmware update.'; }
  /** The cabinets block s can play, as [value, text, whether the user named it]; c = the pedal's answer (LiveChain.cab). */
  cabChoices(s, c) {
    if (this.chainState?.types?.[s] !== NAM) {
      const names = this.ui.cabs?.() || {}, n = this.irSlots || this.live?.irSlots || 63;
      return [[0, '00 · Built in', false], ...Array.from({ length: n }, (_, k) => { const name = names[k]?.label || (c.number === k + 1 && c.exists ? c.name : ''); return [k + 1, `${two(k + 1)} · ${name || 'Empty — built-in fallback'}`, !!name]; })];
    }
    return [[0, 'No cab', false], [1, '00 · Built-in cab', false]];
  }
  /** The strip's CAB VOL, LOW CUT and HIGH CUT of a NAM: only there while it has a cab of its own. */
  showCabKnobs(s,cab,row=this.inspector?.querySelector?.('.knobrow')) {
    if(this.chainState?.types?.[s]!==NAM || !row)return;
    let n=0;for(const f of row.children){const gap=!!f.classList?.contains('cabbreak');f.hidden=(gap || !!f.classList?.contains('cabknob')) && !cab?.number;if(!f.hidden && !gap)n++;}
    row.style.setProperty('--n',Math.max(1,n));
  }
  cabField(s,cab) {
    const row=el('label','picker'), sel=el('select'), status=el('p','noparams');
    row.append(el('span','inputlabel','CAB'),sel,status);sel.dataset.cab='1';
    sel.setAttribute('aria-label','CAB');
    for(const [i,text,own] of this.cabChoices(s,cab))sel.add(keepName(new Option(text,i),own));
    if(this.ui.addFile && this.chainState?.types?.[s]!==NAM)sel.add(new Option('Add a cabinet…','add'));
    const show=c=>{
      const options=sel.options || sel.children;
      for(const [i,text,own] of this.cabChoices(s,c)){options[i].text=text;keepName(options[i],own);}
      cab=c;sel.value=c.number;status.textContent=c.override?'Cabinet bypassed: CAB OVERRIDE is on in pedal settings.':c.busy?'Loading cabinet…':c.error?'Cabinet unavailable — using built in.':!c.exists?'Empty cabinet slot — using built in.':'Cabinet choice is saved with the preset.';
    };
    show(cab);this.cabSync=c=>{show(c);this.showCabKnobs(s,c);};
    sel.onchange=()=>{
      if(sel.value==='add'){sel.value=cab.number;this.ui.addFile('cabs',s);return;}
      return this.act(()=>this.live.setCab(s,Number(sel.value)),'cabinet',true);
    };
    return row;
  }
  /** A vertical EQ slider on a graphic-EQ pedal. The hidden range input keeps the value, the keyboard control and
   *  what refresh()/'sync' update; drag the track or the cap, scroll (one step), double-click for 0 dB. */
  sliderField(s, i, p, v) {
    const id = `m-${s}-${i}`, row = el('div', 'field sliderfield'), inp = el('input', 'knobinput'), out = el('output', 'eqvalue');
    const track = el('div', 'eqtrack'), cap = el('div', 'eqcap'), label = el('label', 'eqlabel', eqLabel(p.name));
    inp.type = 'range'; inp.min = p.min; inp.max = p.max; inp.step = p.step; inp.id = id; inp.value = v; inp.dataset.p = i;
    label.htmlFor = id; out.htmlFor = id; label.title = p.name; track.title = `${p.name}: drag up or down, or scroll. Double-click: 0 dB.`;
    const span = p.max - p.min || 1;
    const show = () => {
      const x = Number(inp.value), t = formatValue(p, x);
      track.style.setProperty('--pos', (1 - (x - p.min) / span).toFixed(4));
      out.textContent = compactValue(p, x); inp.setAttribute('aria-valuetext', `${p.name} ${t}`); out.title = `${p.name}: ${t}`;
    };
    const set = x => {
      const st = Number(p.step) || 1, before = inp.value;
      inp.value = Math.min(p.max, Math.max(p.min, Math.round(x / st) * st));
      if (inp.value !== before) { show(); this.queue(s, i, Number(inp.value)); }
    };
    const at = e => { const r = track.getBoundingClientRect(); return p.max - Math.min(1, Math.max(0, (e.clientY - r.top) / (r.height || 1))) * span; };
    show(); inp.addEventListener('sync', show);
    inp.addEventListener('input', () => { show(); this.queue(s, i, Number(inp.value)); });
    let drag = false;
    track.addEventListener('pointerdown', e => {
      if (inp.matches(':disabled') || e.button) return;
      e.preventDefault(); e.stopPropagation(); inp.focus({ preventScroll: true });
      track.setPointerCapture(e.pointerId); drag = true; this.controlDrag = inp; row.classList.add('sliding'); set(at(e));
    });
    track.addEventListener('pointermove', e => { if (drag) set(at(e)); });
    const end = () => { drag = false; if (this.controlDrag === inp) this.controlDrag = null; row.classList.remove('sliding'); };
    track.addEventListener('pointerup', end); track.addEventListener('pointercancel', end); track.addEventListener('lostpointercapture', end);
    track.addEventListener('wheel', e => {
      if (inp.matches(':disabled')) return;
      e.preventDefault(); const st = Number(p.step) || 1; set(Number(inp.value) + (e.deltaY < 0 ? st : -st));
    }, { passive: false });
    track.addEventListener('dblclick', () => { if (!inp.matches(':disabled')) set(p.min <= 0 && p.max >= 0 ? 0 : p.initial); });
    track.append(cap);
    row.append(track, inp, out, label); return row;
  }
  /**
   * One parameter as a pedal control. Choices: a drop-down pill. Ranges: a knob.
   * The knob is drawn over a real range input (visually hidden), which stays the
   * value, the keyboard control and what refresh()/'sync' update. Drag up/down or
   * use the wheel to turn it (Shift: fine), double-click: back to the default.
   */
  field(s, i, p, v, mini = false) {
    if (workbench() && p.name === 'QUALITY' && p.labels?.length === 2) return this.qualityField(s, i, p, v);
    if (workbench() && p.labels?.length === 2) return this.workbenchToggleField(s, i, p, v);
    const id = `${mini ? 'm' : 'p'}-${s}-${i}`, label = el('label', 'knoblabel', mini ? p.name.replace(/\s+/g, '').slice(0, 6) : p.name);
    label.htmlFor = id;
    if (mini) { label.title = p.name; label.setAttribute('aria-label', p.name); }
    if (p.labels && p.labels.length === 2 && mini) {
      // On a pedal: a small slide switch under the knob panel (value, keyboard and 'sync' stay on the hidden <select>).
      const row = el('div', 'field pedalswitch'), inp = el('select', 'togglevalue'), tog = el('button', 'pswitch');
      p.labels.forEach((l, k) => inp.add(new Option(l, p.min + k)));
      inp.id = id; inp.value = v; inp.dataset.p = i; tog.type = 'button'; tog.setAttribute('role', 'switch'); tog.append(el('span', 'pswitch-thumb'));
      label.textContent = p.name.replace(/\s+/g, '').slice(0, 7);
      const show = () => {
        const up = (Number(inp.value) !== p.min) !== hqFirst(p), t = `${p.name}: ${p.labels[Number(inp.value) - p.min]}`;   // hqFirst: HQ is up on every pedal
        tog.setAttribute('aria-checked', up); tog.setAttribute('aria-label', t); tog.title = t;
      };
      tog.onclick = e => { e.stopPropagation(); if (inp.matches(':disabled')) return; inp.value = Number(inp.value) === p.min ? p.min + 1 : p.min; show(); this.queue(s, i, Number(inp.value)); };
      inp.addEventListener('change', () => { show(); this.queue(s, i, Number(inp.value)); });
      inp.addEventListener('sync', show); show();
      row.append(tog, inp, label); return row;
    }
    if (p.labels && p.labels.length === 2) {
      // A two-way choice is a bat-lever toggle over the same <select> (value, keyboard and 'sync' stay on it).
      const row = el('div', 'field togglefield'), inp = el('select', 'togglevalue'), tog = el('button', 'toggle');
      p.labels.forEach((l, k) => inp.add(new Option(l, p.min + k)));
      inp.id = id; inp.value = v; inp.dataset.p = i; tog.type = 'button';
      const show = () => {
        const up = (Number(inp.value) !== p.min) !== hqFirst(p);
        tog.innerHTML = toggleSvg(up); tog.setAttribute('aria-pressed', up);
        tog.setAttribute('aria-label', `${p.name}: ${p.labels[Number(inp.value) - p.min]}`);
      };
      tog.onclick = () => { inp.value = Number(inp.value) === p.min ? p.min + 1 : p.min; show(); this.queue(s, i, Number(inp.value)); };
      inp.addEventListener('change', () => { show(); this.queue(s, i, Number(inp.value)); });
      inp.addEventListener('sync', show); show();
      row.append(el('span', 'togglelabel', p.labels[hqFirst(p) ? 0 : 1]), tog, el('span', 'togglelabel', p.labels[hqFirst(p) ? 1 : 0]), inp, label); return row;
    }
    if (p.labels && !p.knob) {   // p.knob: a stepped choice turned on a knob (color.js stepped)
      const row = el('div', 'field choicefield'), inp = el('select'), wrap = el('div', 'choicepill');
      p.labels.forEach((l, k) => inp.add(new Option(l, p.min + k)));
      inp.id = id; inp.value = v; inp.dataset.p = i;
      inp.addEventListener('change', () => this.queue(s, i, Number(inp.value)));
      wrap.append(inp, el('span', 'choicecaret', '▾'));
      row.append(el('div', 'knobvalue choicehead', ' '), wrap, label); return row;
    }
    const row = el('div', 'field knobfield' + (mini ? ' minifield' : '')), out = el('output', 'knobvalue'), inp = el('input', 'knobinput');
    inp.type = 'range'; inp.min = p.min; inp.max = p.max; inp.step = p.step; inp.id = id; inp.value = v; inp.dataset.p = i;
    out.htmlFor = id;
    const knob = el('div', 'knob');
    knob.innerHTML = workbench() ? workbenchKnobSvg() : knobSvg(); knob.title = `${p.name}: drag up or down, or scroll (Shift: fine). Double-click: default.`;
    const pointer = knob.querySelector?.('.knob-pointer');
    const span = p.max - p.min || 1;
    if (RING.tails[this.chainState?.types?.[s]] === i) inp.dataset.ringTime = '1';   // a tail delay's TIME: syncCaps redraws it
    const show = () => {
      const x = Number(inp.value), cap = this.timeCap(s, i, x), t = cap ? cap.text : formatValue(p, x), pct = (x - p.min) / span;
      out.textContent = mini ? (cap ? cap.short : compactValue(p, x)) : t; if (mini) out.title = `${p.name}: ${t}`; inp.setAttribute('aria-valuetext', t);
      out.classList?.toggle('capped', !!cap); if (cap) out.title = cap.why; else if (!mini) out.removeAttribute?.('title');
      knob.style.setProperty('--pct', pct.toFixed(4));
      pointer?.setAttribute('transform', `rotate(${(-135 + 270 * pct).toFixed(1)} 60 60)`);
    };
    const set = x => {
      const before = inp.value; inp.value = Math.min(p.max, Math.max(p.min, x));
      if (inp.value !== before) { show(); this.queue(s, i, Number(inp.value)); }
    };
    show(); inp.addEventListener('sync', show);
    inp.addEventListener('input', () => { show(); this.queue(s, i, Number(inp.value)); });
    let drag = null;
    knob.addEventListener('pointerdown', e => {
      if (inp.matches(':disabled') || e.button) return;
      e.preventDefault(); inp.focus({ preventScroll: true });
      knob.setPointerCapture(e.pointerId); drag = { y: e.clientY, v: Number(inp.value) }; this.controlDrag = inp; knob.classList.add('turning');
    });
    knob.addEventListener('pointermove', e => {
      if (!drag) return;
      const px = e.shiftKey ? 600 : 160;          // pixels for a full sweep
      set(drag.v + (drag.y - e.clientY) / px * span);
    });
    const end = () => { drag = null; if (this.controlDrag === inp) this.controlDrag = null; knob.classList.remove('turning'); };
    knob.addEventListener('pointerup', end); knob.addEventListener('pointercancel', end); knob.addEventListener('lostpointercapture', end);
    knob.addEventListener('wheel', e => {
      if (inp.matches(':disabled')) return;
      e.preventDefault();
      const step = Math.max(Number(p.step) || 1, e.shiftKey ? 0 : span / 50);
      set(Number(inp.value) + (e.deltaY < 0 ? step : -step));
    }, { passive: false });
    knob.addEventListener('dblclick', () => { if (!inp.matches(':disabled')) set(p.initial); });
    const dial = el('div', 'knobdial'); dial.append(knob, inp);
    row.append(out, dial, label); return row;
  }
  async refresh(c) {
    this.chainState = c;
    if (this.strip?.querySelector) await this.syncStrip(c);
    if (this.paused || this.controlDrag || this.pending.size) return;
    if (!this.busy) await this.loadCtl();
    await this.syncCabs(c);
    const s = this.stripSlot(); if (s == null) return;   // no strip shown: nothing more to read
    const d = await this.live?.slot(s);
    if (!d || s !== this.stripSlot() || this.busy || this.pending.size || this.paused || this.controlDrag) return;
    if (d.type !== this.inspType) { await this.renderInspector(); return; }
    this.paintStrip(d.enabled);
    if(hasCab(d.type)){const cab=await this.live.cab(s);if(cab && s===this.stripSlot() && !this.busy && document.activeElement!==this.inspector.querySelector('[data-cab]'))this.cabSync?.(cab);}
    d.values.forEach((v, p) => {
      const inp = this.inspector.querySelector(`[data-p="${p}"]`);
      if (inp && document.activeElement !== inp) {
        const changed=Number(inp.value)!==v;
        if(changed)inp.value=v;
        if(changed || (d.type===33 && p===0))inp.dispatchEvent(new Event('sync'));
      }
    });
  }

  /** Poll: bring the knobs and switches on the pedals up to date with the pedal (what was changed there). */
  async syncStrip(c) {
    if (Date.now() - (this.loadedAt || 0) >= 4000) { try { await this.loadValues(c, true); } catch { return; } }   // the six slots are read every ~4 s, not every poll
    if (this.busy || this.pending.size || this.paused || this.controlDrag) return;
    for (const b of this.strip.children) {
      const s = Number(b.dataset.slot), d = this.vals?.[s];
      if (!d || d.type !== c.types[s]) continue;
      this.paintSwitch(s, d.enabled); this.paintDsp(b, s);
      d.values.forEach((v, p) => {
        const inp = b.querySelector(`[data-p="${p}"]`);
        if (inp && document.activeElement !== inp && Number(inp.value) !== v) { inp.value = v; inp.dispatchEvent(new Event('sync')); }
      });
    }
  }

  /** The block's approximate DSP percent on its tag, at its present QUALITY / MODE. */
  paintDsp(b, s) {
    this.paintTotal();
    const n = b?.querySelector?.('.block-dspn'), eff = catalog?.effects[this.chainState?.types[s]]; if (!n || !eff) return;
    const t = `≈${Math.max(1, percent(catalog, loadedCost(eff, this.vals?.[s]?.values)))}%`;
    if (n.textContent !== t) n.textContent = t;
  }
  /** The chain's approximate DSP total, under the free place. */
  paintTotal(b = this.strip.querySelector?.('.block.empty:has(.block-total)')) {
    const n = b?.querySelector?.('.block-sum'); if (!n || !this.chainState) return;
    const room = roomFor(catalog, this.chainState.types, this.vals, Number(b.dataset.slot)), t = `≈${room.used}%`;
    if (n.textContent === t) return;
    n.textContent = t; n.parentNode.title = `The whole chain uses ≈${room.used}% of the DSP; the pedal accepts up to ${room.limit}%`;
    n.parentNode.classList.toggle('near', room.left < 5);
  }
  queue(s, p, v, record = true) {
    if (!this.live) return;
    this.edits = (this.edits || 0) + 1;
    this.lastParamAt = Date.now();
    const d = this.vals?.[s];
    if (d) { const was = d.values[p]; if (record && was !== undefined && was !== v) this.record({ kind: 'param', s, p, from: was, to: v }); d.values[p] = v; }
    if (catalog?.effects[d?.type]?.loadBy?.param === p || catalog?.effects[d?.type]?.flat?.some(f => f[0] === p)) this.paintDsp(this.strip.querySelector?.(`[data-slot="${s}"]`), s);
    if (catalog?.effects[d?.type]?.room === 2) this.syncCaps();   // a ring owner's QUALITY or TAPE's moves a tail delay's cap
    this.mirror(s, p, v);
    this.pending.set(`${s}:${p}`, v);
    if (this.paramWork) return;
    const live = this.live, pending = this.pending;
    this.paramWork = new Promise(resolve => setTimeout(async () => {
      try { await this.flushParams(live, pending); }
      finally { if (this.pending === pending) this.paramWork = null; resolve(); }
    }, 40));
  }
  /** The blocks of the chain with a bass switch: INSTR (GTR / BASS, their last setting) or BLEND's PICKUP BASS, as
   *  { s, p, bass, value }. A block the pedal answers without the switch (an earlier Frost) is left out. */
  bassSwitches() {
    const c = this.chainState, out = [];
    for (const s of c?.order || []) {
      const d = this.vals?.[s], eff = catalog?.effects[d?.type];
      if (!eff || d.type !== c.types[s]) continue;
      const ps = eff.params, last = ps.length - 1;
      const p = ps[last]?.name === 'INSTR' ? last : ps.findIndex(x => x.name === 'PICKUP' && x.labels?.[x.max] === 'BASS');
      if (p >= 0 && d.values[p] !== undefined) out.push({ s, p, bass: ps[p].max, value: d.values[p] });
    }
    return out;
  }
  /** Every bass switch of the chain is on BASS (false when the chain has none). */
  get allBass() { const w = this.bassSwitches(); return w.length > 0 && w.every(x => x.value === x.bass); }
  /** All bass switches of the chain to BASS, or back to GTR when all already are (PICKUP BASS back to SINGLE), as one
   *  undo step. Each block keeps its own switch, saved with the preset as before. Returns how many changed. */
  allInstr(bass = !this.allBass) {
    if (!this.live || !this.chainState?.editable || this.locked || this.paused) return 0;
    const edits = [];
    for (const w of this.bassSwitches()) {
      const to = bass ? w.bass : w.value === w.bass ? 0 : w.value;
      if (to !== w.value) { edits.push({ s: w.s, p: w.p, from: w.value, to }); this.queue(w.s, w.p, to, false); }
    }
    if (edits.length) this.record({ kind: 'many', s: edits[0].s, edits });
    return edits.length;
  }
  /** One parameter request at a time, retaining the newest value of each knob while the pedal catches up. */
  async flushParams(live, pending) {
    try { await this.inflight; } catch { /* a failed poll must not swallow edits */ }
    const current = () => this.live === live && this.pending === pending;
    let failed = false;
    while (current() && pending.size) {
      const key = pending.keys().next().value, [s, p] = key.split(':').map(Number), type = this.vals?.[s]?.type;
      let value, ok = false;
      for (let attempt = 0; attempt < 4 && current(); attempt++) {
        value = pending.get(key);
        try { ok = await live.setParam(s, p, value); } catch { ok = false; }
        if (!current()) return;
        if (ok) break;
        if (attempt === 3) break;
        await new Promise(r => setTimeout(r, 40 * (attempt + 1)));
        if (!current()) return;
        // Never retry an old knob value onto an effect replaced by another controller.
        let d = null; try { d = await live.slot(s); } catch { /* report the failed write below */ }
        if (!current()) return;
        if (type == null || !d || d.type !== type) break;
      }
      this.edits++; this.lastParamAt = Date.now();
      if (ok) { this.ui.edited(); if (pending.get(key) === value) pending.delete(key); }
      else { pending.delete(key); failed = true; this.loadedAt = 0; }
      if (pending.size) await new Promise(r => setTimeout(r, 40));
    }
    // Keep the captured pointer and controls intact even if a real, persistent busy state needs reporting.
    if (failed && current()) this.ui.refused('The pedal could not apply a control value. Wait for its current operation to finish, then try again.');
  }
  async act(fn, what, rerender = false, why = '') {
    if (!this.live) return;
    this.busy = true; this.edits = (this.edits || 0) + 1; let ok = false;
    this.live.why = null;   // setType names the cause of a refusal here
    try { ok = await fn(); } catch { ok = false; }
    finally { this.busy = false; this.edits++; }
    if (ok) this.ui.edited();
    // The page's own estimate (why) explains a DSP LIMIT or CHAIN TOO BIG best; a lost link or a busy pedal is said as such.
    else this.ui.refused(what === 'effect' ? (/^(link|busy)$/.test(this.live?.why) ? typeRefusalText(this.live.why) : why || typeRefusalText(this.live?.why))
      : what === 'order' ? 'The pedal did not accept the new order (it may be busy). Reordering from the website needs Frost 32p or later.'
      : 'The pedal is busy; try again in a moment.');
    if ((rerender || !ok) && this.live) { const c = await this.live.chain(); if (c) { this.noteRefusals(c); await this.render(c); } }
    return ok;
  }
}

