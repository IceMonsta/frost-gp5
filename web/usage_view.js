// Presets page, "Effect usage": which effects the presets on the pedal use, most used first, and which none uses.
// Counted here from the records the Presets page already read (effect_usage.js); nothing is sent anywhere.
import { effectUsage, presetBlocks, usageCsv } from './effect_usage.js?v=1.19.0';
import { loadCatalog } from './live.js?v=1.19.0';
import { chainColor } from './color.js?v=1.19.0';
import { keepName } from './i18n.js?v=1.19.0';
import { TELEMETRY_URL, consent, setConsent } from './telemetry.js?v=1.19.0';

const CODE = ['DRV', 'DST', 'DLY', 'RVB', 'MOD', 'DYN', 'UTL', 'AMP', 'PIT'];
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const pad2 = n => String(n).padStart(2, '0');
const plural = (n, one, many) => `${n} ${n === 1 ? one : many}`;

export class UsageView {
  /** root: the panel; toggle: the button that opens it; library: the preset library it replaces while open. */
  constructor(root, toggle, library) {
    this.root = root; this.toggle = toggle; this.library = library;
    this.store = null; this.presets = null; this.chains = null; this.onlyOn = false; this.catalog = null; this.token = 0;
    toggle.onclick = () => this.open(root.hidden);
    loadCatalog().then(c => { this.catalog = c; if (!root.hidden) this.render(); }).catch(() => {});
  }
  get shown() { return !this.root.hidden; }
  open(on) {
    this.root.hidden = !on; this.library.hidden = on;
    this.toggle.setAttribute('aria-pressed', on); this.toggle.textContent = on ? 'Back to presets' : 'Effect usage';
    if (on) this.refresh();
  }
  /** The Presets page has (re)read the list: count again when the panel shows. */
  update(store, presets) {
    if (store === this.store && presets === this.presets) return;
    this.store = store; this.presets = presets; this.chains = null;
    if (this.shown) this.refresh();
  }
  async refresh() {
    const token = ++this.token, store = this.store, presets = this.presets;
    if (store && presets && !this.chains) {
      const slots = Object.keys(presets).map(Number).sort((a, b) => a - b), raw = presets.records, chains = [];
      // a pedal's list carries every record (store.js presets); the demo keeps them in memory (one cheap read each)
      if (!raw && !store.demo) { this.chains = null; this.render('Read the presets again to count their effects.'); return; }
      for (const i of slots) {
        try { const r = raw ? raw[i] : await store.presetGet(i); if (r) chains.push(presetBlocks(i, r)); } catch { /* a damaged record is left out */ }
      }
      if (token !== this.token) return;
      this.chains = chains;
    }
    this.render();
  }
  render(message) {
    const r = this.root, c = this.catalog; r.replaceChildren();
    const head = el('div', 'usagehead'), title = el('h2', 'usagetitle', 'Effect usage');
    title.id = 'usage-title'; head.append(title);
    const sub = el('p', 'usagesub'); head.append(sub); r.append(head);
    if (!this.store) { sub.textContent = 'Connect the pedal or open the demo to count the effects in your presets.'; return; }
    if (message) { sub.textContent = message; return; }
    if (!c || !this.chains) { sub.textContent = 'Counting…'; return; }
    const u = effectUsage(c, this.chains, { onlyOn: this.onlyOn }), total = u.effects.length + u.unused.length;
    if (!u.presets) { sub.textContent = 'No presets yet. Save one from the Editor or on the pedal, then come back here.'; return; }
    sub.textContent = this.onlyOn
      ? `${plural(u.presets, 'preset', 'presets')} switch on ${u.effects.length} of the ${total} effects; ${u.unused.length} ${u.unused.length === 1 ? 'is' : 'are'} on in none.`
      : `${plural(u.presets, 'preset', 'presets')} use ${u.effects.length} of the ${total} effects; ${u.unused.length} ${u.unused.length === 1 ? 'is' : 'are'} in none.`;

    const tools = el('div', 'usagetools'), seg = el('div', 'usageseg');
    seg.setAttribute('role', 'group'); seg.setAttribute('aria-label', 'Which blocks count');
    for (const [label, on] of [['Every block', false], ['Only blocks switched on', true]]) {
      const b = el('button', this.onlyOn === on ? 'btn small primary' : 'btn small ghost', label); b.type = 'button'; b.setAttribute('aria-pressed', this.onlyOn === on);
      b.onclick = () => { if (this.onlyOn !== on) { this.onlyOn = on; this.render(); } };
      seg.append(b);
    }
    const csv = el('button', 'btn small ghost', 'Download CSV'); csv.type = 'button';
    csv.onclick = () => {
      const url = URL.createObjectURL(new Blob([usageCsv(u, c)], { type: 'text/csv' })), a = el('a');
      a.href = url; a.download = 'frost-effect-usage.csv'; document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(url), 1000);
    };
    tools.append(seg, csv); r.append(tools);
    r.append(el('p', 'usagenote', `Counted from the presets saved on the pedal, here in this browser: it shows what your sounds are built from, not how long you played each one.${TELEMETRY_URL ? '' : ' Nothing is sent anywhere.'}`));
    if (TELEMETRY_URL) {   // the opt-in for the anonymous weekly report (telemetry.js)
      const l = el('label', 'usageshare'), box = el('input');
      box.type = 'checkbox'; box.checked = consent(localStorage) === 'on';
      box.onchange = () => setConsent(localStorage, box.checked);
      l.append(box, el('span', '', 'Share anonymous effect usage with the Frost developer (once a week: which effects your presets use and the firmware version; no names, no files)'));
      r.append(l);
    }

    // families: how much of each the presets use
    const fam = el('div', 'usagefams');
    for (const f of u.categories) {
      if (!f.total) continue;
      const card = el('div', 'usagefam'), bar = el('span', 'usagebar'), fill = el('i');
      card.style.setProperty('--fx', chainColor(c, f.category));
      fill.style.width = `${Math.round(100 * f.used / f.total)}%`; bar.append(fill);
      card.append(el('b', 'usagefamname', f.name), bar, el('small', '', `${f.used} of ${f.total} effects · in ${plural(f.presets, 'preset', 'presets')}`));
      fam.append(card);
    }
    r.append(this.section('By family', fam));

    // most used first; a row opens on the presets that use it
    const most = el('ol', 'usagelist'), top = Math.max(1, ...u.effects.map(e => e.presets));
    for (const e of u.effects) {
      const li = el('li', e.on ? '' : 'off'), d = el('details'), s = el('summary'), bar = el('span', 'usagebar'), fill = el('i');
      li.style.setProperty('--fx', e.category >= 0 ? chainColor(c, e.category) : 'currentColor');
      fill.style.width = `${Math.round(100 * e.presets / top)}%`; bar.append(fill);
      const name = keepName(el('span', 'usagename', e.name));
      const count = this.onlyOn ? plural(e.presets, 'preset', 'presets') : `${plural(e.presets, 'preset', 'presets')} · ${e.on ? `${e.on} on` : 'always off'}`;
      s.append(el('span', 'usagedot'), el('span', 'usagecode', e.type === 3 ? 'CAB' : e.type === 33 ? 'NAM' : CODE[e.category] || ''), name, bar, el('span', 'usagecount', count));
      const uses = el('ul', 'usageuses');
      for (const p of e.uses) { const x = el('li', p.on ? '' : 'off'); x.append(el('span', 'usageslot', pad2(p.slot + 1)), keepName(el('span', '', p.name || '(no name)'))); if (!p.on) x.append(el('small', '', 'off')); uses.append(x); }
      d.append(s, uses); li.append(d); most.append(li);
    }
    r.append(this.section('Most used', most));

    // in presets, but switched off in every one: kept "just in case", or not working out
    if (!this.onlyOn) {
      const off = u.effects.filter(e => !e.on);
      if (off.length) r.append(this.section('In presets, always switched off', this.chips(off, c)));
    }

    // never used, by family
    const none = el('div', 'usagenone');
    for (const f of u.categories) {
      const list = u.unused.filter(e => e.category === f.category); if (!list.length) continue;
      const g = el('div', 'usagegroup'); g.style.setProperty('--fx', chainColor(c, f.category));
      g.append(el('b', 'usagefamname', f.name), this.chips(list, c)); none.append(g);
    }
    if (!u.unused.length) none.append(el('p', 'usagesub', 'Every effect is in at least one preset.'));
    r.append(this.section(this.onlyOn ? 'Never switched on in a preset' : 'In no preset', none));
  }
  section(title, body) { const s = el('section', 'usagesec'); s.append(el('h3', 'usagesectitle', title), body); return s; }
  chips(list, c) {
    const ul = el('ul', 'usagechips');
    for (const e of list) { const li = keepName(el('li', '', e.name)); li.style.setProperty('--fx', e.category >= 0 ? chainColor(c, e.category) : 'currentColor'); ul.append(li); }
    return ul;
  }
}
