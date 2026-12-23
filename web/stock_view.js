// Frost web: "Stock GP-5" layout comparison (an honest picture of the signal chain, not of the sound).
// The stock firmware has a fixed chain of ten module positions; Frost has six reorderable blocks. This strip
// shows where each Frost block would sit in the stock layout, and which blocks the stock chain cannot hold.
// Only generic module labels are used: no stock model names, no stock preset contents. Nothing here is audio.
// The optional backup reader lists the preset NAMES of the user's own OpenGP5 backup file, locally.
import { loadCatalog } from './live.js?v=1.19.0';
import { keepName } from './i18n.js?v=1.19.0';

const KEY = 'frost.stockcompare';
/** The stock chain in signal order, drawn in three groups. */
export const STOCK_MODULES = ['NR', 'PRE', 'DST', 'NS', 'AMP', 'CAB', 'EQ', 'MOD', 'DLY', 'RVB'];
const GROUPS = [['NR', 'PRE', 'DST', 'NS'], ['AMP', 'CAB'], ['EQ', 'MOD', 'DLY', 'RVB']];
const MODULE_TITLE = { NR: 'Noise reduction', PRE: 'Pre-effect', DST: 'Drive / distortion', NS: 'Noise suppressor', AMP: 'Amp', CAB: 'Cabinet', EQ: 'Equalizer', MOD: 'Modulation', DLY: 'Delay', RVB: 'Reverb' };
// Indexes into effects.json categories.
const CAT = { OD: 0, DIST: 1, DLY: 2, RVB: 3, MOD: 4, DYN: 5, UTIL: 6, AMP: 7 };

/** The stock module a Frost effect belongs in: [primary, overflow?] (overflow tried only after every primary), or null (Frost only). */
export function stockTarget(eff) {
  if (!eff) return null;
  const name = String(eff.name || '').toUpperCase(), c = eff.category;
  if (c === CAT.OD || c === CAT.DIST) return ['DST', 'PRE'];
  if (name.includes('COMP')) return ['PRE'];
  if (name.includes('NOISE GATE')) return ['NR'];
  if (name.includes('SUPPRESSOR')) return ['NS'];
  if ((c === CAT.DYN || c === CAT.UTIL) && name.includes('EQ')) return ['EQ'];
  if (name.includes('CABINET IR')) return ['CAB'];
  if (c === CAT.AMP) return name.includes('NAM') || name.includes('CAPTURE') ? null : ['AMP'];
  if (c === CAT.MOD) return ['MOD'];
  if (c === CAT.DLY) return ['DLY'];
  if (c === CAT.RVB) return ['RVB'];
  return null;
}

/**
 * Put the Frost chain onto the stock layout. `chain` is the LiveView's chainState ({order, types, enabled}).
 * Returns { slots: {NR: {name, color, on, slot} | null, ...}, only: [{name, color, on, slot}] } in chain order.
 */
export function mapChain(chain, catalog) {
  const slots = Object.fromEntries(STOCK_MODULES.map(m => [m, null])), only = [];
  if (!chain || !catalog) return { slots, only };
  const items = [];
  for (const s of chain.order || []) {
    const eff = catalog.effects[chain.types[s]];
    if (!eff) continue;
    items.push({ name: eff.name, color: catalog.colors[eff.category], on: !!chain.enabled[s], slot: s, target: stockTarget(eff) });
  }
  const placed = new Set();
  const put = (it, m) => { if (slots[m]) return; const { target, ...rest } = it; slots[m] = rest; placed.add(it); };
  for (const it of items) if (it.target) put(it, it.target[0]);                                    // the first in chain order fills the module
  for (const it of items) if (it.target && !placed.has(it) && it.target[1]) put(it, it.target[1]); // a second drive goes to PRE when free
  for (const it of items) if (!placed.has(it)) { const { target, ...rest } = it; only.push(rest); }
  return { slots, only };
}

/** Preset names from an OpenGP5 backup file's text: [{n, name}]. Throws an Error with a friendly message. */
export function parseBackup(text) {
  let json;
  try { json = JSON.parse(text); } catch { throw new Error('That file is not an OpenGP5 backup (it is not JSON).'); }
  if (!json || json.format !== 'opengp5-backup') throw new Error('That file is not an OpenGP5 backup.');
  const list = json.parts?.[0]?.presets;
  if (!Array.isArray(list)) throw new Error('This backup has no preset list.');
  const out = [];
  for (const p of list) {
    const n = Number(p?.n);
    if (!Number.isInteger(n) || n < 0 || typeof p?.name !== 'string') continue;
    out.push({ n, name: p.name.replace(/[\u0000-\u001f\u007f]/g, '').trim().slice(0, 32) });   // names only: the preset data is never decoded
  }
  if (!out.length) throw new Error('This backup has no presets.');
  return out;
}

const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const pad2 = n => String(n).padStart(2, '0');

export class StockView {
  /** panel: the section to show or hide; button: the toggle; live: the LiveView; toast(text, kind); force: switch on whatever was saved. */
  constructor({ panel, button, live, toast, force = false }) {
    this.panel = panel; this.button = button; this.live = live; this.toast = toast || (() => {}); this.catalog = null; this.backup = null;
    let on = force;
    try { on = on || localStorage.getItem(KEY) === '1'; } catch { /* storage blocked */ }
    this.build();
    button.onclick = () => this.set(!this.on, true);
    live.addEventListener('render', () => this.refresh());
    this.set(on, false);
    loadCatalog().then(c => { this.catalog = c; this.refresh(); }).catch(() => {});
  }
  set(on, save) {
    this.on = on;
    this.button.setAttribute('aria-pressed', on);
    this.panel.hidden = !on;
    this.panel.closest('.rig')?.classList.toggle('stock-on', on);
    if (save) { try { localStorage.setItem(KEY, on ? '1' : '0'); } catch { /* storage blocked */ } }
    if (on) this.refresh();
  }
  build() {
    const p = this.panel; p.textContent = '';
    const main = el('div', 'stock-main');
    main.append(el('h2', 'stock-title', 'Stock GP-5 (simulated layout)'));
    this.chainEl = el('div', 'stock-chain'); this.chainEl.setAttribute('role', 'list'); this.chainEl.setAttribute('aria-label', 'Stock GP-5 module chain, input to output');
    this.onlyEl = el('div', 'stock-only');
    main.append(this.chainEl, this.onlyEl, el('p', 'stock-note', "Layout comparison only. Frost cannot play the stock firmware's sounds; no stock model names are shown."));
    const side = el('div', 'stock-bank');
    this.openBtn = el('button', 'btn small ghost', 'Open stock backup…'); this.openBtn.type = 'button';
    this.file = el('input'); this.file.type = 'file'; this.file.accept = '.gp5backup,application/json'; this.file.hidden = true;
    this.file.setAttribute('aria-label', 'Stock backup file');
    this.openBtn.onclick = () => this.file.click();
    this.file.onchange = async () => { const f = this.file.files?.[0]; this.file.value = ''; if (f) await this.load(f); };
    this.bankLabel = el('div', 'stock-banklabel'); this.bankList = el('ol', 'stock-banklist'); this.bankList.tabIndex = 0;
    this.bankList.setAttribute('aria-label', 'Your stock presets');
    side.append(this.openBtn, this.file, this.bankLabel, this.bankList);
    p.append(main, side);
    this.renderBank();
  }
  /** Read a backup file in this page only (never uploaded) and list its preset names. */
  async load(file) {
    try {
      if (file.size > 64 * 1024 * 1024) throw new Error('That file is too big to be an OpenGP5 backup.');
      this.backup = { name: file.name, presets: parseBackup(await file.text()) };
    } catch (e) { this.toast(e.message || 'Could not read that file.', 'bad'); return false; }
    this.renderBank(); return true;
  }
  renderBank() {
    this.bankList.textContent = ''; this.bankLabel.textContent = '';
    this.panel.classList.toggle('has-bank', !!this.backup);
    if (!this.backup) { this.bankLabel.textContent = 'Read your own OpenGP5 backup to list its preset names. The file stays on this computer.'; return; }
    const name = el('span', 'stock-bankfile', this.backup.name); keepName(name);
    this.bankLabel.append('Your stock presets (from ', name, ')');
    for (const { n, name: nm } of this.backup.presets) { const li = el('li', '', `${pad2(n)} ${nm}`); keepName(li); this.bankList.append(li); }
  }
  refresh() {
    if (!this.on || !this.catalog) return;
    const m = mapChain(this.live.chainState, this.catalog);
    this.chainEl.textContent = '';
    for (const g of GROUPS) {
      const grp = el('div', 'stock-group');
      for (const mod of g) {
        const it = m.slots[mod], t = el('div', 'stock-tile ' + (it ? (it.on ? 'filled' : 'filled off') : 'empty'));
        t.setAttribute('role', 'listitem'); t.title = MODULE_TITLE[mod];
        if (it) t.style.setProperty('--fx', it.color);
        const fx = el('span', 'stock-fx', it ? it.name : '—'); if (it) keepName(fx);
        t.append(el('span', 'stock-mod', mod), fx);
        t.setAttribute('aria-label', `${MODULE_TITLE[mod]}: ${it ? `${it.name}${it.on ? '' : ', off'}` : 'empty'}`);
        grp.append(t);
      }
      this.chainEl.append(grp);
    }
    this.onlyEl.textContent = '';
    this.onlyEl.append(el('span', 'stock-onlylabel', 'Frost only'));
    if (!m.only.length) this.onlyEl.append(el('span', 'stock-none', '—'));
    for (const it of m.only) {
      const c = el('span', 'stock-chip' + (it.on ? '' : ' off'), it.name); c.style.setProperty('--fx', it.color); keepName(c); this.onlyEl.append(c);
    }
  }
}
