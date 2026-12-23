// Dual-IR blender: two cabinet IRs mixed in the browser into one, which then goes through the usual cabinet upload
// (ir.js convertIr: 44.1 kHz, 512 taps, response-peak calibration). The pedal plays one CAB block as before, so the
// blend costs the DSP nothing. Everything here is plain math on Float64Arrays, so it runs in tests too.
import { readWav, resample } from './ir.js?v=1.19.0';

export const RATE = 44100, TAPS = 512, MAX_DELAY_MS = 20;
/** Samples the blend keeps: the 512 taps the pedal plays plus room for the largest alignment delay. */
export const BLEND_LENGTH = TAPS + Math.ceil(MAX_DELAY_MS * RATE / 1000);

/** One IR from a WAV file at 44.1 kHz, mono, its onset at sample 2 (as convertIr trims it), padded or cut to `length`. */
export function prepareIr(bytes, length = BLEND_LENGTH) {
  const { rate, x } = readWav(bytes), y = resample(x, rate);
  return { ...trimIr(y, length), sourceRate: rate, sourceFrames: x.length };
}
/** The onset trim convertIr uses (first sample at 10% of the peak, minus 2), then exactly `length` samples. */
export function trimIr(y, length = BLEND_LENGTH) {
  let peak = 0; for (const v of y) peak = Math.max(peak, Math.abs(v));
  if (!(peak > 1e-6)) throw new Error('IR is silent');
  const start = Math.max(0, y.findIndex(v => Math.abs(v) >= .1 * peak) - 2), h = new Float64Array(length);
  for (let i = 0; i < length && start + i < y.length; i++) h[i] = y[start + i];
  return { h, trimmed: start };
}
/** x delayed by d samples (fractional: a windowed-sinc interpolator, 32 taps each side), same length. */
export function delaySamples(x, d) {
  if (!Number.isFinite(d) || d < 0) throw new Error('delay must be a positive number of samples');
  const y = new Float64Array(x.length), whole = Math.floor(d), frac = d - whole;
  if (frac < 1e-9) { for (let i = whole; i < x.length; i++) y[i] = x[i - whole]; return y; }
  const half = 32;
  for (let i = 0; i < x.length; i++) {
    const t = i - d; let s = 0;
    for (let k = Math.ceil(t - half); k <= Math.floor(t + half); k++) {
      if (k < 0 || k >= x.length) continue;
      const u = t - k, w = .42 + .5 * Math.cos(Math.PI * u / half) + .08 * Math.cos(2 * Math.PI * u / half);
      s += x[k] * w * (u === 0 ? 1 : Math.sin(Math.PI * u) / (Math.PI * u));
    }
    y[i] = s;
  }
  return y;
}
/** RBJ biquad (high-pass or low-pass, Q 0.707) run over x; hz <= 0 (or at/above Nyquist for a low-pass) is off. */
export function shape(x, type, hz) {
  if (!(hz > 0) || (type === 'lowpass' && hz >= RATE / 2 * .98)) return Float64Array.from(x);
  const w = 2 * Math.PI * Math.min(hz, RATE / 2 * .98) / RATE, c = Math.cos(w), al = Math.sin(w) / (2 * Math.SQRT1_2);
  const b = type === 'highpass' ? [(1 + c) / 2, -(1 + c), (1 + c) / 2] : [(1 - c) / 2, 1 - c, (1 - c) / 2], a0 = 1 + al, a1 = -2 * c, a2 = 1 - al;
  const y = new Float64Array(x.length); let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (let i = 0; i < x.length; i++) {
    const v = (b[0] * x[i] + b[1] * x1 + b[2] * x2 - a1 * y1 - a2 * y2) / a0;
    x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v;
  }
  return y;
}
/** Energy (sum of squares) of an IR. */
export function energy(h) { let e = 0; for (const v of h) e += v * v; return e; }
/** Each IR scaled to unit energy, so the mix control blends sound, not whichever file happened to be louder. */
export function unitEnergy(h) { const e = Math.sqrt(energy(h)); if (!(e > 0)) throw new Error('IR has no energy'); return Float64Array.from(h, v => v / e); }

/** The lag (in samples, B against A, -max..max) where the two IRs line up best: the peak of their cross-correlation,
 *  with the sign kept (a polarity flip shows as a negative peak). Positive: B arrives later than A. */
export function bestLag(a, b, maxLag = Math.round(MAX_DELAY_MS * RATE / 1000)) {
  let best = 0, bestV = 0, sign = 1;
  const n = Math.min(a.length, b.length);
  for (let lag = -maxLag; lag <= maxLag; lag++) {
    let s = 0;
    for (let i = Math.max(0, lag); i < n && i - lag < n; i++) s += a[i - lag] * b[i];
    if (Math.abs(s) > Math.abs(bestV)) { bestV = s; best = lag; }
  }
  sign = bestV < 0 ? -1 : 1;
  return { lag: best, inverted: sign < 0, correlation: bestV / Math.sqrt(energy(a) * energy(b) || 1) };
}

/** The blended IR (BLEND_LENGTH samples at 44.1 kHz).
 *  opts: mix 0..100 (0 = only A, 100 = only B, equal-power in between), invertB, delayMs (0..20, applied to B; a negative
 *  value delays A instead), highpassHz / lowpassHz shaping after the mix. Each IR is first scaled to unit energy. */
export function blendIrs(a, b, opts = {}) {
  const mix = Math.min(100, Math.max(0, Number(opts.mix ?? 50))) / 100;
  const delayMs = Number(opts.delayMs ?? 0);
  if (!Number.isFinite(delayMs) || Math.abs(delayMs) > MAX_DELAY_MS) throw new Error(`alignment delay must be within ±${MAX_DELAY_MS} ms`);
  const n = Math.max(a.length, b.length), pad = h => { const y = new Float64Array(n); y.set(h.subarray(0, n)); return y; };
  let A = pad(unitEnergy(a)), B = pad(unitEnergy(b));
  const d = Math.abs(delayMs) * RATE / 1000;
  if (delayMs > 0) B = delaySamples(B, d); else if (delayMs < 0) A = delaySamples(A, d);
  // equal-power law: 50% is -3 dB each, so two unrelated IRs keep the level of one
  const ga = Math.cos(mix * Math.PI / 2), gb = Math.sin(mix * Math.PI / 2) * (opts.invertB ? -1 : 1);
  let y = Float64Array.from(A, (v, i) => ga * v + gb * B[i]);
  y = shape(y, 'highpass', Number(opts.highpassHz) || 0);
  y = shape(y, 'lowpass', Number(opts.lowpassHz) || 0);
  for (const v of y) if (!Number.isFinite(v)) throw new Error('blend produced a non-finite sample');
  if (!(energy(y) > 1e-12)) throw new Error('the two IRs cancel each other out: try the other polarity or another delay');
  return y;
}
/** A 32-bit float mono WAV at 44.1 kHz: the blend as a file, for convertIr and for a download. */
export function floatWav(y, rate = RATE) {
  let peak = 0; for (const v of y) peak = Math.max(peak, Math.abs(v));
  const g = peak > 1 ? 1 / peak : 1, b = new Uint8Array(44 + y.length * 4), w = new DataView(b.buffer);
  for (const [o, s] of [[0, 'RIFF'], [8, 'WAVE'], [12, 'fmt '], [36, 'data']]) for (let i = 0; i < 4; i++) b[o + i] = s.charCodeAt(i);
  w.setUint32(4, b.length - 8, true); w.setUint32(16, 16, true); w.setUint16(20, 3, true); w.setUint16(22, 1, true);
  w.setUint32(24, rate, true); w.setUint32(28, rate * 4, true); w.setUint16(32, 4, true); w.setUint16(34, 32, true); w.setUint32(40, y.length * 4, true);
  for (let i = 0; i < y.length; i++) w.setFloat32(44 + 4 * i, y[i] * g, true);
  return b;
}
