// Runs web/pedal.js checkRecord on AMP records given as hex lines on stdin and
// prints one JSON array: true = accepted, false = refused (tests/test_web_pedal.py
// compares it with what regular Frost's DSP accepted).
import fs from 'node:fs';
import { checkRecord } from '../../web/pedal.js';
const out = fs.readFileSync(0, 'utf8').split('\n').filter(Boolean).map(h => {
  try { checkRecord(new Uint8Array(Buffer.from(h.trim(), 'hex'))); return true; } catch { return false; }
});
process.stdout.write(JSON.stringify(out) + '\n');
