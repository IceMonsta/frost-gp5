// Cabinet .wav -> the 512-tap, 48 kHz CAB1 file of the experimental native NAM firmware. The level and fade follow
// NAM-Loader's tools/make_cab.py (MIT, ../flasher/LICENSE-OpenGP5).
import { readWav, resample } from '../ir.js?v=1.18.19';

export const TAPS = 512, RATE = 48000;
const LOUDNESS_DB = 2.8, PEAK_MAX_DB = 14;

/** |FFT|^2 of h, zero-padded to n (a power of two), for bins 0..n/2. */
function power(h, n) {
  const re = new Float64Array(n), im = new Float64Array(n);
  re.set(h);
  for (let i = 1, j = 0; i < n; i++) {
    let bit = n >> 1;
    while (j & bit) { j ^= bit; bit >>= 1; }
    j ^= bit;
    if (i < j) [re[i], re[j]] = [re[j], re[i]];
  }
  for (let size = 2; size <= n; size *= 2)
    for (let k = 0; k < size / 2; k++) {
      const c = Math.cos(2 * Math.PI * k / size), s = -Math.sin(2 * Math.PI * k / size);
      for (let a = k; a < n; a += size) {
        const b = a + size / 2, tr = c * re[b] - s * im[b], ti = c * im[b] + s * re[b];
        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
      }
    }
  return Float64Array.from({ length: n / 2 + 1 }, (_, i) => re[i] * re[i] + im[i] * im[i]);
}

/** Roughly how a guitar through a cabinet is heard: K-weighting, a pink spectrum, the top rolled off above 3 kHz. */
function weight(f) {
  if (f < 60 || f > 12000) return 0;
  const x = f / 1500, y = f / 38;
  return (1 / f) * (1 + 10 ** 0.4 * x * x) / (1 + x * x) * y ** 4 / (1 + y * y) ** 2 / (1 + (f / 3000) ** 4);
}

/** The loudest frequency to 0 dB, then to LOUDNESS_DB, with the loudest frequency no higher than PEAK_MAX_DB. */
function gain(h) {
  const g = 1 / (Math.sqrt(power(h, 8192).reduce((m, v) => Math.max(m, v), 0)) + 1e-12);
  let sum = 0, weights = 0;
  power(h, 16384).forEach((v, i) => { const w = weight(i * RATE / 16384); sum += v * g * g * w; weights += w; });
  const loud = 10 * Math.log10(sum / weights + 1e-30);
  return g * Math.min(10 ** ((LOUDNESS_DB - loud) / 20), 10 ** (PEAK_MAX_DB / 20));
}

/** -> { file, kept }: kept is the share of the cabinet's energy that fits in the 10.7 ms the pedal plays. */
export function convertCab(bytes) {
  const { rate, x } = readWav(bytes), all = resample(x, rate, RATE), n = Math.min(TAPS, all.length);
  const h = new Float64Array(TAPS), fade = Math.max(1, Math.floor(n / 20));
  h.set(all.subarray(0, n));
  for (let i = 0; i < fade; i++) h[n - fade + i] *= fade > 1 ? 1 - i / (fade - 1) : 1;
  const energy = v => v.reduce((s, t) => s + t * t, 0), total = energy(all), kept = energy(h) / total;
  if (!(total > 1e-12)) throw new Error('This cabinet file is silent');
  if (!(kept > 0.01)) throw new Error('This file starts with silence longer than the 10.7 ms the pedal plays: trim its start first');
  const g = gain(h), file = new Uint8Array(16 + 4 * TAPS), d = new DataView(file.buffer);
  file.set([0x43, 0x41, 0x42, 0x31]);
  d.setUint32(4, TAPS, true); d.setUint32(8, RATE, true);
  h.forEach((v, i) => d.setFloat32(16 + 4 * i, v * g, true));
  return { file, kept };
}
