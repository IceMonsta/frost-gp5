// Frost web: interface language. English is the default and the source text; the other languages live in
// lang/ (one file each, listed in lang/index.js) and are loaded only when chosen.
//
// The page and its scripts keep writing English: English stays the source text everywhere. When another
// language is chosen, this module swaps each piece of English the page shows (text nodes, and the
// placeholder, title, aria-label and alt attributes) for its translation, and keeps doing so as the page
// changes (toasts, dialogs, lists). Text without a translation stays in English, so a new or changed
// English string never breaks anything: it just shows in English until the table catches up.
//
// The tables translate interface text only. Names that belong to the user (presets, songs, parts,
// models, cabinets) and the pedal's own words (effect and knob names, menu words such as PRESETS or SAVE)
// are not in them. A name is never translated anywhere, even when it matches interface text (a preset
// called "Language" or "Editor"): elements that show one are marked with data-i18n-skip (see keepName),
// and inside a sentence a name fills a {} hole of a pattern, which is shown as written (see makeTranslator).
import { LANGUAGES } from './lang/index.js?v=1.19.0';

const LANGS = LANGUAGES.map(l => l.code);
const KEY = 'frost.lang';
const tables = new Map();          // language code -> its loaded table
const ATTRS = ['placeholder', 'title', 'aria-label', 'alt', 'label'];
const SKIP = 'script, style, textarea, code, pre, [contenteditable], [data-i18n-skip]';

let lang = 'en';
let current = () => null;          // the translator for the language in use
const textShown = new WeakMap();   // text node -> the translation this module wrote into it
const textSource = new WeakMap();  // text node -> the English the page wrote
const attrShown = new WeakMap();   // element -> { attribute: translation written }
const attrSource = new WeakMap();  // element -> { attribute: English written by the page }

const escapeRe = s => s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');

/** The holes of a pattern's English, in order: 'value' for {} and 'text' for {text}. */
export const holesOf = en => [...en.matchAll(/\{(text)?\}/g)].map(m => m[1] ? 'text' : 'value');

/** A translator for one table: (English text) -> translation, or null to leave the text as it is.
 *  Leading and trailing spaces are kept; spaces inside are normalized, as the browser shows them anyway.
 *  Patterns: "{} of {} used" matches /^(.+?) of (.+?) used$/; the translation says {0}, {1}, ... in its
 *  own order. What fills a {} hole is a value (a number, or a name: a preset, song, model, file...) and
 *  is shown exactly as the page wrote it, so a preset called "Language" stays "Language" inside any
 *  sentence. Only a {text} hole, filled with the page's own wording (an operation such as "Saving a
 *  preset", a state such as "playing now"), is translated too. */
export function makeTranslator(table) {
  const exact = new Map(Object.entries(table.text || {}));
  const patterns = Object.entries(table.patterns || {}).map(([en, out]) =>
    [new RegExp('^' + en.split(/\{(?:text)?\}/).map(escapeRe).join('([\\s\\S]*?)') + '$'), out, en.replace(/\{(?:text)?\}/g, '').length, holesOf(en)]);
  // -> { out, score } or null. The score is how much of the text the table explains: an exact entry
  // explains all of it; a pattern, its fixed text plus what its {text} holes explain. When several
  // patterns match, the highest score wins: usually the one with the most fixed text, but "Reading a
  // preset failed: the preset could not be read" is read as "{text} failed: {text}", whose two pieces
  // the table knows, rather than as "{text} could not be read".
  const lookup = (core, depth) => {
    const hit = exact.get(core);
    if (hit !== undefined) return { out: hit, score: core.length };
    if (depth > 1) return null;
    let best = null;
    for (const [re, out, fixed, holes] of patterns) {
      const m = core.match(re);
      if (!m) continue;
      let score = fixed;
      const pieces = holes.map((kind, i) => {
        const piece = m[i + 1] ?? '';
        if (kind !== 'text' || !/[A-Za-z]/.test(piece)) return piece;
        const inner = lookup(piece.trim(), depth + 1);
        if (!inner) return piece;
        score += inner.score;
        return piece.match(/^\s*/)[0] + inner.out + piece.match(/\s*$/)[0];
      });
      if (!best || score > best.score) best = { score, out: out.replace(/\{(\d+)\}/g, (_, n) => pieces[+n] ?? '') };
    }
    return best;
  };
  return text => {
    if (typeof text !== 'string' || !/[A-Za-z]/.test(text)) return null;
    const lead = text.match(/^\s*/)[0], trail = text.match(/\s*$/)[0];
    const found = lookup(text.slice(lead.length, text.length - trail.length).replace(/\s+/g, ' '), 0);
    return found === null ? null : lead + found.out + trail;
  };
}

/** The translation of one piece of English in the language in use, or null to leave it as it is. */
export const translate = text => current(text);

const skipped = node => {
  const el = node.nodeType === 1 ? node : node.parentElement;
  return !el || !!el.closest(SKIP);
};

function doText(node) {
  const now = node.data;
  if (textShown.get(node) === now) return;            // this module's own write
  textSource.set(node, now);                          // the page wrote new English
  const out = skipped(node) ? null : translate(now);
  if (out !== null && out !== now) { textShown.set(node, out); node.data = out; }
  else textShown.delete(node);
}

function doAttr(el, name) {
  const now = el.getAttribute(name);
  if (now === null) return;
  const shown = attrShown.get(el) || {}, source = attrSource.get(el) || {};
  if (shown[name] === now) return;
  source[name] = now; attrSource.set(el, source);
  const out = skipped(el) ? null : translate(now);
  if (out !== null && out !== now) { shown[name] = out; attrShown.set(el, shown); el.setAttribute(name, out); }
  else { delete shown[name]; attrShown.set(el, shown); }
}

function walk(root) {
  if (root.nodeType === 3) return doText(root);
  if (root.nodeType !== 1 || root.matches(SKIP)) return;
  for (const name of ATTRS) if (root.hasAttribute(name)) doAttr(root, name);
  const texts = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  for (let n = texts.nextNode(); n; n = texts.nextNode()) doText(n);
  for (const el of root.querySelectorAll(ATTRS.map(a => `[${a}]`).join(','))) for (const name of ATTRS) if (el.hasAttribute(name)) doAttr(el, name);
}

// Back to the English the page wrote, wherever this module changed it.
function restore(root) {
  const texts = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
  for (let n = texts.nextNode(); n; n = texts.nextNode()) {
    if (textShown.get(n) === n.data && textSource.has(n)) { const en = textSource.get(n); textShown.delete(n); n.data = en; }
  }
  for (const el of root.querySelectorAll(ATTRS.map(a => `[${a}]`).join(','))) {
    const shown = attrShown.get(el), source = attrSource.get(el);
    if (!shown || !source) continue;
    for (const name of Object.keys(shown)) if (el.getAttribute(name) === shown[name]) { delete shown[name]; el.setAttribute(name, source[name]); }
  }
}


let titleSource = '';
function apply() {
  document.documentElement.lang = lang;
  if (lang === 'en') { current = () => null; restore(document.body); if (titleSource) document.title = titleSource; }
  else { current = makeTranslator(tables.get(lang)); titleSource ||= document.title; document.title = translate(titleSource) ?? titleSource; walk(document.body); }
  for (const s of document.querySelectorAll('select[data-lang-select]')) s.value = lang;
}

async function load(code) {
  if (code === 'en' || tables.has(code)) return;
  const entry = LANGUAGES.find(l => l.code === code);
  tables.set(code, (await entry.load()).default);
}

/** The languages this page offers: [{ code, name }], English first. */
export const languages = () => LANGUAGES.map(({ code, name }) => ({ code, name }));

/** The language in use: a code from lang/index.js ('en', 'pt-BR', ...). */
export const currentLanguage = () => lang;

/** Choose the interface language; it is remembered in this browser. Resolves once the page shows it. */
let asked = null;
export async function setLanguage(next) {
  if (!LANGS.includes(next) || next === lang) return;
  asked = next;
  await load(next);
  if (asked !== next) return;                       // another language was chosen meanwhile
  if (lang !== 'en') { lang = 'en'; current = () => null; restore(document.body); }
  lang = next;
  try { localStorage.setItem(KEY, next); } catch {}
  apply();
}

/** Mark an element that shows a name the user chose (a song, a preset...), or unmark it when it shows
 *  interface text again, such as "No preset". Marked elements are never translated. */
export function keepName(el, own = true) {
  if (!el.dataset) return el;                      // not a page element (a test double)
  if (own) el.dataset.i18nSkip = ''; else delete el.dataset.i18nSkip;
  return el;
}

// The saved choice (older pages saved 'pt'), else the first of the browser's languages this page has.
function initial() {
  let saved = null;
  try { saved = localStorage.getItem(KEY); } catch {}
  if (saved === 'pt') saved = 'pt-BR';
  if (LANGS.includes(saved)) return saved;
  for (const want of navigator.languages || [navigator.language || 'en']) {
    const exact = LANGS.find(c => c.toLowerCase() === String(want).toLowerCase());
    const base = LANGS.find(c => c.split('-')[0] === String(want).split('-')[0].toLowerCase());
    if (exact || base) return exact || base;
  }
  return 'en';
}

/** Start once, after the page is in place. Fills every select[data-lang-select] with the languages, each
 *  named in its own language (never translated). */
export async function startI18n() {
  for (const s of document.querySelectorAll('select[data-lang-select]')) {
    s.replaceChildren(...LANGUAGES.map(({ code, name }) => { const o = document.createElement('option'); o.value = code; o.lang = code; o.textContent = name; o.dataset.i18nSkip = ''; return o; }));
    s.value = 'en';
    s.addEventListener('change', () => setLanguage(s.value));
  }
  // Messages the browser shows by itself (form validation) go through here too.
  const setValidity = HTMLInputElement.prototype.setCustomValidity;
  HTMLInputElement.prototype.setCustomValidity = function (message) { return setValidity.call(this, message ? translate(message) ?? message : message); };
  new MutationObserver(list => {
    if (lang === 'en') return;
    for (const m of list) {
      if (m.type === 'characterData') doText(m.target);
      else if (m.type === 'attributes') doAttr(m.target, m.attributeName);
      else for (const n of m.addedNodes) walk(n);
    }
  }).observe(document.body, { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ATTRS });
  const first = initial();
  if (first !== 'en') { try { await setLanguage(first); } catch { /* the table could not load: stay in English */ } }
}
