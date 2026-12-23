// Captures and cabs on a pedal that runs the experimental native NAM firmware: the browser's side of
// tools/native_nam_files.py. Layout: firmware/native_nam/nds32/storage.h. A file is written beside the one it replaces
// and its header last, so an interrupted write leaves the old file in place.
import { crc32 } from '../pedal.js?v=1.18.19';

export const BASE = 0x060000, END = 0x102000, NAME = 24, VERSION = 1;
export const KINDS = {
  nam: { code: 0, slots: 30, base: 0x060000, bank: 0x2000, most: 4608, value: 0 },
  cab: { code: 1, slots: 20, base: 0x0d8000, bank: 0x1000, most: 2064, value: 1 },
};
const MAGIC = 0x31464e46, SECTOR = 0x1000, HEADER = 64, CHUNK = 56, STATE = 3;
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
const le32 = v => [v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255];

/** What the pedal's screen can show: up to 24 plain characters. */
export const cleanName = text => text.trim().replace(/[^ -~]/gu, '?').slice(0, NAME).trim();

export function makeHeader(kind, slot, sequence, name, data) {
  const { code, most } = KINDS[kind];
  if (!data.length || data.length % 4 || data.length > most) throw new Error('This file does not fit a slot');
  const head = new Uint8Array(HEADER), d = new DataView(head.buffer);
  [MAGIC, sequence, code | slot << 8 | VERSION << 16, data.length, crc32(data)].forEach((v, i) => d.setUint32(4 * i, v, true));
  head.set(new TextEncoder().encode(cleanName(name) || `${kind.toUpperCase()} ${slot}`), 20);
  d.setUint32(60, crc32(head.subarray(0, 60)), true);
  return head;
}

/** A valid header as { sequence, length, crc, name }, else null, as the pedal reads it. */
export function parseHeader(kind, slot, head) {
  const { code, most } = KINDS[kind], d = new DataView(head.buffer, head.byteOffset, HEADER), u = i => d.getUint32(4 * i, true);
  if (u(0) !== MAGIC || crc32(head.subarray(0, 60)) !== u(15) || u(2) !== (code | slot << 8 | VERSION << 16) ||
      !u(3) || u(3) % 4 || u(3) > most || !u(4)) return null;
  const text = head.subarray(20, 52), end = text.indexOf(0);
  return { sequence: u(1), length: u(3), crc: u(4), name: new TextDecoder().decode(end < 0 ? text : text.subarray(0, end)) };
}

/** Frost itself keeps only captures here, in all of the place: its cabs are the IR files (store.js irs). */
export const CAPTURES = 55;

export class NativePedal {
  /** files: a PedalFiles (../pedal.js), whose commands are asked again after a lost reply. */
  constructor(files, wait = ms => new Promise(resolve => setTimeout(resolve, ms))) { this.files = files; this.wait = wait; this.end = END; }
  slots(kind) { return KINDS[kind].slots; }

  /** Throws unless the pedal runs the native NAM firmware with this file storage. */
  async check() {
    const who = await this.files.who();
    if (!who) throw new Error('The pedal did not answer. Check its power and USB cable, close other pedal editors, then connect again.');
    if (who.firmware !== 'frost-native') throw new Error('This pedal does not run the experimental native NAM firmware. For regular Frost, use the Frost editor.');
    if ((await this.values())[4] !== VERSION) throw new Error('This native NAM firmware has no file storage this page can use. Install a matching build.');
  }

  /** [capture slot, cab slot, blocks that are on, state bits, storage version] */
  async values() {
    const r = await this.files.ask([0x7e, 0x11, 0, 0, 5]);
    if (!r || r.length < 3 + 2 * r[2]) throw new Error('The pedal does not answer');
    return Array.from({ length: r[2] }, (_, i) => r[3 + 2 * i] | r[4 + 2 * i] << 8);
  }

  /** Both banks of a slot, the current file first. */
  async banks(kind, slot) {
    const { base, bank } = KINDS[kind], slots = this.slots(kind);
    if (!(slot >= 1 && slot <= slots)) throw new Error(`Slots are 1 to ${slots}`);
    const found = [];
    for (const n of [0, 1]) {
      const address = base + (2 * (slot - 1) + n) * bank;
      found.push({ address, held: parseHeader(kind, slot, await this.files.read(address, HEADER)) });
    }
    return found.sort((a, b) => (b.held?.sequence ?? -1) - (a.held?.sequence ?? -1));
  }

  /** The files in use, by slot number: { name, crc, length, sequence }. */
  async entries(kind) {
    const found = new Map();
    for (let slot = 1; slot <= this.slots(kind); slot++) {
      const [{ held }] = await this.banks(kind, slot);
      if (held) found.set(slot, held);
    }
    return found;
  }

  /** Names by slot number, for the slots in use. */
  async list(kind) { return new Map([...await this.entries(kind)].map(([slot, held]) => [slot, held.name])); }

  /** One stored file as { name, data, crc }, or null when the slot is empty. */
  async get(kind, slot) {
    const [{ address, held }] = await this.banks(kind, slot);
    if (!held) return null;
    const data = await this.files.read(address + HEADER, held.length);
    if (crc32(data) !== held.crc) throw new Error(`${held.name} is damaged on the pedal. Load the original file again.`);
    return { name: held.name, data, crc: held.crc };
  }

  async erase(kind, address) {
    if (address < BASE || address + KINDS[kind].bank > this.end) throw new Error('Outside the file storage');
    for (let at = address; at < address + KINDS[kind].bank; at += SECTOR) await this.files.erase(at);
  }

  async program(address, data, progress = () => {}) {
    if (address < BASE || address + data.length > this.end) throw new Error('Outside the file storage');
    for (let at = 0; at < data.length; at += CHUNK) {
      await this.files.program(address + at, data.subarray(at, at + CHUNK));
      progress(Math.min(1, (at + CHUNK) / data.length));
    }
  }

  async changed() { await this.files.ask([0x7e, 0x0e, ...le32(MAGIC)]); }

  async add(kind, slot, data, name, progress = () => {}) {
    const [current, spare] = await this.banks(kind, slot);
    const head = makeHeader(kind, slot, (current.held?.sequence ?? 0) + 1, name, data);
    await this.erase(kind, spare.address);
    progress(0.1);
    await this.program(spare.address + HEADER, data, p => progress(0.1 + 0.7 * p));
    if (!same(await this.files.read(spare.address + HEADER, data.length), data))
      throw new Error('The file did not read back correctly. The slot still holds what it held before.');
    progress(0.95);
    await this.program(spare.address + 8, head.subarray(8));
    await this.program(spare.address, head.subarray(0, 8));      // valid from here on
    if (!same(await this.files.read(spare.address, HEADER), head))
      throw new Error('The file did not read back correctly. Read the pedal again to see what the slot holds.');
    await this.changed();
    progress(1);
  }

  async remove(kind, slot) {
    const [current, older] = await this.banks(kind, slot);
    for (const { address, held } of [older, current])            // the older file first: it must not come back
      if (held) await this.erase(kind, address);
    await this.changed();
  }

  /** Slot 0 is the built-in file. Resolves once the pedal plays the choice. */
  async select(kind, slot) {
    const { value } = KINDS[kind], r = await this.files.ask([0x7e, 0x10, value, 0, ...le32(slot)]);
    if (!r || r[2] !== 1) throw new Error('This slot is empty. Read the pedal again.');
    let state = 1;
    for (let i = 0; i < 50 && state & 1; i++) { await this.wait(100); state = (await this.values())[STATE]; }
    if (state & (1 | 2 << value)) throw new Error('The pedal refused this file. The sound before it plays on.');
  }
}

export class CaptureFiles extends NativePedal {
  constructor(files, wait) { super(files, wait); this.end = 0x13c000; }
  slots() { return CAPTURES; }
}
