"""Your own captures and cabs on a pedal that runs the experimental native NAM image.

  python native_nam_files.py list
  python native_nam_files.py add nam 3 capture.a2r --name "My amp"
  python native_nam_files.py add cab 1 cabinet.cab
  python native_nam_files.py add nam 3 capture.nam --nam-loader <NAM-Loader checkout>
  python native_nam_files.py remove nam 3
  python native_nam_files.py select nam 3         (0 = the built-in file)

30 captures (.a2r, or .nam in the A2 format) and 20 cabs (512-tap .cab, or .wav). NAM-Loader's own tools convert .nam
and .wav files. A file is written beside the one it replaces and its header last, so an interrupted write leaves the
old file in place. Writing changes the pedal: run it only with its owner's approval. Sound may drop out meanwhile.
"""
import argparse
import math
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

# firmware/native_nam/nds32/storage.h
BASE, CABS, END, SECTOR, HEADER = 0x060000, 0x0D8000, 0x102000, 0x1000, 64
MAGIC, VERSION, NAME = 0x31464E46, 1, 24
KINDS = {"nam": (0, 30, BASE, 0x2000, 4608), "cab": (1, 20, CABS, 0x1000, 2064)}
LAYERS = [(6, d) for d in (1, 3, 7, 17, 41, 101, 239)] * 2 + [(15, 1), (15, 13)] + [(6, d) for d in (1, 3, 7, 17, 41, 101, 239)]
VALUE = {"nam": 0, "cab": 1}
VALUE_STATE = 3


def check_capture(data):
    """The A2-Lite shape the firmware accepts, or ValueError. Returns the capture's own name."""
    if not 68 <= len(data) <= 4608 or len(data) % 4 or data[:4] != b"A2R1":
        raise ValueError("not a NAM-Loader .a2r capture")
    if struct.unpack_from("<I", data, 4)[0] != len(data) or struct.unpack_from("<I", data, 8)[0] != zlib.crc32(data[12:]):
        raise ValueError("the capture file is damaged")
    if data[12] != len(LAYERS) or data[13] != 16 or not all(map(math.isfinite, struct.unpack_from("<ff", data, 36))):
        raise ValueError("only A2 captures with the A2-Lite part can run")
    offset = 68
    for kernel, dilation in LAYERS:
        if offset + 64 > len(data) or data[offset] != kernel or struct.unpack_from("<H", data, offset + 2)[0] != dilation:
            raise ValueError("only A2 captures with the A2-Lite part can run")
        offset += 64 + (kernel * 18 + 3 & ~3)
    return data[44:68].split(b"\0")[0].decode("utf-8", "replace")


def check_cab(data):
    if len(data) != 2064 or struct.unpack_from("<4sII", data) != (b"CAB1", 512, 48000):
        raise ValueError("expected a 512-tap CAB1 file at 48 kHz")
    taps = struct.unpack_from("<512f", data, 16)
    if not all(map(math.isfinite, taps)) or not 0 < sum(map(abs, taps)) <= 32:
        raise ValueError("the cab is silent, damaged or too loud")
    return ""


def header(kind, slot, sequence, name, data):
    code, slots = KINDS[kind][:2]
    if not 1 <= slot <= slots:
        raise ValueError(f"{kind} slots are 1 to {slots}")
    shown = "".join(c if " " <= c <= "~" else "?" for c in name.strip())[:NAME] or f"{kind.upper()} {slot}"
    head = struct.pack("<5I32s2I", MAGIC, sequence, code | slot << 8 | VERSION << 16, len(data), zlib.crc32(data),
                       shown.encode(), 0, 0)
    return head + struct.pack("<I", zlib.crc32(head))


def parse(kind, slot, head):
    """A valid header as (sequence, length, checksum, name), else None, as the pedal reads it."""
    code, _, _, _, most = KINDS[kind]
    magic, sequence, what, length, crc, name = struct.unpack_from("<5I32s", head)
    if (magic != MAGIC or zlib.crc32(head[:60]) != struct.unpack_from("<I", head, 60)[0] or not crc or length % 4
            or what != code | slot << 8 | VERSION << 16 or not 0 < length <= most):
        return None
    return sequence, length, crc, name.split(b"\0")[0].decode("ascii", "replace")


class Pedal:
    def __init__(self, ask, tries=4):
        self.once, self.tries = ask, tries

    def ask(self, payload):
        # Reads, erases and repeated identical writes are safe to ask again after a lost reply.
        for _ in range(self.tries):
            reply = self.once(payload)
            if reply is not None:
                return bytes(reply)
        raise RuntimeError("the pedal does not answer")

    def check_firmware(self):
        reply = self.ask([0x7E, 0x0D])
        if len(reply) < 7 or reply[2] != 1 or reply[6:].split(b"\0")[0] != b"frost-native" or self.values()[4:] != [VERSION]:
            raise RuntimeError("the pedal does not run a native NAM image with file storage")

    def values(self):
        reply = self.ask([0x7E, 0x11, 0, 0, 5])
        return list(struct.unpack_from(f"<{reply[2]}H", reply, 3))

    def read(self, address, size):
        data = b""
        while len(data) < size:
            count = min(64, size - len(data))
            reply = self.ask([0x7E, 0x05, *struct.pack("<I", address + len(data)), count])
            if len(reply) != 3 + count or reply[2] != 1:
                raise RuntimeError(f"read failed at {address + len(data):#x}")
            data += reply[3:]
        return data

    def write(self, code, address, data=b""):
        if not BASE <= address < END:
            raise ValueError(f"{address:#x} is outside the file storage")
        reply = self.ask([0x7E, code, *struct.pack("<I", address), *data])
        if len(reply) < 3 or reply[2] != 1:
            raise RuntimeError(f"the pedal refused to write at {address:#x}")

    def program(self, address, data):
        for offset in range(0, len(data), 56):
            self.write(0x08, address + offset, data[offset:offset + 56])

    def erase(self, kind, bank):
        for address in range(bank, bank + KINDS[kind][3], SECTOR):
            self.write(0x07, address)

    def banks(self, kind, slot):
        """Both banks of a slot as (address, header or None), the current file first."""
        _, slots, base, size, _ = KINDS[kind]
        if not 1 <= slot <= slots:
            raise ValueError(f"{kind} slots are 1 to {slots}")
        found = [(base + (2 * (slot - 1) + n) * size,) for n in range(2)]
        found = [(address, parse(kind, slot, self.read(address, HEADER))) for (address,) in found]
        return sorted(found, key=lambda bank: bank[1][0] if bank[1] else -1, reverse=True)

    def changed(self):
        self.ask([0x7E, 0x0E, *struct.pack("<I", MAGIC)])

    def add(self, kind, slot, data, name):
        (_, current), (spare, _) = self.banks(kind, slot)
        head = header(kind, slot, current[0] + 1 if current else 1, name, data)
        self.erase(kind, spare)
        self.program(spare + HEADER, data)
        if self.read(spare + HEADER, len(data)) != data:
            raise RuntimeError("the data did not read back; the slot still holds what it held before")
        self.program(spare + 8, head[8:])
        self.program(spare, head[:8])                    # valid from here on
        if self.read(spare, HEADER) != head:
            raise RuntimeError("the header did not read back; the slot still holds what it held before")
        self.changed()

    def remove(self, kind, slot):
        current, older = self.banks(kind, slot)
        for address, held in (older, current):           # the older file first: it must not come back
            if held:
                self.erase(kind, address)
        self.changed()

    def select(self, kind, slot):
        reply = self.ask([0x7E, 0x10, VALUE[kind], 0, *struct.pack("<I", slot)])
        if len(reply) < 3 or reply[2] != 1:
            raise RuntimeError(f"{kind} slot {slot} is empty")
        for _ in range(50):
            time.sleep(.1)
            state = self.values()[VALUE_STATE]
            if not state & 1:
                break
        if state & (1 | 2 << VALUE[kind]):
            raise RuntimeError("the pedal refused the file; the sound before it plays on")


def convert(kind, path, loader):
    data = Path(path).read_bytes()
    if Path(path).suffix.lower() in (".nam", ".wav"):
        if not loader:
            raise ValueError("converting .nam and .wav files needs --nam-loader")
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory) / ("file.a2r" if kind == "nam" else "file.cab")
            command = (["a2r_export.py", path, "synth", out] if kind == "nam" else ["make_cab.py", path, out, "--taps", "512"])
            subprocess.run([sys.executable, "-B", Path(loader) / "tools" / command[0], *command[1:]], check=True)
            data = out.read_bytes()
    return data, (check_capture if kind == "nam" else check_cab)(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("list")
    for command in ("add", "remove", "select"):
        sub = commands.add_parser(command)
        sub.add_argument("kind", choices=KINDS)
        sub.add_argument("slot", type=int)
        if command == "add":
            sub.add_argument("file", type=Path)
            sub.add_argument("--name", help="shown on the pedal, up to 24 characters")
            sub.add_argument("--nam-loader", type=Path)
    options = parser.parse_args()
    if options.command == "add":
        data, name = convert(options.kind, options.file, options.nam_loader)
        header(options.kind, options.slot, 1, "", data)  # a wrong slot fails before the pedal is touched
        name = options.name or name or options.file.stem
    import gp5_link                                      # OpenGP5's tools directory must be on PYTHONPATH
    link = gp5_link.open_link()
    time.sleep(.35)
    try:
        # The pedal erases between its audio blocks, which takes seconds under full load.
        pedal = Pedal(lambda payload: gp5_link.ask(link, payload, 10.0 if payload[1] == 0x07 else 1.0))
        pedal.check_firmware()
        if options.command == "list":
            values = pedal.values()
            for kind in KINDS:
                print(f"{kind.upper()}: {'built-in' if not values[VALUE[kind]] else values[VALUE[kind]]} selected")
                for slot in range(1, KINDS[kind][1] + 1):
                    held = pedal.banks(kind, slot)[0][1]
                    if held:
                        print(f"  {slot:2}  {held[3]}")
        elif options.command == "add":
            pedal.add(options.kind, options.slot, data, name)
            print(f"{options.kind} {options.slot}: {name}")
        else:
            getattr(pedal, options.command)(options.kind, options.slot)
            print("done")
    finally:
        link.close()


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError) as error:
        sys.exit(str(error))
