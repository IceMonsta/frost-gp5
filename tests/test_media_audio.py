"""Native media routing tests. No USB/radio timing or physical qualification."""
import ctypes as ct
from pathlib import Path
import struct
import subprocess
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build

@unittest.skipUnless(sys.platform=="linux","maps the pedal's addresses")
class MediaOutputTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        try:
            cls.c=ct.CDLL(str(build(ROOT/'build/media_output.so',
                ROOT/'tests/media_audio_host.c',includes=[ROOT/'tests/stubs'],flags=['-std=gnu99'])))
        except subprocess.CalledProcessError as exc:raise RuntimeError(exc.stderr) from exc
        cls.c.media_render.argtypes=[ct.c_float,ct.c_float,ct.c_uint,ct.c_uint,ct.c_uint,ct.c_uint]
        cls.c.media_recorded.restype=ct.c_uint
        cls.c.media_render_dry.argtypes=[ct.c_float,ct.c_float,ct.c_int,ct.c_int,ct.c_uint]
        cls.c.protocol_send.argtypes=[ct.c_uint32,ct.POINTER(ct.c_uint8),ct.c_uint]
        if not cls.c.media_map():raise unittest.SkipTest('something else uses the pedal\'s addresses here')
    def setUp(self):self.c.line_init()
    def render(self,l=.25,r=-.5,play=0,off=0,valid=1,volume=65536,n=1):
        for _ in range(n):self.c.media_render(l,r,play,off,valid,volume)
    def test_recording_does_not_modify_an_inflight_dma_frame(self):
        self.c.media_dma_sentinel();self.render()
        self.assertEqual(self.c.media_dma_untouched(),1)
        self.assertEqual(self.c.media_recorded(63),0xc0002000)
    def test_recording_is_stereo_before_master_and_excludes_usb_playback(self):
        self.render(play=0x20004000,volume=0)
        self.assertEqual(self.c.media_recorded(0),0xc0002000)
        self.assertEqual(self.c.media_recorded(63),0xc0002000)
        self.assertEqual(self.c.line_sample(63),0)
        self.render(play=0x20004000,n=260)
        self.assertAlmostEqual(self.c.line_sample(63)/2**31,.75,places=6)
        self.assertAlmostEqual(self.c.media_right(63)/2**31,-.25,places=6)
        self.assertEqual(self.c.media_recorded(63),0xc0002000)
    def mode(self,flags):
        p=struct.pack('<HH6I',0x7f4a,28,1,77,1,0,0,flags);self.c.protocol_send(0x7f4a,(ct.c_uint8*len(p))(*p),len(p))
        return struct.unpack('<I',bytes(self.c.protocol_reply(i) for i in range(12,16)))[0]
    def recorded(self,i):return struct.unpack('<hh',struct.pack('<I',self.c.media_recorded(i)))
    def test_wet_dry_recording_is_mono_effects_left_and_the_input_block_right(self):
        a,b=0x20000000,-0x10000000   # the differential input: a/2 - b/2
        for half in (0,1):
            for flags,l,r,wet in ((8,.25,.25,.25),(9,.5,-.25,.125),(12,.25,-.25,.25)):   # mono, stereo, balanced
                self.assertEqual(self.mode(flags),0)
                self.c.media_render_dry(l,r,a,b,half)
                for i in (0,1,63):
                    self.assertEqual(self.recorded(i),(int(wet*32768),((a+i*65536)//2-b//2)>>16),(half,flags,i))
        self.assertEqual(self.mode(0),0);self.c.media_render_dry(.5,-.25,a,b,0)
        self.assertEqual(self.recorded(63),(16384,-8192))   # STEREO: the outputs, as before
        self.assertEqual(self.mode(16),10)                  # unknown flag bits rejected
    def test_balanced_recording_does_not_cancel_in_mono(self):
        self.assertEqual(self.mode(4),0);self.render(l=.25,r=-.25)
        self.assertEqual(self.recorded(63),(8192,8192))
        self.render(l=float('nan'));self.assertEqual(self.recorded(63),(0,0))
    def test_direct_off_keeps_recording_and_playback_and_invalid_frame_restores_direct(self):
        self.render(off=1,play=0x20004000,n=260)
        self.assertAlmostEqual(self.c.line_sample(63)/2**31,.5,places=6)
        self.assertEqual(self.c.media_recorded(63),0xc0002000)
        self.render(off=1,play=0x20004000,valid=0)
        self.assertAlmostEqual(self.c.line_sample(63)/2**31,.25,places=6)
    def test_valid_chain_headroom_plus_playback_does_not_latch(self):
        self.render(l=16,r=-16,play=0x80007fff,volume=0)
        self.assertEqual(self.c.line_value(1),0)
    def test_recording_saturates_headroom_without_invalid_conversions(self):
        self.render(l=4,r=-4)
        self.assertEqual(self.c.media_recorded(63),0x80007fff)
        self.assertEqual(self.c.line_value(1),0)
        self.render(l=float('nan'))
        self.assertNotEqual(self.c.line_value(1),0)
        self.assertTrue(all(self.c.media_recorded(i)==0 and self.c.line_sample(i)==0 for i in range(64)))

if __name__=='__main__':unittest.main()
