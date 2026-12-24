"""Leaving the tuner with real audio through the pedal's line build (tests/line_editor_host.c: real ADC input
path, chain, master stage), 2026-12-16.

A user still reported a loud burst ("like a gun") and static when coming back from the tuner to a preset with
FREEZE, SHIMMER or VERBITY2. With a guitar-like signal playing through those blocks (FREEZE also with its pad
held), these tests enter the tuner, tune for a moment and come back:
- while tuning the pedal is silent;
- the chain never plays the tuner's buffer back: after the tuner it is no louder than as a fresh preset or before
  the tuner (frost-screen
  20261214 played up to 4-5 times the level, for 75 ms to seconds);
- whatever the chain plays first comes back under the master output's ramp from silence (~370 ms), so even an
  unforeseen burst could not come back at full level at once."""
import ctypes as ct,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
DELAY,SHIMMER,FREEZE,VERBITY2=5,68,70,73
TUNER_COMMAND,START,STOP=0x7f4b,1,2
AMP,HZ=0.3,110.0
class TunerExitAudio(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/tuner_exit_audio.dll' if os.name=='nt' else 'build/tuner_exit_audio.so'),ROOT/'tests/line_editor_host.c',includes=[ROOT/'tests/stubs'])))
        c.ge_play.restype=ct.c_float;c.ge_play.argtypes=[ct.c_uint,ct.c_float,ct.c_float,ct.c_uint]
        c.ge_queue.argtypes=[ct.c_uint,ct.c_uint,ct.c_int];c.ge_wire.argtypes=[ct.c_uint,ct.c_char_p,ct.c_uint]
    def settle(self):
        for _ in range(300):
            self.c.ge_pump(1);self.c.ge_tick_draw()
            if self.c.ge_ready():return
        self.fail('editor did not settle')
    def tuner(self,op):
        self.assertEqual(self.c.ge_wire(TUNER_COMMAND,bytes([0x4b,0x7f,16,0])+struct.pack('<III',1,0x5151,op),16),1)
    def play(self,blocks,master):return [self.c.ge_play(1,AMP,HZ,master) for _ in range(blocks)]
    def chain(self,type,hold=0,master=0):
        c=self.c;c.ge_init();self.settle()
        self.assertEqual(c.ge_type_change(4,type),1);self.settle()
        self.assertEqual(c.ge_enable(4,1),1);self.settle()
        if hold:self.assertEqual(c.ge_queue(4,0,1),1);self.settle()     # FREEZE: HOLD ON, the pad keeps playing
        return max(self.play(1400,master))                              # ~2 s from a fresh start: tails full, output open
    CASES=((FREEZE,0),(FREEZE,1),(SHIMMER,0),(VERBITY2,0),(DELAY,0))
    def test_the_chain_is_no_louder_after_the_tuner(self):
        c=self.c
        for type,hold in self.CASES:
            with self.subTest(type=type,hold=hold):
                fresh=self.chain(type,hold);before=max(fresh,max(self.play(400,0)));self.assertGreater(before,0.05)
                self.tuner(START);self.assertEqual(max(self.play(200,0)),0.0)        # muted while tuning
                self.tuner(STOP);after=self.play(2000,0)
                self.assertLess(max(after),1.25*before,(before,max(after),after.index(max(after))))
                self.assertEqual((c.ge_faults(),c.ge_line_flags()),(0,0))
    def test_the_output_comes_back_from_silence(self):
        c=self.c
        for type,hold in self.CASES:
            with self.subTest(type=type,hold=hold):
                fresh=self.chain(type,hold,1);before=max(fresh,max(self.play(400,1)));self.assertGreater(before,0.05)
                self.tuner(START);self.assertEqual(max(self.play(200,1)),0.0)
                self.tuner(STOP);self.assertEqual(c.ge_line_gain(),0)
                after=self.play(800,1)
                self.assertLess(max(after[:10]),0.1*before,after[:10])              # first ~15 ms: under -20 dB
                self.assertLess(max(after),1.1*before)
                self.assertGreater(max(after[-100:]),0.5*before)                    # and it does come back
                self.assertEqual(c.ge_line_gain(),65536)
    def test_again_and_again(self):
        """Quick in and out, five times, with the FREEZE pad held: nothing builds up."""
        fresh=self.chain(FREEZE,1);before=max(fresh,max(self.play(400,0)))
        for _ in range(5):
            self.tuner(START);self.play(30,0);self.tuner(STOP)
            self.assertLess(max(self.play(150,0)),1.25*before)
    def test_through_the_footswitch(self):
        """The real controller path: a hold opens the tuner on another block, a tap closes it."""
        c=self.c;fresh=self.chain(SHIMMER,0,1);before=max(fresh,max(self.play(400,1)))
        while c.ge_selected()!=0:c.ge_turn(1)
        c.ge_foot_hold();self.assertEqual(c.ge_view(),14)
        for _ in range(60):c.ge_tick();c.ge_tick_draw();c.ge_play(1,AMP,HZ,1)
        self.assertEqual(c.ge_tuner(3),1);self.assertEqual(max(self.play(50,1)),0.0)
        c.ge_foot();self.assertEqual(c.ge_view(),0)
        out=[]
        for _ in range(40):c.ge_tick();c.ge_tick_draw();out.append(c.ge_play(1,AMP,HZ,1))
        self.assertEqual(c.ge_tuner(3),0)
        out+=self.play(800,1)
        self.assertLess(max(out),1.1*before);self.assertGreater(max(out[-100:]),0.5*before)
    def test_a_preset_loaded_while_tuning(self):
        """Silent while it loads, no louder afterwards than loaded without the tuner, and it does come back."""
        c=self.c;presets=(DELAY,SHIMMER,FREEZE,VERBITY2)
        def run(n):
            top=0.0
            for _ in range(n):c.ge_advance(6);c.ge_tick();c.ge_tick_draw();top=max(top,c.ge_play(4,AMP,HZ,0))
            return top
        def load(p):c.ge_midi(12,0xc0,p,0)
        c.ge_init();self.settle()
        for p,type in enumerate(presets):
            self.assertEqual(c.ge_type_change(4,type),1);self.settle();self.assertEqual(c.ge_enable(4,1),1);self.settle()
            self.assertEqual(c.ge_flash_save(p),1);self.settle()
        load(3);run(400)                                                      # from the hand-made chain to a preset
        for p,type in enumerate(presets):
            with self.subTest(type=type):
                load(p);fresh=run(1200);self.assertEqual(c.ge_current_preset(),p);self.assertGreater(fresh,0.05)
                load((p+1)%4);run(400)
                c.ge_midi(11,0xb0,105,127);run(100);self.assertEqual(c.ge_tuner(3),1)
                load(p);self.assertEqual(run(300),0.0)
                self.assertEqual((c.ge_current_preset(),c.ge_actual_type(4),c.ge_tuner(3)),(p,type,1))
                c.ge_midi(11,0xb0,105,0);run(5);after=run(1200)
                self.assertLess(after,1.25*fresh);self.assertGreater(after,0.5*fresh)
                self.assertEqual((c.ge_tuner(3),c.ge_faults(),c.ge_line_flags()),(0,0,0))
if __name__=='__main__':unittest.main()
