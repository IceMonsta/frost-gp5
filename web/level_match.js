// Auto-level match for cabinet IRs and AMP models (.fcm), so switching between them does not jump in volume.
//
// Cabinets: the pedal calibrates every IR to a response peak of 1 when it loads it (firmware/controller/ir_normalize.h),
// so a level baked into the IR file would be undone. What still differs between two cabinets is how much energy sits
// under that peak. irLoudness() measures it the way the pedal will play it, and suggestVol() gives the CAB block VOL
// (linear: VOL 50 = unity, the default 80 = 1.6) that brings the cabinet to the common target.
//
// AMP models: nothing on the pedal recalibrates an .fcm record, so levelMatchFcm() scales the model's output filter (the
// b coefficients of its first post section) to bring a standard guitar-like signal to the target level. The record
// keeps its name and gets a new checksum; the DSP validates a1/a2 only, which are untouched.
import { irResponseGain } from './ir.js?v=1.19.0';
import { packRecord, crc32, RECORD_BYTES, SOS, AA_TAPS } from './converter/record.js';
import { runModel } from './converter/model.js';
import { guitarish } from './converter/signals.js';
import { fft } from './converter/dsp.js';

export const RATE = 44100;
/** Pink-weighted loudness every cabinet is brought to (dB, relative to a flat response at the calibrated peak). */
export const IR_TARGET_DB = -10;
/** RMS of an AMP model's output on the reference signal (dBFS). */
export const FCM_TARGET_DB = -20;
/** Largest correction applied to a model (dB either way): beyond this the capture is unusual, so it is left alone. */
export const FCM_MAX_DB = 18;
export const VOL_DEFAULT = 80, VOL_UNITY = 50;
const dB = p => 10 * Math.log10(p);

/** Pink-weighted (1/f, 80 Hz .. 8 kHz) power of the IR's response in dB, after the pedal's peak calibration. */
export function irLoudness(h) {
  const taps = Array.from(h).slice(0, 512);
  while (taps.length < 512) taps.push(0);
  const g = irResponseGain(taps), n = 4096, re = new Float64Array(n), im = new Float64Array(n);
  for (let i = 0; i < 512; i++) re[i] = taps[i] * g;
  fft(re, im);
  let p = 0, w = 0;
  for (let k = 1; k < n / 2; k++) {
    const f = k * RATE / n; if (f < 80 || f > 8000) continue;
    const wk = 1 / f; p += (re[k] * re[k] + im[k] * im[k]) * wk; w += wk;
  }
  if (!(p > 0) || !Number.isFinite(p)) throw new Error('IR response is invalid');
  return dB(p / w);
}
/** The CAB block VOL (0..100) that puts this cabinet at the target, starting from baseVol for a cabinet that is already
 *  there. offsetDb: how much louder (+) or quieter (-) than the target it plays at the same VOL. clamped: the VOL range
 *  could not take the whole correction. */
export function suggestVol(loudnessDb, { targetDb = IR_TARGET_DB, baseVol = VOL_DEFAULT } = {}) {
  const offsetDb = loudnessDb - targetDb, want = baseVol * 10 ** (-offsetDb / 20), vol = Math.round(Math.min(100, Math.max(1, want)));
  return { vol, offsetDb, clamped: want > 100.5 || want < 0.5 };   // never 0: that would mute the block
}

/** An .fcm record (400 bytes) back into the model packRecord() takes, plus its name. Throws on a bad checksum. */
export function parseFcm(record) {
  const b = record instanceof Uint8Array ? record : new Uint8Array(record);
  if (b.length !== RECORD_BYTES) throw new Error('an AMP model record is 400 bytes');
  const v = new DataView(b.buffer, b.byteOffset, b.byteLength);
  if (v.getUint32(RECORD_BYTES - 4, true) !== crc32(b.subarray(0, RECORD_BYTES - 4))) throw new Error('the model record checksum is wrong');
  let o = 16; const u32 = () => { const x = v.getUint32(o, true); o += 4; return x; }, f32 = () => { const x = v.getFloat32(o, true); o += 4; return x; };
  const name = new TextDecoder().decode(b.subarray(0, 16)).replace(/\0.*$/s, '');
  const n = { pre: u32(), mid: u32(), post: u32() }, m = {};
  for (const k of ['pre', 'mid', 'post']) {
    if (n[k] > SOS) throw new Error('model record has too many filter sections');
    m[k] = [];
    for (let s = 0; s < SOS; s++) { const [b0, b1, b2, a1, a2] = [f32(), f32(), f32(), f32(), f32()]; if (s < n[k]) m[k].push([b0, b1, b2, 1, a1, a2]); }
  }
  const [g, Ap0, Ap1, An0, An1, Kp0, Kp1, Kn0, Kn1, ea, ek0, ek1] = Array.from({ length: 12 }, f32);
  Object.assign(m, { g, A: [[Ap0, An0], [Ap1, An1]], K: [[Kp0, Kn0], [Kp1, Kn1]], ea, ek: [ek0, ek1], aa: Array.from({ length: AA_TAPS }, f32) });
  return { name, model: m };
}
/** The reference signal: 3 s of the converter's guitar-like audio (plucks, chords, sweeps; -30..0 dB), always the same. */
let reference = null;
export function referenceSignal() { return reference ??= guitarish(3, RATE, 7); }
/** RMS of a model's output on the reference signal, dBFS. */
export function fcmLoudness(model) {
  const y = runModel(model, referenceSignal());
  let s = 0; for (const v of y) { if (!Number.isFinite(v)) throw new Error('the model output is not finite'); s += v * v; }
  if (!(s > 0)) throw new Error('the model is silent');
  return dB(s / y.length);
}
/** The record with its output scaled to the target. Returns { record, gainDb, beforeDb, afterDb, applied }. A model
 *  already within 0.1 dB, or one that would need more than FCM_MAX_DB, is returned unchanged (applied false). */
export function levelMatchFcm(record, { targetDb = FCM_TARGET_DB } = {}) {
  const { name, model } = parseFcm(record), beforeDb = fcmLoudness(model), gainDb = targetDb - beforeDb;
  if (Math.abs(gainDb) < 0.1 || Math.abs(gainDb) > FCM_MAX_DB) return { record, gainDb, beforeDb, afterDb: beforeDb, applied: false };
  const g = 10 ** (gainDb / 20), m = { ...model, post: model.post.map(s => [...s]) };
  if (m.post.length) { const s = m.post[0]; s[0] *= g; s[1] *= g; s[2] *= g; }
  else m.post.push([g, 0, 0, 1, 0, 0]);   // no output filter: a plain gain section
  const out = packRecord(name, m);
  return { record: out, gainDb, beforeDb, afterDb: fcmLoudness(parseFcm(out).model), applied: true };
}
