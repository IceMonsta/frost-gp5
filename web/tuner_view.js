// The tuner pedal: a pedal on the Editor's board that takes no block of the GP-5 and none of its DSP. It listens to the
// guitar the GP-5 sends to this computer by USB, always that input and never another microphone (audio_input.js
// gp5Input), and shows the note, how far off it is and its frequency on its own screen (web/tuner.js finds the pitch).
// Its footswitch, or the Tuner button beside undo, starts and stops it; leaving the Editor gives the input back.
import { RAW_AUDIO, audioError, gp5Input, listAudioDevices, probeAudioInput } from './audio_input.js?v=1.19.0';
import { detectPitch, noteOf } from './tuner.js?v=1.19.0';
import { CSIZES, CTOP, colorFace, colorPedal, dotCell } from './color.js?v=1.19.0';

const KEY = 'frost-tuner-pedal', REF_KEY = 'frost-tuner-a4';
/** The A4 the notes are measured against, as on the pedal's own tuner: 425 to 450 Hz. */
export const REF = { min: 425, max: 450, initial: 440 };
export const clampRef = v => Number.isFinite(Number(v)) && v !== null && v !== '' ? Math.max(REF.min, Math.min(REF.max, Math.round(Number(v)))) : REF.initial;
/** Its name, on the enclosure and in the library. */
export const TUNER_NAME = 'ADJABADJA TUNER';
const SCREEN = { x: 4, y: CTOP + 6.4, w: 40, h: 43 };
const LAY = { knobs: [], toggles: [], rest: [], sliders: [], size: 'S', display: -1, screen: SCREEN };
// its pictogram: a tuning fork
const EFF = { category: 6, name: TUNER_NAME, short: '', params: [], icon: '<path d="M17 7v14a7 7 0 0 0 14 0V7"/><path d="M24 28v13"/>' };
const GREEN = '#3cf0b4', AMBER = '#ffb020', RED = '#ff5a4d', WHITE = '#eaf6ff', DIM = '#ffffff14';
/** The pedal's picture (the Effects library's card too). */
export const tunerArt = (on = false, bare = false) => bare ? colorPedal(EFF, '', on, true, LAY)
  : colorPedal(EFF, '', on, false, LAY).replace(/<\/svg>\s*$/, `<g transform="translate(${SCREEN.x} ${SCREEN.y})">${screenArt('OFF', null)}</g></svg>`);
/** A line of dot-matrix words centred on x. */
const words = (t, x, y, p, color) => { const step = p * 5.8, x0 = x - (t.length * step - p * .8) / 2; return [...t].map((c, i) => c === ' ' ? '' : dotCell(c, x0 + i * step, y, p, 1, color)).join(''); };
/** What the screen shows (40 x 43 mm): the note large, 21 lights from -50 to +50 cents, the cents and the
 *  frequency, and the A4 reference between its two arrows. */
export function screenArt(idle, hz, ref = REF.initial) {
  const n = hz ? noteOf(hz, ref) : null, c = n ? Math.max(-50, Math.min(50, n.cents)) : 0, ok = n && Math.abs(n.cents) < 3;
  const color = !n ? WHITE : ok ? GREEN : Math.abs(n.cents) < 15 ? AMBER : RED, mid = SCREEN.w / 2;
  let art = words(n ? n.name : '-', mid, 4.2, 1.95, color);
  if (n) art += words(String(n.octave), mid + (n.name.length > 1 ? 14.5 : 9.5), 12.8, .72, WHITE);
  const lit = Math.round(c / 5) + 10;
  for (let i = 0; i < 21; i++) {
    const centre = i === 10, on = n && (i === lit || (centre && ok)), h = centre ? 5.4 : i % 5 === 0 ? 4 : 2.8, x = mid + (i - 10) * 1.75;
    art += `<rect x="${(x - .5).toFixed(2)}" y="${(22.6 - h / 2).toFixed(2)}" width="1" height="${h}" rx=".4" fill="${on ? color : centre ? '#3cf0b455' : DIM}"/>`;
  }
  const cents = Math.round(Math.abs(n?.cents || 0));
  return art + words(n ? `${ok ? 'OK' : (n.cents > 0 ? '+' : '-') + cents} ${hz.toFixed(1)}HZ` : idle, mid, 27.6, .52, ok ? GREEN : WHITE)
    + `<path d="M4 35.4H${SCREEN.w - 4}" stroke="#ffffff24" stroke-width=".3"/><path d="M6.4 36.8v4l-3-2zM${SCREEN.w - 6.4} 36.8v4l3-2z" fill="${WHITE}"/>`
    + words(`A4 ${ref}HZ`, mid, 37, .5, WHITE);
}

export class TunerPedal {
  /** hooks: toast(text, kind), changed() (shown or hidden: the board draws again) */
  constructor(hooks) {
    this.hooks = hooks; this.ctx = null; this.stream = null; this.run = null; this.starting = false; this.turn = 0;
    let kept = null; try { kept = localStorage.getItem(KEY); } catch { /* private window */ }
    this.shown = kept === '1'; this.el = null;
    let ref = null; try { ref = localStorage.getItem(REF_KEY); } catch { /* private window */ }
    this.ref = clampRef(ref);
  }
  get on() { return !!this.run || this.starting; }
  /** Put the pedal on the board and listen, or take it off. */
  toggle() { if (this.shown) this.remove(); else this.add(); }
  add() { this.keep(true); this.start(); }
  remove() { this.stop(); this.keep(false); }
  keep(shown) {
    this.shown = shown;
    try { localStorage.setItem(KEY, shown ? '1' : '0'); } catch { /* not remembered */ }
    this.hooks.changed?.();
  }
  /** Set the A4 reference (425 to 450 Hz), remembered in this browser. */
  setRef(v) {
    this.ref = clampRef(v);
    try { localStorage.setItem(REF_KEY, String(this.ref)); } catch { /* not remembered */ }
    this.refIn?.setAttribute('aria-valuenow', String(this.ref)); this.refIn?.setAttribute('aria-valuetext', `${this.ref} Hz`);
    this.show(this.hz);
  }
  /** The pedal for the board (live.js render puts it before the chain): one element, so it keeps listening while the board is redrawn. */
  element() {
    if (this.el) return this.el;
    const mk = (tag, cls, text) => { const e = document.createElement(tag); e.className = cls; if (text) e.textContent = text; return e; };
    const b = mk('div', 'block tunerpedal off'), u = 100 / CSIZES.S, foot = colorFace(LAY).feet[0], cq = mm => `${(mm * u).toFixed(2)}cqw`;
    b.dataset.kind = 'pedal'; b.dataset.size = 'S'; b.dataset.cat = 6; b.setAttribute('role', 'group'); b.setAttribute('aria-label', 'Adjabadja Tuner');
    b.title = 'Adjabadja Tuner: listens to the GP-5 by USB. It takes no block of the chain and no DSP.';
    const art = mk('span', 'gear-art'); art.innerHTML = tunerArt(false, true);
    this.screen = mk('div', 'tunerscreen'); this.screen.setAttribute('role', 'img');
    Object.assign(this.screen.style, { left: cq(SCREEN.x), top: cq(SCREEN.y), width: cq(SCREEN.w), height: cq(SCREEN.h) });
    // the reference row of the screen: the arrows, the wheel and the arrow keys change it, a double click puts 440 back
    const ref = this.refIn = mk('div', 'tunerref'); ref.tabIndex = 0; ref.title = 'A4 reference, 425 to 450 Hz: arrows or scroll, double-click for 440';
    for (const [k, v] of Object.entries({ role: 'spinbutton', 'aria-label': 'A4 reference', 'aria-valuemin': REF.min, 'aria-valuemax': REF.max, 'aria-valuenow': this.ref, 'aria-valuetext': `${this.ref} Hz` })) ref.setAttribute(k, String(v));
    Object.assign(ref.style, { left: cq(SCREEN.x), top: cq(SCREEN.y + 34), width: cq(SCREEN.w), height: cq(SCREEN.h - 34) });
    const step = d => this.setRef(this.ref + d);
    for (const d of [-1, 1]) {   // held down, an arrow keeps going
      const a = mk('button', 'tunerstep'); a.type = 'button'; a.tabIndex = -1; a.setAttribute('aria-label', d < 0 ? 'Lower the reference' : 'Raise the reference');
      let wait = 0, run = 0; const end = () => { clearTimeout(wait); clearInterval(run); removeEventListener('pointerup', end); removeEventListener('pointercancel', end); };
      a.onpointerdown = e => { e.stopPropagation(); if (e.button) return; end(); step(d); wait = setTimeout(() => { run = setInterval(() => step(d), 90); }, 450); addEventListener('pointerup', end); addEventListener('pointercancel', end); };
      a.ondblclick = e => e.stopPropagation();
      ref.append(a);
    }
    ref.ondblclick = () => this.setRef(REF.initial);
    ref.addEventListener('wheel', e => { e.preventDefault(); e.stopPropagation(); step(e.deltaY < 0 ? 1 : -1); }, { passive: false });
    ref.onkeydown = e => {
      const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 5, PageDown: -5 }[e.key];
      if (d) step(d); else if (e.key === 'Home') this.setRef(REF.min); else if (e.key === 'End') this.setRef(REF.max); else return;
      e.preventDefault(); e.stopPropagation();
    };
    this.sw = mk('button', 'block-sw footsw'); this.sw.type = 'button'; this.sw.setAttribute('role', 'switch'); this.sw.setAttribute('aria-label', 'Tuner on');
    Object.assign(this.sw.style, { left: cq(foot.x), top: cq(foot.y), width: cq(foot.k), height: cq(foot.k) });
    this.sw.append(mk('span', 'block-sw-thumb'));
    this.sw.onclick = e => { e.stopPropagation(); if (this.on) this.stop(); else this.start(); };
    const name = mk('strong', 'workbench-name', 'Adjabadja Tuner');   // Skin · Frost's card
    const tag = mk('span', 'block-model tunertag', 'TUNER'), bin = mk('button', 'block-trash'); bin.type = 'button'; bin.title = 'Remove the tuner'; bin.setAttribute('aria-label', 'Remove the tuner');
    bin.innerHTML = '<svg viewBox="0 0 20 20" width="15" height="15" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3.5 5.5h13M8 5.5V3.8h4v1.7M5.2 5.5l.9 11h7.8l.9-11M8.4 8.5v5.5M11.6 8.5v5.5"/></svg>';
    bin.onclick = e => { e.stopPropagation(); this.remove(); };
    b.append(mk('span', 'gear-halo'), art, name, this.screen, ref, this.sw, tag, bin);
    this.el = b; this.paint();
    return b;
  }
  paint() {
    if (!this.el) return;
    this.el.classList.toggle('off', !this.on); this.sw.setAttribute('aria-checked', String(this.on));
    if (this.on !== this.litAs) { this.litAs = this.on; this.el.querySelector('.gear-art').innerHTML = tunerArt(this.on, true); }
    this.show(null);
  }
  show(hz) {
    this.hz = hz;
    if (!this.el) return;
    const n = hz ? noteOf(hz, this.ref) : null, art = screenArt(this.run ? 'PLAY' : this.starting ? '...' : 'OFF', hz, this.ref);
    if (art !== this.drawn) { this.drawn = art; this.screen.innerHTML = `<svg viewBox="0 0 ${SCREEN.w} ${SCREEN.h}" aria-hidden="true">${art}</svg>`; }
    const label = n ? `${n.name}${n.octave}, ${Math.round(n.cents)} cents` : this.run ? 'Play a string' : 'Tuner off';
    if (label !== this.label) { this.label = label; this.screen.setAttribute('aria-label', label); }
  }
  async start() {
    if (this.on) return;
    const turn = ++this.turn, gone = () => turn !== this.turn;   // stopped, or started again, while the input was opening
    this.starting = true; this.paint();
    let stream = null, ctx = null, kept = false;
    try {
      if (!navigator.mediaDevices?.getUserMedia) throw new Error('This browser cannot run the tuner. Use Chrome or Edge on a computer.');
      let id = gp5Input(await listAudioDevices());
      if (!id && !gone()) { await probeAudioInput(); id = gp5Input(await listAudioDevices()); }   // the browser names the inputs only once one is allowed
      if (gone()) return;
      if (!id) throw new Error('The GP-5 audio input is not there. Plug the pedal in by USB, close other programs that use its audio, then press the tuner again.');
      stream = await navigator.mediaDevices.getUserMedia({ audio: { ...RAW_AUDIO, deviceId: { exact: id } } });
      if (gone()) return;
      const rate = stream.getAudioTracks()[0]?.getSettings?.().sampleRate || 44100;   // the input's own rate, as the Looper
      try { ctx = new AudioContext({ latencyHint: 'interactive', sampleRate: rate }); } catch { ctx = new AudioContext({ latencyHint: 'interactive' }); }
      const src = ctx.createMediaStreamSource(stream), an = ctx.createAnalyser(), sink = ctx.createGain();
      an.fftSize = 4096; sink.gain.value = 0; src.connect(an); an.connect(sink); sink.connect(ctx.destination);   // pulled, silent
      await ctx.resume();
      if (gone()) return;
      const buf = new Float32Array(an.fftSize), recent = []; let last = 0;
      stream.getAudioTracks()[0]?.addEventListener?.('ended', () => { if (!gone()) this.stop(); });   // unplugged
      const timer = setInterval(() => {
        an.getFloatTimeDomainData(buf);
        const hz = detectPitch(buf, ctx.sampleRate), now = performance.now();
        if (hz) { recent.push(hz); if (recent.length > 5) recent.shift(); last = now; }
        else if (now - last > 600) recent.length = 0;
        this.show(recent.length ? [...recent].sort((a, b) => a - b)[recent.length >> 1] : null);
      }, 50);   // about 20 readings a second, as on the Looper page
      this.run = { timer, stream, ctx }; kept = true;
    } catch (e) {
      if (!gone()) this.hooks.toast?.(audioError(e, { again: 'the tuner', where: 'the list' }), 'bad');
    } finally {
      if (!kept) { stream?.getTracks().forEach(t => t.stop()); ctx?.close().catch(() => {}); }
      if (!gone()) { this.starting = false; this.paint(); }
    }
  }
  /** Stop listening and give the input back: the timer, the stream and the context all go. */
  stop() {
    this.turn++; this.starting = false;
    const run = this.run; this.run = null;
    if (run) { clearInterval(run.timer); run.stream.getTracks().forEach(t => t.stop()); run.ctx.close().catch(() => {}); }
    this.paint();
  }
}
