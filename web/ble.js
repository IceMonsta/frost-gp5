// The Frost editor over Bluetooth LE (Web Bluetooth). The firmware takes the same
// SysEx protocol over BLE-MIDI as over USB and answers on the port that asked, so
// only the transport differs: this wraps a GATT characteristic as the two "ports"
// MidiPedal (pedal.js) talks to. Firmware installation stays USB-only.
import { MidiPedal } from './pedal.js?v=1.19.0';

export const BLE_MIDI_SERVICE = '03b80e5a-ede8-4b33-a751-6ce34ec4c700';
export const BLE_MIDI_IO = '7772e5db-3868-4112-a1a9-f2669d106bf3';
// Flash bytes per reply over BLE, largest first (USB asks for 64). A size whose replies go missing twice
// in a row is dropped for the rest of the connection and the next one is used: the old fixed 16 stays the floor.
export const READS = [64, 32, 16];
const PACKET = 20;   // fits the smallest BLE MTU (23); the browser does not tell us the real one
// A write the browser refuses (its GATT queue is busy, "operation already in progress") is sent again after a
// short pause instead of dropping the rest of the message, which cost a 4 s reply time-out.
export const WRITE_TRIES = 4, WRITE_PAUSE = 30;
// A link that drops by itself (a phone locking its screen, a short radio gap) is opened again on the same device,
// with no chooser, after these pauses (ms); only when every try fails does the page hear that the pedal is gone.
export const RECONNECT = [400, 1000, 2500];
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

/** One MIDI message as BLE-MIDI packets. A long SysEx continues in packets that
 *  carry only the header; the closing F7 keeps its timestamp byte beside it. */
export function encodeBle(message, ms = 0, max = PACKET) {
  const header = 0x80 | ((ms >> 7) & 0x3f), time = 0x80 | (ms & 0x7f), bytes = Array.from(message);
  if (bytes[0] !== 0xf0) return [Uint8Array.from([header, time, ...bytes])];
  const stream = [time, ...bytes.slice(0, -1), time, 0xf7], packets = [];
  for (let at = 0; at < stream.length;) {
    let end = Math.min(stream.length, at + max - 1);
    if (end === stream.length - 1) end--;   // do not part the last timestamp from F7
    packets.push(Uint8Array.from([header, ...stream.slice(at, end)]));
    at = end;
  }
  return packets;
}

/** Returns a function that takes notification packets and calls onSysex with each whole message. */
export function bleDecoder(onSysex) {
  let sysex = null;
  return packet => {
    for (let i = 1; i < packet.length; i++) {   // byte 0 is the header
      let b = packet[i];
      if (b < 0x80) { sysex?.push(b); continue; }
      if (b === 0xf7 && sysex && i === packet.length - 1) b = 0xf7;   // F7 parted from its timestamp
      else b = packet[++i];                      // the byte after a timestamp
      if (b === undefined) break;
      if (b >= 0xf8) continue;                   // real-time may sit inside SysEx
      if (b === 0xf0) sysex = [0xf0];
      else if (b === 0xf7) { if (sysex) onSysex(Uint8Array.from([...sysex, 0xf7])); sysex = null; }
      else sysex = null;                         // another message: its data bytes are ignored
    }
  };
}

export class BlePedal extends MidiPedal {
  static supported() { return typeof navigator !== 'undefined' && !!navigator.bluetooth; }

  static async connect() {
    if (!BlePedal.supported()) throw new Error('This browser has no Web Bluetooth. Use Chrome or Edge on a computer or Android.');
    let device;
    try {
      device = await navigator.bluetooth.requestDevice({
        filters: [{ namePrefix: 'Frost' }, { services: [BLE_MIDI_SERVICE] }], optionalServices: [BLE_MIDI_SERVICE],
      });
    } catch (e) {
      if (e.name === 'NotFoundError') throw new Error('No pedal chosen. Turn on SYSTEM > BLUETOOTH on the GP-5, then try again.');
      throw e;
    }
    return BlePedal.attach(device);
  }

  /** The MIDI characteristic of a device already chosen, notifications on (no chooser). */
  static async open(device) {
    const server = await device.gatt.connect();
    const service = await server.getPrimaryService(BLE_MIDI_SERVICE);
    const io = await service.getCharacteristic(BLE_MIDI_IO);
    await io.startNotifications();
    return io;
  }

  /** Connect (or connect again, no chooser) to a device already chosen. */
  static async attach(device) {
    let io;
    try { io = await BlePedal.open(device); }
    catch {   // a first GATT connection often fails, above all on Android: once more
      device.gatt.disconnect();
      await sleep(600);
      try { io = await BlePedal.open(device); } catch (e) { device.gatt.disconnect(); throw e; }
    }
    return new BlePedal(device, io);
  }

  constructor(device, io) {
    let open = true, closed = false, queue = Promise.resolve();
    const inp = { onmidimessage: null };
    let decode = bleDecoder(data => inp.onmidimessage?.({ data }));
    const write = async packet => {
      for (let i = 0; ; i++) {
        try {
          if (io.writeValueWithoutResponse) await io.writeValueWithoutResponse(packet);
          else await io.writeValue(packet);
          return;
        } catch (e) {
          if (!open || i + 1 >= WRITE_TRIES) throw e;
          this.writeRetries = (this.writeRetries || 0) + 1;
          await sleep(WRITE_PAUSE * (i + 1));
        }
      }
    };
    const out = {
      name: device.name || 'Frost',
      // Messages are written one after another, so their packets never interleave.
      send(message) {
        const packets = encodeBle(message, Math.floor(performance.now()) & 0x1fff);
        queue = queue.then(async () => {
          for (const packet of packets) {
            if (!open) return;
            await write(packet);
          }
        }).catch(() => {});   // the ask times out and is retried
      },
    };
    super(out, inp);
    this.device = device;
    this.readTimeout = 2000;
    this.read = 0;           // index into READS: the flash piece size in use on this connection
    this.misses = 0;         // pieces in a row whose reply went missing at that size
    this.reconnects = 0;     // links reopened by themselves
    this.drops = 0;          // links that dropped (a reply lost to a drop says nothing about the piece size)
    const notified = e => { const v = e.target.value; decode(new Uint8Array(v.buffer, v.byteOffset, v.byteLength)); };
    const bind = c => { io = c; io.addEventListener('characteristicvaluechanged', notified); };
    const gone = async () => {
      if (closed || !open) return;
      open = false; this.drops++;
      io.removeEventListener('characteristicvaluechanged', notified);
      this.onreconnecting?.();
      for (const pause of RECONNECT) {
        await sleep(pause);
        if (closed) return;
        try {
          const c = await BlePedal.open(device);
          if (closed) { device.gatt.disconnect(); return; }
          decode = bleDecoder(data => inp.onmidimessage?.({ data }));   // a message cut by the drop is forgotten
          bind(c); open = true; this.reconnects++;
          this.onresumed?.();
          return;
        } catch { device.gatt.disconnect(); }
      }
      if (!closed) this.onlost?.();
    };
    bind(io);
    device.addEventListener('gattserverdisconnected', gone);
    this.release = () => {
      open = false; closed = true;
      io.removeEventListener('characteristicvaluechanged', notified);
      device.removeEventListener('gattserverdisconnected', gone);
      device.gatt.disconnect();
    };
  }

  /** Flash bytes per reply now: READS[this.read]. */
  get readSize() { return READS[this.read]; }

  /** BLE is slower than USB and drops replies more easily: one request at a time,
   *  at least 4 s for a reply, and flash reads in small, repeated pieces. */
  ask(payload, timeout = 1500) {
    const turn = (this.turn || Promise.resolve()).then(() =>
      payload[0] === 0x7e && payload[1] === 0x05 ? this.readFlash(payload) : super.ask(payload, Math.max(timeout, 4000)));
    this.turn = turn.catch(() => {});
    return turn;
  }

  /** 7E 05 addr(4) n -> 7E 05 01 data. A reply has no address in it, so a lost one is simply asked again.
   *  The piece size starts at READS[0]; two missing replies in a row move it down one step for good. */
  async readFlash(payload) {
    if (this.flashSyncError) throw this.flashSyncError;
    const [, , a, b, c, d, n] = payload, start = (a | (b << 8) | (c << 16) | (d << 24)) >>> 0, out = [0x7e, 0x05, 1];
    for (let o = 0; o < n;) {
      const size = this.readSize, at = start + o, k = Math.min(size, n - o);
      const request = [0x7e, 0x05, at & 255, (at >>> 8) & 255, (at >>> 16) & 255, (at >>> 24) & 255, k];
      let r = null, smaller = false, asked = 0;
      for (let i = 0; i < 4 && !(r && r.length === 3 + k); i++) {
        const drops = this.drops;
        asked++; r = await super.ask(request, this.readTimeout);
        if (r && r.length === 3 + k) { this.misses = 0; break; }
        if (drops === this.drops && ++this.misses >= 2 && this.read < READS.length - 1) { this.read++; this.misses = 0; smaller = true; break; }
      }
      // Asked more than once: the answer to the other ask may still be on its way, and a reply carries no
      // address, so the next piece would take it for its own and every read after it would be one piece
      // behind (wrong headers and checksums: the page then saw an empty preset list). Wait for it to pass.
      if (asked > 1) await this.settle();
      if (smaller) continue;   // the same address again, in the smaller size
      if (!r || r.length !== 3 + k || r[2] !== 1) return r;
      out.push(...r.subarray(3));
      o += k;
    }
    return Uint8Array.from(out);
  }

  /** The link keeps the pedal's replies in order: once the answer to a question asked now has come, every
   *  older reply has come too, and a flash read nobody waits for any longer has been dropped. */
  async settle() {
    const reply = await super.ask([0x7e, 0x0d], Math.max(this.readTimeout, 1000));
    if (reply && reply.length >= 7 && reply[2] === 1) return reply;
    // A queued transfer could still consume the duplicate. Require a fresh connection.
    this.flashSyncError = new Error('Bluetooth flash synchronization failed. Reconnect the pedal and try again.');
    throw this.flashSyncError;
  }

  close() { super.close(); this.release?.(); this.release = null; }
}
