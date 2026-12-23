// Frost web: the drawn gear of the live editor as SVG. Every block, the amp, the NAM capture and the cabinet included,
// is a stompbox painted in its category colour, the same as the pedal's own screen (effects.json "colors",
// engine/control_catalog.h). The skin's CSS variables (rig.css, [data-skin]) only restyle what carries no category
// (knobs, the empty slot, cables). Pure functions: they return SVG text.

import { isColor, isPoster, colorLayout, colorPedal, colorEmpty, colorShape } from './color.js?v=1.18.19';
const CAB = 3, NAM = 33, AMP_CATEGORY = 7;
/** What a block looks like: 'pedal', 'amp', 'capture', 'cab' or 'empty'. */
export const gearKind = (type, eff) => !eff ? 'empty' : type === CAB ? 'cab' : type === NAM ? 'capture' : eff.category === AMP_CATEGORY ? 'amp' : 'pedal';
/** [width / height, height relative to a pedal] of a block: a pedal is 100 x 175, and so are the amp, the capture and the cabinet. */
const PEDAL_SHAPE = [100 / 175, 1];
const CHIPS = ['OD', 'DS', 'DLY', 'REV', 'MOD', 'DYN', 'UTL', 'AMP', 'PIT'];
/** The short tag above a block: its category and its number among the blocks of that category. */
export const gearChip = (type, eff, nth) => !eff ? '—' : type === CAB ? 'CAB' : type === NAM ? 'NAM' : `${CHIPS[eff.category] || 'FX'} ${nth}`;

let uid = 0;
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const angle = p => -135 + 270 * ((p.initial - p.min) / ((p.max - p.min) || 1));

function miniKnob(x, y, r, a, id) {
  return `<g transform="translate(${x} ${y})"><circle r="${r + 1.2}" fill="#000" opacity=".5"/><circle r="${r}" fill="url(#mk${id})"/>` +
    `<circle r="${r * 0.62}" fill="url(#mc${id})"/><line y2="${-r + 0.8}" stroke="#fff" stroke-width="${Math.max(0.8, r / 5)}" stroke-linecap="round" transform="rotate(${a})"/></g>`;
}
const miniDefs = id => `<radialGradient id="mk${id}" cx="40%" cy="35%"><stop offset="0" stop-color="#4a4f56"/><stop offset="1" stop-color="#0d0f11"/></radialGradient>` +
  `<radialGradient id="mc${id}" cx="35%" cy="30%"><stop offset="0" stop-color="#f3f6f9"/><stop offset=".6" stop-color="#9aa4ae"/><stop offset="1" stop-color="#4b525a"/></radialGradient>`;

/** The ink for text printed on paint of this colour: whichever of near-black and white contrasts more with it
 * (WCAG relative luminance). The category colours are all light, so their pedals get dark lettering. */
export function inkOn(color) {
  const m = /^#?([0-9a-f]{6})$/i.exec(String(color || '').trim());
  if (!m) return '#fff';
  const lin = v => (v <= 0.03928 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4);
  const [r, g, b] = [0, 2, 4].map(i => lin(parseInt(m[1].slice(i, i + 2), 16) / 255));
  const L = 0.2126 * r + 0.7152 * g + 0.0722 * b, dark = 0.0081;   // #10161d
  return (L + 0.05) / (dark + 0.05) >= 1.05 / (L + 0.05) ? '#10161d' : '#fff';
}
// ---- The stompbox: a tall 100 x 175 box. Its knob panel is at the top, then the switches, the LED, the name plate and
// the footswitch. The board lays the working controls (live.js) over the art at the same coordinates, in units of the
// pedal's width (1 unit = 1cqw inside the block), so what is drawn here and what you turn always line up. ----
export const PEDAL_W = 100, PEDAL_H = 175;
/** The recessed knob panel [x, y, w, h], and the y of the row of small switches under it. */
export const PANEL = { x: 8, y: 11, w: 84, h: 71 }, SWITCH_Y = 87;
const MAX_KNOBS = 6, MAX_SWITCHES = 2;
/** Which parameters sit on the pedal: range knobs (up to 6), two-way switches (up to 2); the rest are "more controls". */
/** A graphic EQ (bands named by frequency, like the 9-BAND GRAPHIC EQ): drawn with vertical sliders, not knobs. */
export const isGraphicEq = eff => !!eff && /GRAPHIC EQ/i.test(eff.name || '') && (eff.params || []).length <= 10 && (eff.params || []).every(p => !p.labels);
/** Where `n` EQ sliders go on the panel (centres, pedal units); the track runs from SLIDER.top for SLIDER.h. */
export const SLIDER = { top: PANEL.y + 6, h: 50 };
export const sliderGeom = () => SLIDER;
export const switchY = () => SWITCH_Y;
/** The NAM capture pedal: model screen on top, row 1 GAIN / LEVEL / QUALITY (a toggle), row 2 BASS / MIDDLE / TREBLE. Its knob
 *  panel is taller than the others (the pedal keeps its 100 x 175 shape; the LED, name plate and footswitch stay where they are). */
export const isNam = eff => !!eff && eff.short === 'NAM';
export const NAM_PANEL = { x: PANEL.x, y: PANEL.y, w: PANEL.w, h: 88 };
/** The knobs of the cab a 48 kHz NAM may still have of its own (CAB VOL, LOW CUT, HIGH CUT): a full preset of before the
 *  separate IR block. `eff.ownCab` (live.js faceEff) says this block has one; without it they are not on the pedal. */
export const isCabKnob = (eff, i) => isNam(eff) && eff.params.length === 9 && i >= 6;
export const panelOf = eff => (isNam(eff) ? NAM_PANEL : PANEL);
export function namCells(eff) {
  const k = 28, px = 27, cx = PANEL.x + PANEL.w / 2, r1 = 32, r2 = 64, at = (c, y) => ({ x: cx + (c - 1) * px, y, k });
  // a 48 kHz NAM with a cab of its own: GAIN, LEVEL and the tone in one row, the cab picked under them, then its three knobs
  if (eff?.ownCab) return { pick: { y: 14, h: 11, margin: 4 }, knobs: [0, 1, 2, 3, 4].map(i => ({ x: cx + (i - 2) * 16, y: 29, k: 19 })).concat([-1, 0, 1].map(i => ({ x: cx + i * 24, y: 71, k: 19 }))), cab: { y: 56 } };
  // knobs in the order of pedalLayout (GAIN, LEVEL, BASS, MIDDLE, TREBLE); the toggle sits in row 1, its label level with the knobs' labels
  return { pick: { y: 15, h: 12, margin: 4 }, knobs: [at(0, r1), at(1, r1), at(0, r2), at(1, r2), at(2, r2)], toggle: { x: cx + px, y: r1 + k * 0.86 + 0.6 - 9 } };
}
export const sliderCells = n => Array.from({ length: n }, (_, j) => PANEL.x + PANEL.w * (j + 0.5) / n);
export function pedalLayout(eff) {
  if (isColor()) return colorLayout(eff, isGraphicEq(eff));
  if (isGraphicEq(eff)) return { knobs: [], toggles: [], rest: [], sliders: eff.params.map((p, i) => i) };
  const knobs = [], toggles = [], rest = [];
  (eff?.params || []).forEach((p, i) => {
    if (eff.short === 'NAM' && i === 0) return;   // the capture's model: live.js modelField, in the "more" popover or the strip
    if (isCabKnob(eff, i) && !eff.ownCab) return;
    if (!p.labels) (knobs.length < MAX_KNOBS || eff.ownCab ? knobs : rest).push(i);
    else if (p.labels.length === 2) (toggles.length < MAX_SWITCHES ? toggles : rest).push(i);
    else rest.push(i);
  });
  return { knobs, toggles, rest, sliders: [] };
}
/** Where `n` knobs go on the panel: [{x: centre, y: top of the knob box, k: box size}] in pedal units. One row up to
 *  three, two rows of two for four, two rows of three for five and six. */
export function knobCells(n) {
  const cols = n <= 3 ? Math.max(1, n) : n === 4 ? 2 : 3, rows = Math.ceil(n / cols);
  const k = cols === 1 ? 42 : cols === 2 ? (rows === 1 ? 38 : 30) : 30, pitchX = cols === 1 ? 0 : cols === 2 ? 42 : 28;
  const top = rows === 1 ? PANEL.y + (PANEL.h - (k * 0.86 + 7)) / 2 : PANEL.y + 3;
  return Array.from({ length: n }, (_, i) => {
    const r = Math.floor(i / cols), c = i % cols, m = Math.min(cols, n - r * cols);
    return { x: PANEL.x + PANEL.w / 2 + (c - (m - 1) / 2) * pitchX, y: top + r * 33, k };
  });
}
/** Where `n` small switches go under the panel (centres, pedal units). */
export const switchCells = n => (n === 1 ? [50] : [31, 69]).slice(0, n);
const screw = (x, y) => `<circle cx="${x}" cy="${y}" r="2.3" fill="#8b929a" stroke="#0007" stroke-width=".5"/><path d="M${x - 1.5} ${y + 0.6}L${x + 1.5} ${y - 0.6}" stroke="#2a2e33" stroke-width=".6"/>`;
/** The graphic EQ's panel: a 0 dB line and the +/- marks; on library cards (not bare) also the slider tracks and caps. */
function eqArt(eff, idx, bare, ink) {
  const g = sliderGeom(), xs = sliderCells(idx.length), t = g.top, h = g.h, mid = t + h / 2, x0 = PANEL.x + 2, x1 = PANEL.x + PANEL.w - 2;
  let out = `<path d="M${x0} ${mid}H${x1}" stroke="${ink}" stroke-opacity=".35" stroke-width=".5" stroke-dasharray="1.2 1.2"/>` +
    [t, t + h].map(y => `<path d="M${x0} ${y}H${x1}" stroke="${ink}" stroke-opacity=".16" stroke-width=".4"/>`).join('');
  if (!bare) out += idx.map((pi, j) => {
    const p = eff.params[pi], v = p.initial ?? 0, y = t + h * (1 - (v - p.min) / ((p.max - p.min) || 1)), x = xs[j];
    return `<rect x="${x - 0.8}" y="${t}" width="1.6" height="${h}" rx=".8" fill="#000" fill-opacity=".55"/>` +
      `<rect x="${x - 3.4}" y="${y - 1.8}" width="6.8" height="3.6" rx=".8" fill="#e9ecef" stroke="#000" stroke-opacity=".45" stroke-width=".4"/>` +
      `<text x="${x}" y="${t + h + 7}" text-anchor="middle" class="gear-font" font-size="${idx.length > 8 ? 3 : 3.6}" font-weight="700" fill="${ink}" fill-opacity=".85">${esc(eqLabel(p.name))}</text>`;
  }).join('');
  return out;
}
/** Short label under an EQ slider: the band ("1.6K") or LVL for the level. */
export const eqLabel = name => /^LEVEL$/i.test(name) ? 'LVL' : name;
/** A stompbox in its category colour. `bare` (the board): no knobs or switches are drawn, the editor puts the working
 *  ones on the panel; otherwise little knobs are drawn on it (library cards). */
export function pedalSvg(eff, color, on, { bare = false } = {}) {
  if (isColor()) return colorPedal(eff, color, on, bare, pedalLayout(eff));
  const id = ++uid, ink = inkOn(color), dark = ink === '#fff', name = String(eff.name || '').toUpperCase();
  const lay = pedalLayout(eff), cells = isNam(eff) ? namCells(eff).knobs : knobCells(lay.knobs.length), PN = panelOf(eff);
  let lines = [name], size = fitSize(name, 72, 11.5, 0.66);
  if (size < 7.6 && name.includes(' ')) {
    const w = name.split(' '); let cut = 1, best = 1e9;
    for (let i = 1; i < w.length; i++) { const d = Math.abs(w.slice(0, i).join(' ').length - w.slice(i).join(' ').length); if (d < best) { best = d; cut = i; } }
    lines = [w.slice(0, cut).join(' '), w.slice(cut).join(' ')]; size = Math.min(10, ...lines.map(l => fitSize(l, 72, 10, 0.66)));
  }
  const two = lines.length > 1, ph = two ? 24 : 18, py = two ? 111 : 114;
  const noise = bare ? `<filter id="nz${id}" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".012 .9" numOctaves="2" seed="${(eff.name || '').length + 3}"/><feColorMatrix values="0 0 0 0 ${dark ? 1 : 0}  0 0 0 0 ${dark ? 1 : 0}  0 0 0 0 ${dark ? 1 : 0}  0 0 0 .5 -.12"/></filter>` : '';
  return `<svg viewBox="0 0 ${PEDAL_W} ${PEDAL_H}" aria-hidden="true" focusable="false"><defs>${miniDefs(id)}${noise}
    <clipPath id="cp${id}"><rect x="1" y="1" width="98" height="173" rx="8"/></clipPath>
    <linearGradient id="bd${id}" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="color-mix(in srgb, ${color} 86%, #fff)"/><stop offset=".5" stop-color="${color}"/><stop offset="1" stop-color="color-mix(in srgb, ${color} 72%, #000)"/></linearGradient>
    <linearGradient id="pn${id}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#000" stop-opacity=".42"/><stop offset=".12" stop-color="#000" stop-opacity=".24"/><stop offset="1" stop-color="#000" stop-opacity=".16"/></linearGradient>
    <radialGradient id="fs${id}" cx="40%" cy="32%"><stop offset="0" stop-color="#fff"/><stop offset=".5" stop-color="#aab2bb"/><stop offset="1" stop-color="#3e444b"/></radialGradient></defs>
    <rect x="1" y="1" width="98" height="173" rx="8" style="fill:url(#bd${id})"/>
    ${bare ? `<g clip-path="url(#cp${id})"><rect x="1" y="1" width="98" height="173" filter="url(#nz${id})"/></g>` : ''}
    <rect x="1.5" y="1.5" width="97" height="172" rx="7.5" fill="none" stroke="#fff" stroke-opacity=".38" stroke-width=".8"/>
    <rect x="1" y="1" width="98" height="173" rx="8" fill="none" stroke="#000" stroke-opacity=".35" stroke-width=".6"/>
    ${[[7, 7], [93, 7], [7, 168], [93, 168]].map(([x, y]) => screw(x, y)).join('')}
    <rect x="${PN.x}" y="${PN.y}" width="${PN.w}" height="${PN.h}" rx="4" fill="url(#pn${id})" stroke="#fff" stroke-opacity=".22" stroke-width=".7"/>
    <rect x="${PN.x}" y="${PN.y}" width="${PN.w}" height="${PN.h}" rx="4" fill="none" stroke="#000" stroke-opacity=".3" stroke-width=".8"/>
    ${lay.sliders.length ? eqArt(eff, lay.sliders, bare, ink) : ''}
    ${bare ? '' : lay.knobs.map((pi, j) => { const c = cells[j], p = eff.params[pi]; return miniKnob(c.x, c.y + c.k / 2, c.k * 0.27, angle(p), id) + `<text x="${c.x}" y="${c.y + c.k * 0.86 + 5}" text-anchor="middle" class="gear-font" font-size="5.2" font-weight="600" fill="${ink}" fill-opacity=".8">${esc(p.name.slice(0, 7))}</text>`; }).join('')}
    <circle cx="50" cy="106" r="2.7" fill="${on ? '#ff3b30' : '#4a1512'}" stroke="#0006" stroke-width=".5"${on ? ' style="filter:drop-shadow(0 0 3px #ff3b30)"' : ''}/>
    <rect x="10" y="${py}" width="80" height="${ph}" rx="2.2" fill="#0d0e10" stroke="#fff" stroke-opacity=".14" stroke-width=".6"/>
    ${lines.map((l, i) => `<text x="50" y="${two ? py + 10 + i * 9.5 : py + ph / 2 + size * 0.36}" text-anchor="middle" class="gear-font" font-weight="800" font-size="${size.toFixed(1)}" letter-spacing=".2" fill="#fff">${esc(l)}</text>`).join('')}
    <rect x="37" y="140" width="26" height="26" rx="5" fill="#6d757e" stroke="#2a2e33" stroke-width=".9"/>
    <circle cx="50" cy="153" r="10.5" fill="#000" opacity=".3" transform="translate(0 1.5)"/>
    <circle cx="50" cy="153" r="10.5" style="fill:url(#fs${id})" stroke="#2a2e33" stroke-width=".9"/>
    <circle cx="50" cy="153" r="5.4" fill="none" stroke="#fff" stroke-opacity=".55" stroke-width=".8"/>
  </svg>`;
}

const emptySvg = () => isColor() ? colorEmpty() : `<svg viewBox="0 0 100 175" aria-hidden="true" focusable="false"><rect x="5" y="3" width="90" height="169" rx="8" fill="#ffffff05" style="stroke:var(--gear-empty)" stroke-width="1.6" stroke-dasharray="6 5"/><text x="50" y="98" text-anchor="middle" class="gear-font" font-size="30" style="fill:var(--gear-empty)">+</text></svg>`;

// ---- the skin is read at call time, so a switch shows on the next redraw ----
if (typeof document !== 'undefined') {   // tell the editor to redraw when the skin <select> changes
  document.addEventListener('change', e => { if (e.target && e.target.id === 'skin') document.dispatchEvent(new CustomEvent('skinchange', { detail: document.documentElement.dataset.skin })); });
}
const fitSize = (text, width, max, k = 0.58) => Math.min(max, width / Math.max(1, text.length * k));

const KEEP_UP = new Set(['BBD', 'NAM', 'IR', 'EQ', 'OD', 'DI', 'US', 'FCM', 'LFO', 'DS']);
/** Color skins: the catalog's ALL CAPS names in Title Case (short acronyms and model numbers stay as they are). */
export function niceName(name) {
  if (!name || !isColor()) return name;
  return String(name).replace(/[A-Za-z0-9&+.']+/g, w => KEEP_UP.has(w) || /\d/.test(w) || w !== w.toUpperCase() ? w : w[0] + w.slice(1).toLowerCase());
}
export const gearShape = (kind, size) => (isColor() ? colorShape(kind === 'empty' ? (isPoster() ? 'S' : 'XS') : size) : PEDAL_SHAPE);

/** The drawing of one block: a stompbox in every skin, the amp, the NAM capture and the cabinet too. */
export function gearSvg(type, eff, color, on, opts) {
  return eff ? pedalSvg(eff, color, on, opts) : emptySvg();
}

/** A big panel knob: tick scale, knurled skirt, cap and pointer (rotate .knob-pointer to show the value). */
export function knobSvg() {
  const id = ++uid, ticks = Array.from({ length: 11 }, (_, i) => {
    const a = (-135 + 27 * i) * Math.PI / 180, s = Math.sin(a), c = Math.cos(a);
    return `M${(60 + 50 * s).toFixed(1)} ${(60 - 50 * c).toFixed(1)}L${(60 + 57 * s).toFixed(1)} ${(60 - 57 * c).toFixed(1)}`;
  }).join('');
  return `<svg class="knob-svg" viewBox="0 0 120 120" aria-hidden="true" focusable="false"><defs>
    <radialGradient id="cap${id}" cx="38%" cy="32%"><stop offset="0" style="stop-color:var(--knob-cap1)"/><stop offset=".55" style="stop-color:var(--knob-cap2)"/><stop offset="1" style="stop-color:var(--knob-cap3)"/></radialGradient></defs>
    <path d="${ticks}" style="stroke:var(--knob-tick)" stroke-width="2.4" stroke-linecap="round"/>
    <circle cx="60" cy="63" r="41" fill="#000" opacity=".45"/>
    <circle cx="60" cy="60" r="40" style="fill:var(--knob-skirt)"/>
    <circle cx="60" cy="60" r="37" fill="none" stroke="#ffffff22" stroke-width="3" stroke-dasharray="1.2 2.2"/>
    <circle cx="60" cy="60" r="29" style="fill:url(#cap${id})"/>
    <circle cx="60" cy="60" r="29" fill="none" stroke="#0006" stroke-width="1"/>
    <g class="knob-pointer"><line x1="60" y1="60" x2="60" y2="22" style="stroke:var(--knob-pointer)" stroke-width="4.5" stroke-linecap="round"/></g>
  </svg>`;
}

/** A bat-lever toggle for a two-way choice; `up` = the second choice. */
export const toggleSvg = up => `<svg viewBox="0 0 40 70" aria-hidden="true" focusable="false"><rect x="4" y="18" width="32" height="34" rx="4" fill="#0b0b0c" stroke="#ffffff22"/><circle cx="20" cy="35" r="8" fill="#9aa3ad"/><rect class="lever" x="16" y="${up ? 6 : 35}" width="8" height="30" rx="4" style="fill:var(--knob-lever)" stroke="#0008"/></svg>`;
