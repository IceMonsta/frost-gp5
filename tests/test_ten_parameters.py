"""Exercise ten controls through MIDI, the editor queue, flash."""
import ctypes as ct
import os
import struct
import unittest
import test_live_host as live
from host import ROOT, build


class TenParameterTests(unittest.TestCase):
    setUp = live.LiveHostTests.setUp
    settle = live.LiveHostTests.settle
    host = live.LiveHostTests.host
    chain = live.LiveHostTests.chain

    @classmethod
    def setUpClass(cls):
        cls.c = ct.CDLL(str(build(ROOT/('build/ten_parameters.dll' if os.name == 'nt' else 'build/ten_parameters.so'), ROOT/'tests/slot_editor_host.c',
                                 includes=[ROOT/'tests/stubs'])))
        cls.c.ge_actual_value.restype = ct.c_float
        cls.c.ge_store_name.restype = ct.c_char_p

    def slot(self, s):
        r = self.host([0x7e, 0x14, s])
        self.assertEqual(len(r), 28)
        self.assertEqual(r[7], 10)
        return list(struct.unpack_from('<10h', r, 8))

    def cc(self, n, value):
        self.c.ge_midi(11, 0xb0, n, value)

    def clear(self):
        for s in range(9):
            self.assertEqual(self.host([0x7e, 0x17, s, 255])[2], 1)
            self.settle()

    def test_all_nine_addresses_reach_parameters_nine_and_ten(self):
        self.clear()
        for s in range(9):
            self.assertEqual(self.host([0x7e, 0x17, s, 31])[2], 1)
            self.settle()
            self.assertEqual(self.slot(s)[8:], [0, 0])
            for value, expected in ((0, -150), (127, 150)):
                self.cc((s+1)*10+8, value)
                self.cc((s+1)*10+9, value)
                self.settle()
                self.assertEqual(self.slot(s)[8:], [expected, expected])
                self.assertEqual(self.c.ge_actual_value(s, 9), expected/10)
            self.cc(s+1, 0); self.settle()
            self.assertEqual(self.c.ge_actual_enabled(s), 0)
            self.cc(s+1, 127); self.settle()
            self.assertEqual(self.c.ge_actual_enabled(s), 1)
            self.assertEqual(self.host([0x7e, 0x17, s, 255])[2], 1)
            self.settle()

    def test_address_example_and_visible_order(self):
        self.clear()
        self.host([0x7e, 0x17, 8, 31]); self.settle()
        self.host([0x7e, 0x1f, 0, 8, 1, 2, 3, 4, 5, 6, 7]); self.settle()
        self.cc(22, 127); self.settle()  # Block 2, parameter 3.
        self.assertEqual(self.slot(8)[2], 150)
        self.cc(29, 0); self.settle()
        self.assertEqual(self.slot(8)[9], -150)
        self.cc(2, 0); self.settle()
        self.assertEqual(self.c.ge_actual_enabled(8), 0)

    def test_expression_and_flash_round_trip(self):
        self.clear()
        self.host([0x7e, 0x17, 0, 31]); self.settle()
        self.cc(102, 0); self.cc(103, 9); self.cc(101, 127); self.settle()
        self.assertEqual(self.slot(0)[9], 150)
        self.cc(18, 0); self.settle()
        self.assertEqual(self.host([0x7e, 0x20, 59, *b'TEN CONTROLS'])[2], 1)
        self.settle()
        rec = (ct.c_uint8*512)()
        self.assertEqual(self.c.ge_preset_record(59, rec), 436)
        self.assertEqual(rec[2], 4)
        self.assertEqual(struct.unpack_from('<2f', bytes(rec), 32+4+8*4), (-15., 15.))
        self.c.ge_reboot(); self.settle()
        self.c.ge_midi(12, 0xc0, 101, 0); self.settle()  # Next stored preset.
        self.c.ge_midi(12, 0xc0, 59, 0); self.settle()
        self.assertEqual(self.slot(0)[8:], [-150, 150])
        self.assertEqual(self.c.ge_store_name(59), b'TEN CONTROLS')

    def test_large_ten_parameter_preset_falls_back_to_compact_transfer(self):
        self.clear()
        for s in range(9):
            self.assertEqual(self.host([0x7e, 0x17, s, 31])[2], 1)
            self.settle()
            for p in range(10): self.assertEqual(self.c.ge_queue(s, p, 5), 1)
            self.settle()
        self.assertEqual(self.host([0x7e, 0x20, 10, *b'FULL CHAIN'])[2], 1)
        self.settle(1000)
        self.cc(19, 0); self.settle()
        self.assertEqual(self.c.ge_flash_load(10), 1)
        # 43-byte header + 90 five-byte floats = 493.
        # The 400-byte quick frame cannot carry this losslessly.
        self.assertEqual(self.c.ge_preset_state(), 1)  # PRESET_DISCOVER
        self.settle(1500)
        self.assertEqual(self.c.ge_preset_error(), 0)
        for s in range(9): self.assertEqual(self.slot(s), [5]*10)

