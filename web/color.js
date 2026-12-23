// "Skin · Color" and "Skin · Color Dark" (<html data-skin="color" data-gear="color">, data-palette="dark" for the dark
// one): painted pedals made from the user's renders (web/gear/color, made by the kit's tools/make_color_pedals.py): the
// enclosure in the category's colour, always the same knob, white labels, a small red LED, a pictogram in the middle
// (color_icons.js) and the name at the bottom left. live.js lays the working controls over them (colorKit, cabKit).
// Units are millimetres: an enclosure is 48, 66 or 99 mm wide and 117.5 mm tall.
import { ICONS } from './color_icons.js?v=1.18.19';

const V = '1.18.19', dark = () => typeof document !== 'undefined' && document.documentElement?.dataset?.palette === 'dark';   // Skin · Color Dark
// IMGV: the pictures' own version (bump it when an enclosure or knob is repainted, so a browser that cached the old ones fetches them again)
const IMGV = `${V}-2`, pic = n => `gear/color/${n}.webp?v=${IMGV}`, boxPic = n => `gear/color/${dark() ? 'dark/' : ''}${n}.webp?v=${IMGV}`;
/** The pedals of the Color skins (data-gear="color"). */
export const isColor = () => typeof document !== 'undefined' && document.documentElement?.dataset?.gear === 'color';
// widths: S one knob, N most effects, W many controls, XS a free place
export const CSIZES = { S: 48, N: 66, W: 99, XS: 34 }, CTOP = 0.6, CBODY = 117.5, CTALL = CTOP + CBODY + 1.2;
export const colorShape = size => [(CSIZES[size] || CSIZES.N) / CTALL, 1];
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const img = (src, x, y, w, h, more = '') => `<image href="${src}" x="${x.toFixed(2)}" y="${y.toFixed(2)}" width="${w.toFixed(2)}" height="${h.toFixed(2)}"${more}/>`;
const KEEP = new Set(['BBD', 'NAM', 'IR', 'EQ', 'OD', 'US', 'FCM', 'DB', 'MS', 'HZ']);
/** A knob's name as printed: "E.Level", "Low Cut", "Treble". */
export const knobLabel = p => String(p.name).toLowerCase().replace(/(^|[\s.-])([a-z])/g, (m, a, b) => a + b.toUpperCase()).replace(/\b(\w+)\b/g, w => (KEEP.has(w.toUpperCase()) ? w.toUpperCase() : w)).slice(0, 10);

// ---- what goes where ----------------------------------------------------------------------------------------------
// The control a tap tempo sets (firmware slot_editor.h tap_param): a delay's first ms control, a modulation's first Hz control,
// not the ring modulator's pitch; REVERSE's TIME. Every pedal with one shows it on a screen.
const displayParam = eff => {
  if (eff?.short === 'REVERSE') return 0;
  if (!eff || (eff.category !== 2 && eff.category !== 4) || eff.short === 'RING') return -1;
  const unit = eff.category === 2 ? /^MS/i : /^HZ/i;
  return (eff.params || []).findIndex(p => !p.labels && unit.test(p.unit || ''));
};
/** A choice of short names (the vowels A E I O U): a knob with its names printed around it instead of the dots. */
export const stepped = p => !!p?.labels && p.labels.length > 2 && (p.labels.every(l => String(l).length <= 2) || p.labels.length > 5);   // over five choices (CLEARCOAT's 17 rooms): a stepped knob, a lever cannot list them
const onOff = p => /^off$/i.test(p.labels[0]) && /^on$/i.test(p.labels[1]);
/** A long list of named choices (CLEARCOAT's 17 rooms): picked on a screen at the top of the pedal, like the cabinet's IR. */
const screenPick = eff => (eff?.params || []).findIndex(p => p.labels?.length > 8 && !p.labels.every(l => String(l).length <= 2));
export function colorLayout(eff, graphicEq) {
  const params = eff?.params || [];
  if (graphicEq) return { knobs: [], toggles: [], rest: [], sliders: params.map((p, i) => i), size: 'W', display: -1 };
  if (eff?.short === 'IR') return { knobs: [0, 1, 2], toggles: [], rest: [], sliders: [], size: 'N', display: -1 };
  const knobs = [], toggles = [], rest = [], selectors = [], display = displayParam(eff), pick = display < 0 && eff?.short !== 'NAM' ? screenPick(eff) : -1;
  // a pedal with a screen has room for three switches in a row (the delay: HOLD, TAIL, FOOT)
  const maxSw = display >= 0 ? 3 : 2;
  params.forEach((p, i) => {
    if (eff.short === 'NAM' && i === 0) return;   // the model: live.js modelField, in the "more" popover
    if (i === pick) return;   // on the screen (live.js colorKit)
    if (eff.short === 'NAM' && params.length === 9 && i >= 6 && !eff.ownCab) return;   // gear.js isCabKnob
    // a choice that is not a two-way switch (or a third two-way one) is a lever on the pedal (LEVER), up to three of them
    (!p.labels || stepped(p) ? (knobs.length < 8 ? knobs : rest) : p.labels.length === 2 && toggles.length < maxSw ? toggles : selectors.length < 3 ? selectors : rest).push(i);
  });
  // three switches: those that print only their name (OFF / ON) first, the one with its two positions printed at the right
  if (toggles.length === 3) toggles.sort((a, b) => onOff(params[a]) === onOff(params[b]) ? a - b : onOff(params[a]) ? -1 : 1);
  const namCab = !!eff?.ownCab;   // a 48 kHz NAM with a cab of its own (live.js faceEff): five knobs, the cab on a second screen and its three knobs
  const choices = selectors.map(i => ({ name: leverName(params[i]), labels: params[i].labels }));
  // the NAM capture: its model is picked on a wide screen at the top of the pedal (live.js colorKit), not in the popover
  // five or six knobs and no screen (CALIEQ, MEGA, TAPESAT): the narrow box, the knobs in the delays' grid
  // (three over three, as on TAPE) at the top of the pedal, where the screen would be; up to two switches under them
  // (SHIMMER, with TAIL, QUALITY and CLOUD, is wide instead: two switches and the CLOUD lever)
  const stack = display < 0 && eff?.short !== 'NAM' && eff?.category !== 7 && (knobs.length === 5 || knobs.length === 6) && toggles.length <= 2 && !choices.length;
  return { knobs, toggles, rest, selectors, choices, sliders: [], size: namCab ? 'W' : display >= 0 || pick >= 0 ? (choices.length > 1 || knobs.length > 6 ? 'W' : 'N') : stack ? 'N' : knobs.length > 4 ? 'W' : knobs.length === 1 && toggles.length <= 1 ? 'S' : 'N', display, pick, model: eff?.short === 'NAM', namCab, stack };
}
/** A lever (a multi-way choice on the pedal): the toggle's photo turned towards the choice, the choices listed beside it.
 *  mm: name / option text sizes, the bat's width, its pivot and the options' x from the block's left, the name's height. */
/** A lever's printed name: FOOT is what the footswitch does. */
export const leverName = p => (p.name === 'FOOT' ? 'Footswitch' : knobLabel(p));
export const LEVER = { name: 2.9, opt: 2.25, bat: 7.6, piv: 3.8, ox: 9, top: 4.6 };
const leverGap = n => (n === 2 ? 6 : n === 3 ? 4.2 : 3.2);
const textW = (s, size) => String(s).length * size * .64;
/** The levers' places on the left of the pedal (mm): left to right, a new row when the next one would reach the pictogram.
 *  `col`: a wide pedal with a screen and several levers has them in a column down its left side, from the screen's top. */
function leverSpots(lay, W, T, d, low, col) {
  const C = lay.choices || [];
  if (!C.length) return [];
  const S = lay.size === 'S', x0 = 4.6, maxX = col ? 0 : S ? W - 4 : W / 2 - 8.5;
  let x = x0, y = col ? T + SCREEN.y : S ? T + 36 : d ? T + (low ? 64.5 : lay.toggles.length === 1 ? 42 : 58.5) : lay.size === 'W' ? 60.5 : T + 56.5, rowH = 0;
  return C.map(c => {
    const n = c.labels.length, g = leverGap(n), w = Math.max(textW(c.name, LEVER.name), LEVER.ox + Math.max(...c.labels.map(l => textW(l, LEVER.opt)))), h = LEVER.top + (n - 1) * g + 2.4;
    if (x > x0 && x + w > maxX) { x = x0; y += rowH + (col ? 6 : 2.5); rowH = 0; }
    const top = y + LEVER.top + 1.2, piv = { x: x + LEVER.piv, y: top + (n - 1) * g / 2 };
    const opts = c.labels.map((l, i) => ({ x: x + LEVER.ox, y: top + i * g, a: Math.atan2(LEVER.ox - LEVER.piv, -(i * g - (n - 1) * g / 2)) * 180 / Math.PI }));
    const spot = { x, y, w, h, name: { x, y: y + LEVER.name * .8 }, piv, opts };
    x += w + 3; rowH = Math.max(rowH, h);
    return spot;
  });
}
/** Knob boxes are 1.044 times the skirt (the picture's margin). `up`: the label above the knob, else below it. */
const KB = 1.044, RING = 0.72, DOT_RING = 0.63, KS = 0.81, DS = 0.9;   // KS: the knob drawn 81 % of its room, DS: its ring of dots 90 %, on the same centre (color-kit.css .knob scale = KS)
// RING: the room a knob takes in the layout; DOT_RING: where its ring of dots is drawn, close to the skirt
/** The wide pedals (99 mm) have no LED between the rows: two rows of knobs over the whole upper area (names 5.5 to 55.5 mm), as big
 * as the width of the row and the height allow (the ring of dots, radius 0.72 of the skirt, of one knob never reaches the next). */
export function wideKnobs(n, W) {
  // the rows are a whole ring of dots plus `vgap` apart, so the dots of one row never touch the other's
  const per = Math.ceil(n / 2), top = 5.5, area = 52.5, name = 3.9, gap = 1.8, vgap = 3.5;
  const R = Math.min((area - vgap - 2 * name) / 4, (W - 9 - 1.8 * (per - 1)) / (1.976 * (per - 1) + 2));   // the ring's radius
  const pr = (W - 9 - 2 * R) / (per - 1), p = Math.min(pr, 36), dy = 2 * R + vgap;
  const y1 = top + (area - (dy + 2 * R + 2 * name)) / 2 + name + R, d = R / RING;
  return Array.from({ length: n }, (_, i) => {
    const r = i < per ? 0 : 1, c = r ? i - per : i, m = r ? n - per : per;
    return { x: W / 2 + (c - (m - 1) / 2) * p, y: y1 + r * dy, k: d * KB, up: !r };
  });
}
// The NAM capture: its two knob rows (mm under the controls' top) and how far above the top row the switch sits, so the
// switch's name (5.4 mm over a 10 mm switch) is on the line of the knob names (0.69 of a 13.6 mm knob plus 4.7 mm over its centre).
// Every pedal with a screen (delays, the NAM capture, the cabinet) shares one face: the screen 3.4 mm under the controls'
// top and 9.4 mm tall, then 13 mm knobs in rows whose names (all above the knobs) sit on one line 2.5 mm under the screen.
// The wide screens keep mm clear of each side: x on the NAM capture (99 mm), cab on the cabinet (66 mm). The second knob row has its names under the knobs.
export const SCREEN = { x: 14, cab: 9, y: 3.4, h: 9.4 };
const NAM_CAB = 38;   // the second screen's top, between the knob rows (centres NAM_CAB_ROW, knobs 10.5 mm)
const NAM_CAB_ROW = [27.6, 61.6];
const NAM_ROW = [29.5, 48], NAM_SW = 13 * KB * .69 + 4.7 - 10.4;
export function colorFace(lay) {
  // the controls start 4 mm lower than the edge allows, so the names above the top knobs keep a margin
  const W = CSIZES[lay.size], n = lay.knobs.length, d = lay.display >= 0 || !!lay.model || lay.pick >= 0, T = CTOP + 4, at = (x, y, k, up) => ({ x, y: T + y, k: k * KB, up });
  let knobs;
  const st = !!lay.stack, up = st ? SCREEN.y + SCREEN.h : 0;   // the stacked grid: the delays' rows, raised by the screen's room
  const low = (d && n > 3) || st;   // a display and two rows of knobs: the LED and the switches go lower
  // the levers on the left, beside the pictogram (the small pedal: under its knob, the LED moves to the right); a wide
  // pedal with a screen keeps its left side for a column of levers, its screen and knobs share the rest (L..W)
  const col = lay.size === 'W' && d && !lay.model && (lay.choices?.length || 0) > 1, levers = leverSpots(lay, W, T, d, low, col), sLed = lay.size === 'S' && levers.length;
  const L = col ? Math.max(...levers.map(v => v.x + v.w)) + 3 : 0, cx = (L + W) / 2;
  const xs = m => (m === 1 ? [.5] : m === 2 ? [.3, .7] : m === 3 ? [.2, .5, .8] : [.14, .38, .62, .86]).map(f => L + f * (W - L));
  if (lay.namCab) knobs = [.12, .31, .5, .69, .88].map(f => at(f * W, NAM_CAB_ROW[0], 10.5, true)).concat([.25, .5, .75].map(f => at(f * W, NAM_CAB_ROW[1], 10.5, true)));
  else if (lay.model) {   // under the screen, three columns: the top row ends with the switch(es), every name above its knob
    const top = Math.max(0, 3 - lay.toggles.length), c3 = xs(3);
    if (!lay.toggles.length && n === 5) knobs = [...xs(2).map(x => at(x, NAM_ROW[0], 13, true)), ...c3.map(x => at(x, NAM_ROW[1], 13, false))];   // 48 kHz: no QUALITY; GAIN and LEVEL over the tone
    else knobs = lay.knobs.map((_, i) => (i < top ? at(c3[i], NAM_ROW[0], 13, true) : at(c3[(i - top) % 3], NAM_ROW[1], 13, false)));
  }
  else if (d && n <= 3) knobs = xs(n).map(x => at(x, NAM_ROW[0], 13, true));
  else if (d || st) { const a = Math.ceil(n / 2); knobs = [...xs(a).map(x => at(x, NAM_ROW[0] - up, 13, true)), ...xs(n - a).map(x => at(x, NAM_ROW[1] - up, 13, false))]; }
  else if (n === 1) knobs = [at(W / 2, 22, 18, true)];
  else if (n === 2) knobs = [at(W * .28, 22, 16, true), at(W * .72, 22, 16, true)];
  else if (n === 3) knobs = [at(W * .25, 35, 15, false), at(W / 2, 16, 15, true), at(W * .75, 35, 15, false)];
  else if (n === 4) knobs = [at(W * .28, 15, 14, true), at(W * .72, 15, 14, true), at(W * .28, 37.5, 14, false), at(W * .72, 37.5, 14, false)];
  else if (lay.size === 'W') knobs = wideKnobs(n, W);
  else { const per = Math.ceil(n / 2), k = per > 3 ? 12.5 : 14; knobs = Array.from({ length: n }, (_, i) => { const r = i < per ? 0 : 1, c = r ? i - per : i, m = r ? n - per : per; return at(W * (r ? .14 + .72 * (c + .5) / m : .14 + .72 * (c + .5) / m), r ? 37.5 : 15, k, !r); }); }
  // switches: between the lower knobs (three knobs, one switch), else beside the LED or under it, clear of the knob names
  const t = lay.toggles.length, row = (xs, y) => xs.slice(0, t).map(x => ({ x, y: T + y }));
  const sw = lay.model ? xs(3).slice(3 - t).map(x => ({ x, y: T + NAM_ROW[0] - NAM_SW })) : d || st ? row(t === 3 ? (low ? [W * .12, W * .28, W * .8] : [W * .2, W * .5, W * .8]) : [W * .2, W * .8], low ? 73 : 51.5) : n === 3 && t === 1 ? row([W / 2], 36) : n >= 3 ? row(t === 1 ? [W * .8] : [W * .2, W * .8], lay.size === 'W' ? 64 : 62) : row(t === 1 ? [lay.size === 'S' ? W * .25 : W * .8] : [W * .2, W * .8], 51.5);
  // three switches under two rows of knobs (FOXY with INSTR): two left of the pictogram, the third right of it
  // a screen, one switch and levers: the switch goes right, the levers have the left side
  if (t === 1 && d && !lay.model && !low && levers.length) sw[0] = { x: W * .8, y: sw[0].y };
  // one switch under two rows of knobs: on the left, on the pictogram's line (the levers' side)
  if (t === 1 && !d && !st && !lay.model && n > 3 && !lay.choices?.length) sw[0] = { x: W * .25, y: CTOP + 71 };
  // two switches and a lever, no screen (FREEZE: HOLD, STACK and the Footswitch lever): the lever has the left side, both
  // switches go right of the pictogram, side by side on its line, clear of the knob names
  if (t === 2 && !d && !st && !lay.model && levers.length) { const r = W / 2 + 7.5 + 1, g = (W - 2 - r) / 2; sw.forEach((s, i) => { s.x = r + g * (i + .5); s.y = CTOP + 73; }); }
  // a knob in the middle of the lower row takes the LED's place: the LED goes lower; every pictogram sits on one line (71 mm), over the footswitch
  const wideOn = lay.size === 'W' && !d, mid = !wideOn && !low && knobs.some(k => Math.abs(k.x - W / 2) < 8 && !k.up);
  return { W, swH: 10, knobs, cab: lay.namCab ? { x: SCREEN.x, y: T + NAM_CAB, w: W - 2 * SCREEN.x, h: SCREEN.h } : null, switches: sw, levers, slider: lay.sliders.length ? (wideOn ? { top: 10.5, h: 42, w: 8 } : { top: T + 9, h: 34, w: 6.4 }) : null, display: d ? (lay.model ? { x: SCREEN.x, y: T + SCREEN.y, w: W - 2 * SCREEN.x, h: SCREEN.h } : lay.pick >= 0 ? { x: SCREEN.cab, y: T + SCREEN.y, w: W - 2 * SCREEN.cab, h: SCREEN.h } : { x: cx - 13, y: T + SCREEN.y, w: 26, h: SCREEN.h }) : null,
    // the LED: between the knobs when there is room, else beside the footswitch (wide pedals, and pedals full of knobs);
    // under a screen with two rows of knobs the pictogram sits a little lower
    led: lay.namCab || wideOn || low || mid || t === 3 ? { x: W / 2 + 14, y: CTOP + 90.6 } : sLed ? { x: W - 9, y: T + 51.5 } : { x: W / 2 + 0.2, y: T + 51.5 }, icon: { x: W / 2, y: CTOP + (low ? 74 : 71), k: 15 }, feet: [{ x: wideOn ? W / 2 : W / 2 + 0.2, y: CTOP + 90.6, k: 17 }], title: { x: 4.6, y: CTOP + 109.2, w: lay.size === 'S' ? W - 12 : W / 2 - 13, full: W - 12 } };
}
/** The cabinet's controls (live.js cabKit), in 1/100 of its width: three knobs and the IR selector. */
const CK = 13 * KB / 66 * 100, CKY = (CTOP + 4 + 29.5 - 13 * KB / 2) / 66 * 100;   // the knob row of every pedal with a screen
export const COLOR_CAB = [{ x: 20, y: CKY, k: CK }, { x: 50, y: CKY, k: CK }, { x: 80, y: CKY, k: CK }], COLOR_PICK = { x: 50, y: (CTOP + 4 + 3.4) / 66 * 100 };   // the screen on top, the knobs under it
// The light of the cap: it turns about the middle of its round part, which sits above the knob's centre (the picture's
// perspective): in the knob box at (48.65 %, 33.65 %), and its picture is a knob box centred there.
const CAP = { x: .4865, y: .3365 };
/** The working knob: its shadow, the still skirt and the turning cap (.knob-sprite, turned by css). */
export const colorKnobHtml = () => `<img class="knob-cast" src="${pic('knob-shadow')}" alt="" draggable="false"><img class="knob-still" src="${pic('knob-base')}" alt="" draggable="false"><img class="knob-sprite" src="${pic('knob-turn')}" alt="" draggable="false">`;

// ---- the pedal ----------------------------------------------------------------------------------------------------
// The paint of each category ("Nordic Studio": OVERDRIVE ochre, DISTORTION muted orange, DELAY eucalyptus, REVERB slate violet,
// MODULATION bright coral, DYNAMICS steel blue, UTILITY titanium, AMP obsidian, PITCH moss; tools/make_color_pedals.py PAINT)
// and the ink printed on it: dark charcoal on the light ochre, white on the others.
export const PAINT_LIGHT = ['#D9A74A', '#C47445', '#4E8076', '#6B6E9C', '#E76B55', '#4A6B82', '#8C969E', '#2C3034', '#8A9A5B'];
// "Dark Mode Pedalboard" (Skin · Color Dark, tools/make_color_pedals.py PAINT_DARK): the same hue as PAINT_LIGHT for every
// category, a pedal keeps its identity between the skins, only value and saturation change (the amp stays obsidian, a shade
// deeper; the utility titanium stays light enough to stand off the floor). Ink as in the light skin.
export const PAINT_DARK = ['#D29A35', '#A8463D', '#2F8778', '#6063AA', '#C9644F', '#3F6F96', '#7C8893', '#1B1D21', '#86983A'];
export const paint = () => (dark() ? PAINT_DARK : PAINT_LIGHT);
export const PAINT = PAINT_LIGHT;
export const inkOf = () => '#fff';   // white ink on every paint (the ochre had dark charcoal until 2026-12-05: cat 0 -> dark() ? '#181A1F' : '#1E2224')
let INK = '#fff';   // the ink of the pedal being drawn (colorPedal sets it)
const text = (x, y, size, s, anchor = 'middle', weight = 700) => `<text x="${x.toFixed(2)}" y="${y.toFixed(2)}" text-anchor="${anchor}" class="gear-font" font-size="${size}" font-weight="${weight}" fill="${INK}">${esc(s)}</text>`;
function title(name, T) {
  const words = String(name).toLowerCase().split(/\s+/), lines = []; let line = '';
  for (const w of words) { if (line && (line + ' ' + w).length > 10) { lines.push(line); line = w; } else line = line ? line + ' ' + w : w; }
  if (line) lines.push(line);
  // one size for every pedal: the last two lines sit under the footswitch and may use the whole width (T.full), a line
  // above them sits beside the footswitch (T.w); the size only shrinks for a word that does not fit
  let L = lines.slice(-3);
  const size = ls => Math.min(5.2, ...ls.map((l, i) => (i < ls.length - 2 ? T.w : T.full) / (l.length * 0.58)));
  if (size(L) < 5.2) {   // a top line too long to sit beside the footswitch: two longer lines under it instead
    const two = []; let cur = '';
    for (const w of words) { if (cur && (cur + ' ' + w).length * 0.58 * 5.2 > T.full) { two.push(cur); cur = w; } else cur = cur ? cur + ' ' + w : w; }
    if (cur) two.push(cur);
    if (two.length <= 2 && size(two) >= size(L)) L = two;
  }
  const fs = size(L);
  const lh = fs * 1.02;
  return L.map((l, i, a) => text(T.x, T.y - (a.length - 1 - i) * lh, fs.toFixed(2), l, 'start', 800)).join('');
}
/** The ring of 11 dots around a knob: [x, y] points. */
export const ringDots = c => Array.from({ length: 11 }, (_, i) => { const a = (-135 + 27 * i) * Math.PI / 180, r = c.k * DS / KB * DOT_RING; return [c.x + r * Math.sin(a), c.y - r * Math.cos(a)]; });
/** The bat of a lever: the toggle's photo, its nut on the pivot (the nut's centre is at 50 % / 62 % of the picture). */
export const LEVER_NUT = { x: .5, y: .62, h: 240 / 216 };
const leverArt = (L, v, labels) => {
  const b = LEVER.bat, h = b * LEVER_NUT.h, o = L.opts[v] || L.opts[0], P = L.piv;
  return img(pic('toggle'), P.x - b * LEVER_NUT.x, P.y - h * LEVER_NUT.y, b, h, ` transform="rotate(${o.a.toFixed(1)} ${P.x.toFixed(2)} ${P.y.toFixed(2)})"`) +
    labels.map((l, i) => `<text x="${L.opts[i].x.toFixed(2)}" y="${(L.opts[i].y + LEVER.opt * .36).toFixed(2)}" class="gear-font" font-size="${LEVER.opt}" font-weight="${i === v ? 800 : 500}" fill="${INK}" fill-opacity="${i === v ? 1 : .6}">${esc(l)}</text>`).join('');
};
/** A stepped knob's names around it, where its dots would be: the first at the knob's lowest stop, the last at its highest. */
const stepNames = (c, labels) => labels.map((l, i) => { const a = (-135 + 270 * i / (labels.length - 1)) * Math.PI / 180, r = c.k * DS / KB * DOT_RING + .5;
  return `<text x="${(c.x + r * Math.sin(a)).toFixed(2)}" y="${(c.y - r * Math.cos(a) + .75).toFixed(2)}" text-anchor="middle" class="gear-font" font-size="2.1" font-weight="800" fill="${INK}">${esc(l)}</text>`; }).join('');
const dots = c => ringDots(c).map(([x, y]) => `<circle cx="${x.toFixed(2)}" cy="${y.toFixed(2)}" r=".65" fill="${INK}" fill-opacity=".92"/>`).join('');
/** The EQ sliders, cut from a photo (tools/make_eq_slider.py): the cap and the slot, in mm. The slot runs half a cap past
 *  the cap's travel at each end; its rounded ends are kept and its middle stretched. `label`: the band's name under the slot. */
export const EQ = { cap: { w: 4.97, h: 12.2 }, slot: { w: 3.39, past: 4 }, label: 8.6 };
function eqSlots(xs, S) {
  const src = pic('eq-slot'), PW = 90, PH = 804, cap = 40, w = EQ.slot.w, e = cap * w / PW, y0 = S.top - EQ.slot.past, h = S.h + 2 * EQ.slot.past;
  const part = (x, y, ph, vy, vh) => `<svg x="${(x - w / 2).toFixed(2)}" y="${y.toFixed(2)}" width="${w}" height="${ph.toFixed(2)}" viewBox="0 ${vy} ${PW} ${vh}" preserveAspectRatio="none"><image href="${src}" width="${PW}" height="${PH}"/></svg>`;
  const slot = x => part(x, y0, e, 0, cap) + part(x, y0 + e, h - 2 * e, cap, PH - 2 * cap) + part(x, y0 + h - e, e, PH - cap, cap);
  // the printed scale between the slots: nine dashes over the cap's travel, in the ink of the pedal
  const ticks = xs.slice(1).map((x, j) => { const mx = (x + xs[j]) / 2, d = (x - xs[j]) * .22;
    return Array.from({ length: 9 }, (_, i) => { const y = (S.top + S.h * i / 8).toFixed(2); return `<line x1="${(mx - d).toFixed(2)}" x2="${(mx + d).toFixed(2)}" y1="${y}" y2="${y}"/>`; }).join(''); }).join('');
  return `<g stroke="${INK}" stroke-opacity=".75" stroke-width=".34" stroke-linecap="round">${ticks}</g>` + xs.map(slot).join('');
}
/** The delay display's picture (375 x 135 px) made wider: its rounded ends kept, its middle stretched. D in mm. */
function wideDisplay(D) {
  const src = pic('display'), PW = 375, PH = 135, cap = 46, e = cap * D.h / PH, mid = D.w - 2 * e;
  const part = (x, w, vx, vw) => `<svg x="${x.toFixed(2)}" y="${D.y.toFixed(2)}" width="${w.toFixed(2)}" height="${D.h}" viewBox="${vx} 0 ${vw} ${PH}" preserveAspectRatio="none"><image href="${src}" width="${PW}" height="${PH}"/></svg>`;
  return part(D.x, e, 0, cap) + part(D.x + e, mid, cap, PW - 2 * cap) + part(D.x + e + mid, e, PW - cap, cap);
}
/** The same picture for a screen of any size (mm): its frame stays at the delays' scale, its sides and its glass are stretched. */
function tallDisplay(D) {
  const src = pic('display'), PW = 375, PH = 135, c = 46, v = 40, k = SCREEN.h / PH, x = [D.x, D.x + c * k, D.x + D.w - c * k, D.x + D.w], y = [D.y, D.y + v * k, D.y + D.h - v * k, D.y + D.h], X = [0, c, PW - c, PW], Y = [0, v, PH - v, PH];
  const o = .04;   // the pieces overlap a hair, so no seam shows between them
  // the sizes are in the style too: the library's card sizes every svg in it (rig.css .fx-mini svg)
  return [0, 1, 2].flatMap(j => [0, 1, 2].map(i => [(x[i + 1] - x[i] + (i < 2 ? o : 0)).toFixed(2), (y[j + 1] - y[j] + (j < 2 ? o : 0)).toFixed(2), i, j])).map(([w, h, i, j]) => `<svg x="${x[i].toFixed(2)}" y="${y[j].toFixed(2)}" width="${w}" height="${h}" viewBox="${X[i]} ${Y[j]} ${X[i + 1] - X[i]} ${Y[j + 1] - Y[j]}" preserveAspectRatio="none" style="overflow:hidden;width:${w}px;height:${h}px;max-width:none;filter:none"><image href="${src}" width="${PW}" height="${PH}"/></svg>`).join('');
}
export function colorPedal(eff, color, on, bare, lay) {
  const F = colorFace(lay), W = F.W, cat = Math.max(0, Math.min(8, eff.category | 0)); INK = inkOf(cat); const wide = lay.size === 'W', T = CTOP;
  const S = lay.size === 'S', box = wide ? ['boxw', 115.22] : S ? ['boxs', 64.22] : ['box', 82.27];   // the pictures: 9.53 px per mm, the body 8.08 mm in
  // the enclosure without its side jacks: the picture is clipped to the body (0..W mm), the jacks stick out past it
  const by = T - 0.94;
  let art = `<svg x="0" y="${by.toFixed(2)}" width="${W}" height="119.2" viewBox="0 ${by.toFixed(2)} ${W} 119.2" style="overflow:hidden">${img(boxPic(`${box[0]}-${cat}`), -8.08, by, box[1], 119.2, eff.shade ? ` style="filter:brightness(${eff.shade})"` : '')}</svg>`;
  const xs = F.slider ? sliderXs(lay.sliders.length, W) : [];
  if (F.slider) art += eqSlots(xs, F.slider);
  const K = eff.short === 'IR' ? COLOR_CAB.map(c => ({ x: c.x * W / 100, y: c.y * W / 100 + c.k * W / 200, k: c.k * W / 100, up: true })) : F.knobs;
  art += K.map((c, j) => { const p = eff.short === 'IR' ? null : eff.params[lay.knobs[j]]; return stepped(p) && p.labels.every(l => String(l).length <= 2) ? stepNames(c, p.labels) : dots(c); }).join('');
  // the cabinet: its IR selector (live.js cabKit, COLOR_PICK: the top at 52 % of the width, 13 % tall) sits on the black screen
  const cabScreen = { x: SCREEN.cab, y: CTOP + 4 + SCREEN.y, w: W - 2 * SCREEN.cab, h: SCREEN.h };   // the cabinet's IR screen (live.js cabKit lays the list over it)
  if (eff.short === 'IR') art += wideDisplay(cabScreen) + (bare ? '' : `<svg x="${cabScreen.x}" y="${cabScreen.y}" width="${cabScreen.w}" height="${cabScreen.h}">${modelSvg(0, 'Built in', cabScreen.w, cabScreen.h)}</svg>`);
  if (lay.screen) art += tallDisplay(lay.screen);   // the tuner pedal's own screen (tuner_view.js draws on it)
  if (F.display) art += lay.model || lay.pick >= 0 ? wideDisplay(F.display) : img(pic('display'), F.display.x, F.display.y, F.display.w, F.display.h);
  if (F.cab) art += wideDisplay(F.cab) + (bare ? '' : `<svg x="${F.cab.x}" y="${F.cab.y}" width="${F.cab.w}" height="${F.cab.h}">${modelSvg(0, 'Built-in cab', F.cab.w, F.cab.h)}</svg>`);
  if (!bare) {
    art += K.map((c, j) => {
      const p = eff.params[lay.knobs[j]], a = -135 + 270 * ((p.initial - p.min) / ((p.max - p.min) || 1)), k = c.k * KS, x = c.x - k / 2, y = c.y - k / 2, px = x + CAP.x * k, py = y + CAP.y * k;
      return img(pic('knob-shadow'), c.x - k, c.y - k, 2 * k, 2 * k) + img(pic('knob-base'), x, y, k, k) + img(pic('knob-turn'), px - k / 2, py - k / 2, k, k, ` transform="rotate(${a.toFixed(1)} ${px.toFixed(2)} ${py.toFixed(2)})"`) +
        text(c.x, c.up ? c.y - c.k / KB * RING - 1.5 : c.y + c.k / KB * RING + 3.9, 3.3, knobLabel(p));
    }).join('');
    art += F.levers.map((L, j) => {
      const p = eff.params[lay.selectors[j]], v = Math.round(p.initial - p.min);
      return text(L.name.x, L.name.y, LEVER.name, leverName(p), 'start') + leverArt(L, v, p.labels);
    }).join('');
    art += F.switches.map((c, j) => { const [a, b] = switchText(eff.params[lay.toggles[j]]); return img(pic('toggle'), c.x - 4.5, c.y - 5, 9, 10) + text(c.x, c.y - 6.2, 2.9, a) + text(c.x, c.y + 8.8, 2.9, b); }).join('');
    if (F.slider) art += lay.sliders.map((pi, j) => {
      const p = eff.params[pi], x = xs[j], y = F.slider.top + F.slider.h * (1 - (p.initial - p.min) / ((p.max - p.min) || 1));
      return img(pic('eq-cap'), x - EQ.cap.w / 2, y - EQ.cap.h / 2, EQ.cap.w, EQ.cap.h) + text(x, F.slider.top + F.slider.h + EQ.label, 2.9, knobLabel(p));
    }).join('');
    if (F.display && lay.model) art += `<svg x="${F.display.x}" y="${F.display.y}" width="${F.display.w}" height="${F.display.h}">${modelSvg(eff.params[0].initial, '', F.display.w, F.display.h)}</svg>`;
    else if (F.display && lay.pick >= 0) { const p = eff.params[lay.pick]; art += `<svg x="${F.display.x}" y="${F.display.y}" width="${F.display.w}" height="${F.display.h}">${modelSvg(-1, p.labels[p.initial - p.min], F.display.w, F.display.h)}</svg>`; }
    else if (F.display) art += `<svg x="${F.display.x}" y="${F.display.y}" width="${F.display.w}" height="${F.display.h}" viewBox="0 0 44 15.8">${displaySvg(eff.params[lay.display].initial, eff.params[lay.display])}</svg>`;
  }
  const ic = !lay.model && (eff.icon || ICONS[eff.short]), I = F.icon;   // the NAM capture's screen takes the pictogram's place
  if (ic) art += `<svg x="${(I.x - I.k / 2).toFixed(2)}" y="${(I.y - I.k / 2).toFixed(2)}" width="${I.k}" height="${I.k}" viewBox="0 0 48 48" fill="none" stroke="${INK}" color="${INK}" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round">${ic}</svg>`;
  const L = F.led, led = lit => `<g class="led-${lit ? 'lit' : 'dark'}">${lit ? `<circle cx="${L.x}" cy="${L.y}" r="3.4" fill="#ff2a1f" opacity=".22"/><circle cx="${L.x}" cy="${L.y}" r="1.9" fill="#ff2a1f" opacity=".6"/><circle cx="${L.x}" cy="${L.y}" r="1.05" fill="#ff5a4d"/><circle cx="${L.x - .3}" cy="${L.y - .3}" r=".35" fill="#ffd2cc"/>` : `<circle cx="${L.x}" cy="${L.y}" r="1.1" fill="#0b0b0d"/><circle cx="${L.x}" cy="${L.y + .25}" r="1.1" fill="none" stroke="#fff" stroke-opacity=".18" stroke-width=".25"/>`}</g>`;
  art += bare ? led(true) + led(false) : led(on);
  return `<svg viewBox="0 0 ${W} ${CTALL.toFixed(2)}" class="colorpedal" aria-hidden="true" focusable="false">${art}${title(eff.name, F.title)}</svg>`;
}
/** Skin · Poster (data-palette="poster"): a free place is a plain grey pedal, one knob that does nothing, its footswitch, "empty slot" on it. */
export const isPoster = () => typeof document !== 'undefined' && document.documentElement?.dataset?.palette === 'poster';
// its pictogram: the empty set, a circle crossed by a slash (48 x 48, like color_icons.js)
// painted as the amp (obsidian), a shade blacker
const BLANK = { category: 7, shade: .55, name: 'empty slot', short: '', params: [{ name: 'Emptiness', min: 0, max: 1, initial: 0.5 }],
  icon: '<circle cx="24" cy="24" r="13"/><path d="M11 38L37 10"/>' };
const BLANK_LAY = { knobs: [0], toggles: [], rest: [], sliders: [], size: 'S', display: -1 };
export const colorEmpty = () => isPoster() ? colorPedal(BLANK, '', false, false, BLANK_LAY) : `<svg viewBox="0 0 ${CSIZES.XS} ${CTALL}" aria-hidden="true" focusable="false"><rect x="1.5" y="${CTOP + 1}" width="${CSIZES.XS - 3}" height="${CBODY - 2}" rx="5" fill="${dark() ? '#262A33' : '#DCE0DE'}" stroke="${dark() ? '#3E4452' : '#9EA6A2'}" stroke-width=".7" stroke-dasharray="3 2.4"/><text x="${CSIZES.XS / 2}" y="${CTOP + 64}" text-anchor="middle" class="gear-font" font-size="15" fill="${dark() ? '#3E4452' : '#9EA6A2'}">+</text></svg>`;

// ---- what the board (live.js) uses besides the drawings ---------------------------------------------------------------
/** The working toggle switch (css turns it over for "down"). */
export const toggleHtml = () => `<img class="bat" src="${pic('toggle')}" alt="" draggable="false">`;
/** What is written beside a switch: its two positions, or only its name for OFF / ON. */
/** A QUALITY switch whose first position is the high-quality one (NAM: ENHANCED / STANDARD): drawn the other way up, so
 *  HQ is always up and STD down on every pedal (REVERB, SHIMMER: STD / HQ). */
export const hqFirst = p => p?.labels?.length === 2 && /^(HQ|ENHANCED)$/i.test(p.labels[0]);
const qualityWord = (p, l) => (p.name === 'QUALITY' ? (/^ENHANCED$/i.test(l) ? 'HQ' : /^STANDARD$/i.test(l) ? 'STD' : l) : l);
export const switchText = p => {
  if (/^off$/i.test(p.labels[0]) && /^on$/i.test(p.labels[1])) return [p.name.slice(0, 8), ''];
  const [up, down] = hqFirst(p) ? [p.labels[0], p.labels[1]] : [p.labels[1], p.labels[0]];
  return [qualityWord(p, up).slice(0, 8), qualityWord(p, down).slice(0, 8)];
};
/** The EQ sliders' centres (mm) across a pedal W mm wide. */
export const sliderXs = (n, W) => Array.from({ length: n }, (_, j) => 8 + (W - 16) * (j + 0.5) / n);
// Seven-segment digits for the delay display (a b c d e f g), in a 6 x 10 cell.
const SEG = { 0: 'abcdef', 1: 'bc', 2: 'abged', 3: 'abgcd', 4: 'fgbc', 5: 'afgcd', 6: 'afgedc', 7: 'abc', 8: 'abcdefg', 9: 'abcdfg', '-': 'g' };
const SEGPATH = { a: 'M1 .6H5', b: 'M5.4 1V4.6', c: 'M5.4 5.4V9', d: 'M1 9.4H5', e: 'M.6 5.4V9', f: 'M.6 1V4.6', g: 'M1 5H5' };
/** The tempo control's value as the screen prints it: "650" ms, or "0.80" / "12.0" Hz (the raw value over the control's scale). */
export function displayText(raw, p) {
  const v = Number(raw) / (p?.scale || 1);
  return /^HZ/i.test(p?.unit || '') ? (v < 10 ? v.toFixed(2) : v.toFixed(1)) : String(Math.round(v));
}
/** The display of a tap tempo pedal ("650 MS", "0.80 HZ"): dot-matrix digits like the NAM capture's screen, lit dots over dim ones,
 *  a narrow cell for the decimal point, the unit small. `raw` is the control's own value, `p` the control (delays: ms, scale 1). */
export function displaySvg(raw, p) {
  const t = p ? displayText(raw, p) : String(raw).replace(/[^0-9-]/g, ''), hz = /^HZ/i.test(p?.unit || ''), P = 1.3, y = (15.8 - 7 * P) / 2, sp = .7;
  const cells = [...t.replace(/[^0-9.-]/g, '')].slice(-5), DIG = 7.1, DOT = 2.4, R = 5 + 4 * DIG;   // right edge of the digits
  while (cells.filter(c => c !== '.').length < 4) cells.unshift(' ');
  let x = R - cells.reduce((w, c) => w + (c === '.' ? DOT : DIG), 0), out = '';
  for (const c of cells) {
    if (c === '.') { out += `<ellipse cx="${(x + DOT / 2 - .3).toFixed(2)}" cy="${(y + 6.5 * P).toFixed(2)}" rx="${(P * .46).toFixed(2)}" ry="${(P * .46).toFixed(2)}" fill="#eaf6ff"/>`; x += DOT; }
    else { out += dotCell(c, x, y, P, 1); x += DIG; }
  }
  const [u1, u2] = hz ? ['H', 'Z'] : ['M', 'S'];
  return '<svg viewBox="0 0 44 15.8" aria-hidden="true" focusable="false">' + out + dotCell(u1, 34, y + 7 * P - 7 * sp, sp, 1) + dotCell(u2, 34 + 4, y + 7 * P - 7 * sp, sp, 1) + '</svg>';
}
// Dot-matrix letters (5 x 7) for the NAM and cabinet screens: each row's five dots as bits, the left one the highest.
const DOTS = { A: [14, 17, 17, 31, 17, 17, 17], B: [30, 17, 17, 30, 17, 17, 30], C: [14, 17, 16, 16, 16, 17, 14], D: [30, 17, 17, 17, 17, 17, 30],
  E: [31, 16, 16, 30, 16, 16, 31], F: [31, 16, 16, 30, 16, 16, 16], G: [14, 17, 16, 23, 17, 17, 15], H: [17, 17, 17, 31, 17, 17, 17],
  I: [14, 4, 4, 4, 4, 4, 14], J: [7, 2, 2, 2, 2, 18, 12], K: [17, 18, 20, 24, 20, 18, 17], L: [16, 16, 16, 16, 16, 16, 31],
  M: [17, 27, 21, 21, 17, 17, 17], N: [17, 25, 21, 19, 17, 17, 17], O: [14, 17, 17, 17, 17, 17, 14], P: [30, 17, 17, 30, 16, 16, 16],
  Q: [14, 17, 17, 17, 21, 18, 13], R: [30, 17, 17, 30, 20, 18, 17], S: [15, 16, 16, 14, 1, 1, 30], T: [31, 4, 4, 4, 4, 4, 4],
  U: [17, 17, 17, 17, 17, 17, 14], V: [17, 17, 17, 17, 17, 10, 4], W: [17, 17, 17, 21, 21, 21, 10], X: [17, 17, 10, 4, 10, 17, 17],
  Y: [17, 17, 10, 4, 4, 4, 4], Z: [31, 1, 2, 4, 8, 16, 31],
  0: [14, 17, 19, 21, 25, 17, 14], 1: [4, 12, 4, 4, 4, 4, 14], 2: [14, 17, 1, 2, 4, 8, 31], 3: [31, 2, 4, 2, 1, 17, 14], 4: [2, 6, 10, 18, 31, 2, 2],
  5: [31, 16, 30, 1, 1, 17, 14], 6: [6, 8, 16, 30, 17, 17, 14], 7: [31, 1, 2, 4, 8, 8, 8], 8: [14, 17, 17, 14, 17, 17, 14], 9: [14, 17, 17, 15, 1, 2, 12],
  '-': [0, 0, 0, 31, 0, 0, 0], '+': [0, 4, 4, 31, 4, 4, 0], '/': [0, 1, 2, 4, 8, 16, 0], "'": [4, 4, 8, 0, 0, 0, 0], '.': [0, 0, 0, 0, 0, 12, 12],
  ',': [0, 0, 0, 0, 12, 4, 8], '(': [2, 4, 8, 8, 8, 4, 2], ')': [8, 4, 2, 2, 2, 4, 8], '_': [0, 0, 0, 0, 0, 0, 31], '&': [12, 18, 20, 8, 21, 18, 13],
  '#': [10, 10, 31, 10, 31, 10, 10], ':': [0, 12, 12, 0, 12, 12, 0], '!': [4, 4, 4, 4, 4, 0, 4], '?': [14, 17, 1, 2, 4, 0, 4] };
/** One dot-matrix letter at (x, y), `p` mm between dots, `sx` its horizontal squeeze: the lit dots bright, the others faint. */
export const dotCell = (ch, x, y, p, sx, lit = '#eaf6ff') => { const rows = DOTS[ch] || [], r = p * .46; let o = '';
  for (let j = 0; j < 7; j++) for (let i = 0; i < 5; i++) o += `<ellipse cx="${(x + (i + .5) * p * sx).toFixed(2)}" cy="${(y + (j + .5) * p).toFixed(2)}" rx="${(r * sx).toFixed(2)}" ry="${r.toFixed(2)}" fill="${(rows[j] >> (4 - i)) & 1 ? lit : '#ffffff0d'}"/>`;
  return o; };
/** One cell of segments at (x, y), `u` mm a unit: the lit ones bright, the others faint (the delay display's look). */
const cell = (on, paths, x, y, u) => `<g transform="translate(${x.toFixed(2)} ${y.toFixed(2)}) scale(${u.toFixed(4)}) skewX(-5)" fill="none" stroke-width="1.05" stroke-linecap="round">${Object.entries(paths).map(([k, d]) => `<path d="${d}" stroke="${on.includes(k) ? '#eaf6ff' : '#ffffff0d'}"/>`).join('')}</g>`;
/** The NAM capture's screen (w x h mm): the model number small in seven segments, its name in dot-matrix letters about as
 *  tall as the delay's digits (narrower letters for a long name, cut when even those do not fit). */
export function modelSvg(num, name, w, h) {
  const U = h / 15.8, n = String(Math.max(0, num | 0)).padStart(2, '0').slice(-2), nu = U * .62;   // the delay's unit; the number at 62 %
  let x = 5 * U, out = '';
  if (num >= 0) { for (const ch of n) { out += cell(SEG[ch] || '', SEGPATH, x, (h - 10 * nu) / 2, nu); x += 7.1 * nu; } x += 3.2 * U; }
  const text = String(name || '').toUpperCase().replace(/\s+/g, ' ').trim(), room = w - x - 4 * U;
  const step = 7.1 * U, sx = 1;   // every screen's letters keep their shape: a name too long is cut
  const fit = Math.max(0, Math.floor(room / step)), shown = text.length > fit ? text.slice(0, Math.max(0, fit - 1)) + '…' : text;
  if (num < 0) x = (w - shown.length * step + 2 * U) / 2;   // no number (CLEARCOAT's room): the name alone, in the middle
  [...shown].forEach((ch, i) => {
    const cx = x + i * step;
    if (ch === '…') out += `<circle cx="${(cx + U).toFixed(2)}" cy="${(h / 2 + 4.6 * U).toFixed(2)}" r="${(.5 * U).toFixed(2)}" fill="#eaf6ff"/>`;
    else if (ch !== ' ') out += dotCell(ch, cx, (h - 7 * 1.3 * U) / 2, 1.3 * U, sx);
  });
  return `<svg viewBox="0 0 ${w} ${h}" aria-hidden="true" focusable="false">${out}</svg>`;
}
/** The cabinet's controls for live.js cabKit: knob boxes and the IR selector in 1/100 of the width, and that width (mm). */
export const cabSpots = () => ({ knobs: COLOR_CAB, pick: COLOR_PICK, w: CSIZES.N });
/** An effect category's colour on the page (chain squares, dots, accents): the paint of the Color skins, else the catalog's. */
export const effectColor = (catalog, cat) => (isColor() && paint()[cat] ? paint()[cat] : catalog.colors[cat]);
/** The tiles of the GP-5's own screen, one per category (sampled from its chain view: OVERDRIVE gold, DISTORTION orange,
 *  DELAY cyan, REVERB violet, MODULATION pink, DYNAMICS blue, UTILITY / CAB steel, AMP / NAM red, PITCH lime): the Poster
 *  skins' chain squares in the preset list. */
export const SCREEN_COLORS = ['#FFAE1F', '#FF6A2B', '#1FD6C2', '#9C7BFF', '#F25CCB', '#3D8EFF', '#A9B6CC', '#FF4545', '#B8DC2E'];   // firmware slot_editor.h frost_screen_rgb
export const chainColor = (catalog, cat) => (isPoster() && SCREEN_COLORS[cat] ? SCREEN_COLORS[cat] : effectColor(catalog, cat));
