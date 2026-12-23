// "Send a diagnostic" (web/diagnostic.js): the MIDI log read from a pedal answering 7E 22 as the firmware does
// (slot_editor.h), page by page, with the copy kept when the website connected; MIDI in words; a part that fails does
// not stop the rest.
import assert from 'node:assert/strict';
globalThis.location = { origin: 'http://localhost:8095', hash: '#about' };
globalThis.document = { documentElement: { lang: 'pt-BR', dataset: { skin: 'frost' } } };
Object.defineProperty(globalThis, 'navigator', { value: { userAgent: 'test', requestMIDIAccess: () => {} }, configurable: true });
globalThis.addEventListener = () => {};
const { collect, midiText, bluetoothPart } = await import('../../web/diagnostic.js?v=1.19.0');

assert.equal(midiText([0x0c, 0xc0, 0, 0]), 'PC 0 ch1 (preset 01)');
assert.equal(midiText([0x0b, 0xbf, 28, 1]), 'CC 28 = 1 ch16');
assert.equal(midiText([0x1b, 0xb3, 7, 100]), 'CC 7 = 100 ch4 (cable 1)');
assert.equal(midiText([0x09, 0x90, 60, 100]), 'note on C4 100 ch1');

const le = x => [x & 255, (x >>> 8) & 255, (x >>> 16) & 255, (x >>> 24) & 255];
const entries = (n, f) => Array.from({ length: n }, (_, i) => f(i));
// live: 20 messages of the website's looper light; before: what a controller on the USB HOST port sent (PC 0 at 3).
const live = entries(20, i => ({ ms: 5000 + i, self: false, p: [0x0b, 0xbf, 42, 1] }));
const before = entries(12, i => ({ ms: 1000 + i, self: i === 5, p: i === 3 ? [0x0c, 0xc0, 0, 0] : [0x0b, 0xbf, 16 + (i % 12), i] }));
function logReply(log, first, which, copiedAt) {
  const n = Math.max(0, Math.min(8, log.length - first)), r = [0x7e, 0x22, 1, ...le(log.length), ...le(7), log.length, first, n, which];
  r.push(...le(4321), ...le(copiedAt));
  for (const e of log.slice(first, first + n)) r.push(...le((e.ms | (e.self ? 0x80000000 : 0)) >>> 0), ...e.p);
  return new Uint8Array(r);
}
const pedalOf = () => ({ asked: [], async ask(q) {
  this.asked.push(Array.from(q));
  if (q[1] === 0x1e) return new Uint8Array([0x7e, 0x1e, 1, ...new TextEncoder().encode('FROST_FW:0.2.0'), 0]);
  if (q[1] === 0x1c) return new Uint8Array([0x7e, 0x1c, 1, 0, 255, 0, 0, 0, 100, 1]);
  if (q[1] === 0x18) throw new Error('timeout');
  if (q[1] === 0x22) return q[3] === 1 ? logReply(before, q[2], 1, 900) : logReply(live, q[2], 0, 900);
  if (q[1] === 0x21) return new Uint8Array([0x7e, 0x21, 1, 0]);
  return null;
} });

const pedal = pedalOf();
const rep = await collect({ pedal: () => pedal, mode: () => 'frost', controller: () => ({ found: true }), looper: () => ({ mode: 'effects' }) }, 'every press goes back to preset 01');
assert.equal(rep.format, 'frost-diagnostic'); assert.equal(rep.note, 'every press goes back to preset 01');
assert.equal(rep.pedal.firmware, 'FROST_FW:0.2.0'); assert.deepEqual(rep.pedal.status, { preset: 1, pending: null, busy: false, error: 0, bypass: false, volume: 100, ready: true });
assert.deepEqual(rep.pedal.chain, { error: 'timeout' }, 'a part that fails is noted');
assert.equal(rep.pedal.midi.entries.length, 20); assert.equal(rep.pedal.midi.sysex, 4321); assert.equal(rep.pedal.midi.copiedAt, 900);
const b = rep.pedal.midiBeforeSite;
assert.equal(b.entries.length, 12); assert.equal(b.entries[3].text, 'PC 0 ch1 (preset 01)'); assert.equal(b.entries[5].self, true);
assert.deepEqual(pedal.asked.filter(q => q[1] === 0x22).map(q => `${q[2]}/${q[3]}`), ['0/0', '8/0', '16/0', '0/1', '8/1'], 'live, then the copy, 8 at a time');
assert.deepEqual(pedal.asked.find(q => q[1] === 0x21), [0x7e, 0x21], 'media status: only the 2-byte read');
assert.equal(rep.site.version, '1.19.0'); assert.deepEqual(rep.controller, { found: true });

// A firmware without the log at all: said so, the rest still comes.
const none = { async ask(q) { return q[1] === 0x22 ? new Uint8Array([0x7e, 0x22, 0]) : null; } };
assert.match((await collect({ pedal: () => none, mode: () => 'frost' })).pedal.midi.unsupported, /no MIDI log/);
// 7E 5A: the pedal's Bluetooth report (tools/bt_diag.py) in words, read with the 2-byte form only.
const bt = new Uint8Array(64); bt.set([0x7e, 0x5a, 1, 1, 0x1a, 0x1a, 1, 0x1a, 1, 2, 0x13, 0xa1]);
[900, 3, 1, 0, 800, 2, 4, 3, 24, 700, 0, 0, 1].forEach((v, i) => bt.set(le(v), 12 + 4 * i));
const btPart = bluetoothPart(bt);
assert.deepEqual([btPart.state, btPart.lastEnd, btPart.intervalMs, btPart.fastInterval, btPart.retried15ms, btPart.updated], ['connected', '0x13', 15, 'rejected', true, false]);
assert.deepEqual([btPart.counters.connects, btPart.counters.txDrop, btPart.counters.stalls, btPart.trim.factory], [4, 0, 1, true]);
assert.match(bluetoothPart(null).unsupported, /no Bluetooth report/);
assert.deepEqual(rep.pedal.bluetooth, { unsupported: 'this firmware has no Bluetooth report' });
assert.deepEqual(pedal.asked.find(q => q[1] === 0x5a), [0x7e, 0x5a], 'Bluetooth report: only the 2-byte read');
console.log('Diagnostic: the live MIDI log and the copy kept when the website connected, MIDI in words.');
