// Drum patterns for the Drums page library (metronome_view.js) and the looper's Beat menu (looper_view.js).
//
// Written for Frost (MIT, like the rest of this repository): no recording or sample is behind them. The sound is
// the looper's own synthesized kit (LoopEngine.voice in looper_engine.js), so a pattern becomes a loop in the
// browser (renderPattern below) and nothing is downloaded. Each pattern keeps a tempo, a signature, a swing and a
// length in bars; rows follow PIECES in looper_engine.js (kick, snare, hi-hat, open hat, clap, crash, low tom,
// high tom, rim), one character a sixteenth ('x' a hit), 16 steps a bar in 4/4 and 12 in 3/4. Trailing empty rows
// are left out; a row shorter than the pattern repeats.
import { LoopEngine } from './looper_engine.js?v=1.19.0';

const _ = '';
export const DRUM_PATTERNS = [
  // ---- 4/4
  { name: 'Click', sig: '4/4', bpm: 100, swing: 0.5, bars: 1, rows: [_, _, _, _, _, _, _, _, 'x...x...x...x...'] },
  { name: 'Straight rock', sig: '4/4', bpm: 110, swing: 0.5, bars: 1, rows: ['x.......x.......', '....x.......x...', 'x.x.x.x.x.x.x.x.'] },
  { name: 'Driving rock', sig: '4/4', bpm: 128, swing: 0.5, bars: 1, rows: ['x.....x.x.......', '....x.......x...', 'x.x.x.x.x.x.x.x.'] },
  { name: 'Rock with fill', sig: '4/4', bpm: 112, swing: 0.5, bars: 2,
    rows: ['x.......x.x.....x.......x.......', '....x.......x.......x.......x...', 'x.x.x.x.x.x.x.x.x.x.x.x.........', _, _,
      'x...............................', '............................x.xx', '........................xx.x....'] },
  { name: 'Half time', sig: '4/4', bpm: 140, swing: 0.5, bars: 1, rows: ['x.........x.....', '........x.......', 'x.x.x.x.x.x.x.x.'] },
  { name: 'Four on the floor', sig: '4/4', bpm: 120, swing: 0.5, bars: 1, rows: ['x...x...x...x...', '....x.......x...', '..x...x...x...x.', '..x...x...x...x.'] },
  { name: 'Punk', sig: '4/4', bpm: 170, swing: 0.5, bars: 1, rows: ['x...x...x...x...', '..x...x...x...x.', 'x.x.x.x.x.x.x.x.'] },
  { name: 'Metal double kick', sig: '4/4', bpm: 150, swing: 0.5, bars: 1, rows: ['xxxxxxxxxxxxxxxx', '....x.......x...', _, _, _, 'x.......x.......'] },
  { name: 'Pop', sig: '4/4', bpm: 100, swing: 0.5, bars: 1, rows: ['x.....x...x.....', '....x.......x...', 'x.x.x.x.x.x.x.x.', _, '....x.......x...'] },
  { name: 'Ballad', sig: '4/4', bpm: 72, swing: 0.5, bars: 1, rows: ['x.......x.x.....', '....x.......x...', 'x.x.x.x.x.x.x.x.'] },
  { name: 'Funk', sig: '4/4', bpm: 96, swing: 0.5, bars: 1, rows: ['x..x......x..x..', '....x..x.x..x...', 'xxxxxxxxxxxxxxxx', '..............x.'] },
  { name: 'Shuffle', sig: '4/4', bpm: 112, swing: 0.66, bars: 1, rows: ['x.......x.......', '....x.......x...', 'x.xxx.xxx.xxx.xx'] },
  { name: 'Slow blues', sig: '4/4', bpm: 68, swing: 0.66, bars: 1, rows: ['x.....x.x.....x.', '....x.......x...', 'x.x.x.x.x.x.x.x.'] },
  { name: 'Train beat', sig: '4/4', bpm: 150, swing: 0.5, bars: 1, rows: ['x.......x.......', 'xxxxxxxxxxxxxxxx', _, _, _, _, _, _, '....x.......x...'] },
  { name: 'Motown', sig: '4/4', bpm: 120, swing: 0.5, bars: 1, rows: ['x.x...x.x.x...x.', 'x...x...x...x...', 'x.x.x.x.x.x.x.x.'] },
  { name: 'Reggae one drop', sig: '4/4', bpm: 76, swing: 0.5, bars: 1, rows: ['........x.......', _, 'x.x.x.x.x.x.x.x.', _, _, _, _, _, '........x.......'] },
  { name: 'Bossa', sig: '4/4', bpm: 130, swing: 0.5, bars: 2, rows: ['x..xx..xx..xx..x', _, 'x.x.x.x.x.x.x.x.', _, _, _, _, _, 'x..x..x...x..x..x..x...x..x.....'] },
  { name: 'Hip hop', sig: '4/4', bpm: 90, swing: 0.56, bars: 1, rows: ['x......x..x.....', '....x.......x...', 'x.x.x.x.x.x.x.x.'] },
  { name: 'Disco', sig: '4/4', bpm: 118, swing: 0.5, bars: 1, rows: ['x...x...x...x...', '....x.......x...', 'x.x.x.x.x.x.x.x.', '..x...x...x...x.'] },
  { name: 'Tom groove', sig: '4/4', bpm: 104, swing: 0.5, bars: 1, rows: ['x.....x.x.......', '....x.......x...', _, _, _, _, 'x..x..x...x..x..'] },
  // ---- 3/4
  { name: 'Waltz', sig: '3/4', bpm: 96, swing: 0.5, bars: 1, rows: ['x...........', '....x...x...', 'x.x.x.x.x.x.'] },
  { name: 'Slow waltz', sig: '3/4', bpm: 72, swing: 0.5, bars: 2, rows: ['x...........x.......x...', '....x...x.......x...x...', 'x...x...x...x...x...x...'] },
  { name: '3/4 rock', sig: '3/4', bpm: 120, swing: 0.5, bars: 1, rows: ['x.....x.x...', '....x.......', 'x.x.x.x.x.x.'] },
  { name: '6/8 ballad', sig: '3/4', bpm: 60, swing: 0.5, bars: 1, rows: ['x.....x.....', '......x.....', 'x.x.x.x.x.x.'] },
  { name: '3/4 shuffle', sig: '3/4', bpm: 100, swing: 0.66, bars: 1, rows: ['x.......x...', '....x.......', 'x.xxx.xxx.xx'] },
  { name: '3/4 click', sig: '3/4', bpm: 100, swing: 0.5, bars: 1, rows: [_, _, _, _, _, _, _, _, 'x...x...x...'] },
];

/** Steps in one bar of a pattern: sixteenths of its signature. */
export const stepsPerBar = p => (p.sig === '3/4' ? 12 : 16);

/** One pattern as a seamless loop of `bars` bars at its own tempo: stereo float channels at `rate`, played by the
 *  looper's synthesized kit at the drum machine's level. A hit still ringing at the end wraps to the start. */
export function renderPattern(p, rate = 48000) {
  const steps = stepsPerBar(p) * p.bars, stepF = rate * 60 / p.bpm / 4, len = Math.round(steps * stepF);
  const out = new Float32Array(len), kit = new LoopEngine(rate, 2, 1);
  p.rows.forEach((row, piece) => {
    if (!row) return;
    for (let s = 0; s < steps; s++) {
      if (row[s % row.length] !== 'x') continue;
      const at = Math.round(s * stepF + (s % 4 === 2 ? (p.swing - 0.5) * 4 * stepF : 0)), v = { p: piece, n: 0, ph: 0, hp: 0, at };
      for (let i = 0, x; (x = kit.voice(v)) !== null; i++) out[(at + i) % len] += x * 0.8 * 0.6;
    }
  });
  let peak = 0;   // stacked hits can pass full scale: bring the loudest down to 0.9 so no step clips
  for (const x of out) peak = Math.max(peak, Math.abs(x));
  if (peak > 0.9) for (let i = 0; i < len; i++) out[i] *= 0.9 / peak;
  return [out, out.slice()];
}

/** 16-bit stereo WAV bytes from float channels (the Drums page keeps loops as WAV). */
export function wavBytes(chs, rate) {
  const n = chs[0].length, data = new DataView(new ArrayBuffer(44 + n * 4)), w = (o, s) => [...s].forEach((c, i) => data.setUint8(o + i, c.charCodeAt(0)));
  w(0, 'RIFF'); data.setUint32(4, 36 + n * 4, true); w(8, 'WAVEfmt '); data.setUint32(16, 16, true); data.setUint16(20, 1, true); data.setUint16(22, 2, true);
  data.setUint32(24, rate, true); data.setUint32(28, rate * 4, true); data.setUint16(32, 4, true); data.setUint16(34, 16, true); w(36, 'data'); data.setUint32(40, n * 4, true);
  for (let i = 0; i < n; i++) for (let c = 0; c < 2; c++) data.setInt16(44 + i * 4 + c * 2, Math.round(Math.max(-1, Math.min(1, chs[c][i])) * 32767), true);
  return data.buffer;
}
