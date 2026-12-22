"""tools/native_nam_files.py against a simulated pedal: every interrupted write keeps a valid file."""
import struct
import sys
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import native_nam_files as files


class PowerCut(Exception):
    pass


class SimulatedPedal:
    def __init__(self):
        self.flash, self.power, self.scans, self.values = bytearray(b"\xff" * 0x200000), None, 0, [0, 0, 3, 0, 1]
        self.flash[0x13F000:0x190000] = self.presets = bytes(i * 7 & 255 for i in range(0x51000))

    def ask(self, payload):
        payload = bytes(payload)
        code = payload[1]
        address = struct.unpack_from("<I", payload, 2)[0] if len(payload) >= 6 else 0
        if code == 0x0D:
            return bytes((0x7E, 0x0D, 1, 1, 2, 0)) + b"frost-native\0"
        if code == 0x11:
            return bytes((0x7E, 0x11, 5)) + struct.pack("<5H", *self.values)
        if code == 0x05:
            return bytes((0x7E, 0x05, 1)) + self.flash[address:address + payload[6]]
        if code in (7, 8):
            if self.power is not None:
                if not self.power:
                    raise PowerCut
                self.power -= 1
            if not files.BASE <= address < files.END:
                return bytes((0x7E, code, 0))
            if code == 7:
                assert address % 0x1000 == 0
                self.flash[address:address + 0x1000] = b"\xff" * 0x1000
            else:
                assert len(payload) <= 62 and len(payload) % 4 == 2
                for i, value in enumerate(payload[6:]):
                    self.flash[address + i] &= value
            return bytes((0x7E, code, 1))
        if code == 0x0E:
            self.scans += 1
        return bytes((0x7E, code, 1))


def capture(seed):
    body = bytearray(struct.pack("<BBb", 23, 16, 0) + bytes(29)) + f"Amp {seed}".encode().ljust(24, b"\0")
    for kernel, dilation in files.LAYERS:
        body += struct.pack("<BBH", kernel, 0, dilation) + bytes([seed]) * (60 + (kernel * 18 + 3 & ~3))
    body += bytes(96)
    return b"A2R1" + struct.pack("<II", len(body) + 12, zlib.crc32(body)) + body


CAB = struct.pack("<4sIII512f", b"CAB1", 512, 48000, 0, 1.0, *[0.0] * 511)


class NativeNamFiles(unittest.TestCase):
    def setUp(self):
        self.pedal = SimulatedPedal()
        self.files = files.Pedal(self.pedal.ask)

    def held(self, kind, slot):
        (address, head), _ = self.files.banks(kind, slot)
        return head and (head[3], bytes(self.pedal.flash[address + 64:address + 64 + head[1]]))

    def test_every_slot(self):
        self.files.check_firmware()
        for slot in range(1, 31):
            self.files.add("nam", slot, capture(slot), f"Amp {slot}")
        for slot in range(1, 21):
            self.files.add("cab", slot, CAB, f"Cab {slot}")
        self.files.add("nam", 7, capture(99), "Näw amp with a very long name")
        self.assertEqual(self.held("nam", 7), ("N?w amp with a very long", capture(99)))
        self.assertEqual(self.held("nam", 30), ("Amp 30", capture(30)))
        self.files.remove("nam", 7)
        self.assertIsNone(self.held("nam", 7))
        self.assertEqual(self.held("cab", 20), ("Cab 20", CAB))
        self.assertEqual(bytes(self.pedal.flash[0x13F000:0x190000]), self.pedal.presets)
        self.assertEqual(bytes(self.pedal.flash[:files.BASE]), b"\xff" * files.BASE)
        for kind, slot in (("nam", 0), ("nam", 31), ("cab", 21)):
            with self.assertRaises(ValueError):
                self.files.add(kind, slot, CAB, "x")

    def test_power_cut_at_every_step(self):
        self.files.add("nam", 2, capture(1), "Old")
        for step in range(1000):
            before = bytes(self.pedal.flash)
            self.pedal.power = step
            try:
                self.files.add("nam", 2, capture(2), "New")
                break
            except PowerCut:
                self.assertEqual(self.held("nam", 2), ("Old", capture(1)))
            finally:
                self.pedal.power = None
            self.pedal.flash[:] = before
        self.assertGreater(step, 80)
        self.assertEqual(self.held("nam", 2), ("New", capture(2)))
        for step in range(3):                            # an interrupted removal never brings the old file back
            before = bytes(self.pedal.flash)
            self.pedal.power = step
            with self.assertRaises(PowerCut):
                self.files.remove("nam", 2)
            self.pedal.power = None
            self.assertIn(self.held("nam", 2), (None, ("New", capture(2))))
            self.pedal.flash[:] = before

    def test_refusals(self):
        good = capture(3)
        self.assertEqual(files.check_capture(good), "Amp 3")
        other = bytearray(good)
        other[68] = 5
        other[8:12] = struct.pack("<I", zlib.crc32(other[12:]))
        for bad in (good[:-4], good[:200] + b"x" + good[201:], bytes(other), CAB):
            with self.assertRaises(ValueError):
                files.check_capture(bad)
        files.check_cab(CAB)
        for bad in (CAB[:-4], CAB[:16] + bytes(2048), CAB[:16] + struct.pack("<f", float("nan")) + CAB[20:], good):
            with self.assertRaises(ValueError):
                files.check_cab(bad)
        for address in (files.BASE - 0x1000, files.END, 0x13F000):
            with self.assertRaises(ValueError):
                self.files.write(7, address)
        self.pedal.values = []
        with self.assertRaises((RuntimeError, struct.error)):
            self.files.check_firmware()


if __name__ == "__main__":
    unittest.main()
