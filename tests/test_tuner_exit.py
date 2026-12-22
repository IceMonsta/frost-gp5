"""Leaving the tuner, through the real controller and DSP code (tests/slot_editor_host.c), and the footswitch
with FOOT=LATCH (2026-12-16).

The tuner mutes the output, skips the chain and borrows the delay ring as its buffer. On the way out:
- the ring holds tuner data, not audio: it is cleared and every block that uses it starts again (the delays,
  SHIMMER, FREEZE, VERBITY2, TAPESTOP, HAVOC...), or they played that data back as a loud noise;
- every other block starts again from silence too: the chain stood still while tuning, so its reverb tails,
  gates and compressors were frozen where the tuner found them and came back after a 3 ms fade;
- the input level goes straight back to the volume pedal's (the tuner listens at full level).
A long footswitch press on FREEZE or a momentary effect with FOOT=LATCH toggles its HOLD and never opens the tuner.
This build has no line output; tests/test_tuner_exit_audio.py measures the sound."""
import ctypes as ct,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
import settings_nav
CHAIN,TUNER=0,14
GATE,EQ,DELAY,SHIMMER,FREEZE,VERBITY2,STUTTER,TAPESTOP,RICOCHET,HAVOC=1,2,5,68,70,73,91,92,97,99
TUNER_COMMAND,START,STOP=0x7f4b,1,2
class TunerExit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/tuner_exit.dll' if os.name=='nt' else 'build/tuner_exit.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        c.ge_input_gain.restype=ct.c_float;c.ge_actual_value.restype=ct.c_float
        c.ge_queue.argtypes=[ct.c_uint,ct.c_uint,ct.c_int];c.ge_wire.argtypes=[ct.c_uint,ct.c_char_p,ct.c_uint]
    def setUp(self):self.c.ge_init();self.settle()
    def settle(self):
        for _ in range(300):
            self.c.ge_pump(1);self.c.ge_tick_draw()
            if self.c.ge_ready():return
        self.fail('editor did not settle')
    def put(self,slot,type,on=1):
        self.assertEqual(self.c.ge_type_change(slot,type),1);self.settle()
        if on:self.assertEqual(self.c.ge_enable(slot,1),1);self.settle()
    def select(self,slot):
        while self.c.ge_selected()!=slot:self.c.ge_turn(1)
    def tuner(self,op):
        """The controller's START / STOP straight to the DSP, so nothing runs between the command and the check."""
        self.assertEqual(self.c.ge_wire(TUNER_COMMAND,bytes([0x4b,0x7f,16,0])+struct.pack('<III',1,0x5151,op),16),1)
    # --- editing while the tuner is open
    def test_effects_change_and_move_while_tuning(self):
        """The website may change or move effects with the tuner open. The chain stands still then, so the route's
        fade never finished and every later edit was refused as busy until the tuner closed."""
        c=self.c;out=ct.create_string_buffer(64)
        self.put(4,EQ);self.select(0);c.ge_foot_hold();c.ge_pump(60)
        for type in (DELAY,SHIMMER,EQ):                                                 # one after another
            self.assertEqual(c.ge_type_change(4,type),1,type);self.settle()
            self.assertEqual((c.ge_actual_type(4),c.ge_transition()),(type,0))
        order=[c.ge_order(i) for i in range(9)];order[0],order[1]=order[1],order[0]
        self.assertEqual(c.ge_host(bytes([0x7e,0x1f,*order]),11,out),3);self.assertEqual(out.raw[2],1);self.settle()
        self.assertEqual([c.ge_actual_order(i) for i in range(9)],order)
        self.assertEqual(c.ge_enable(4,0),1);self.settle();self.assertEqual(c.ge_actual_enabled(4),0)
        self.assertEqual((c.ge_view(),c.ge_tuner(3)),(TUNER,1))                         # still tuning, still muted
        self.assertEqual(c.ge_out_peak(50),0)
        c.ge_foot();c.ge_pump(60);self.settle()
        self.assertEqual((c.ge_view(),c.ge_tuner(3),c.ge_transition(),c.ge_faults()),(CHAIN,0,0,0))
        self.assertEqual(c.ge_actual_type(4),EQ)
    # --- DSP: what the chain plays after the tuner
    def test_the_tuners_buffer_is_cleared(self):
        """The ring the tuner wrote into is all zeros once it closes (what the chain then plays with real
        audio: tests/test_tuner_exit_audio.py; this build has no line output to measure)."""
        c=self.c
        for t in (DELAY,SHIMMER,FREEZE,VERBITY2,TAPESTOP,HAVOC):
            with self.subTest(type=t):
                c.ge_init();self.settle();self.put(4,t);c.ge_audio(400)
                self.tuner(START);c.ge_audio(200)
                self.assertGreater(c.ge_ring_words(),1000)                  # the tuner wrote its floats into the ring
                self.tuner(STOP);self.assertEqual(c.ge_ring_words(),0)      # cleared on the way out
                c.ge_audio(800);self.assertEqual(c.ge_faults(),0)
    def test_the_chain_starts_again_from_silence(self):
        c=self.c;c.ge_audio(400)
        self.assertEqual(c.ge_type(GATE),GATE);self.assertEqual(c.ge_state_fresh(1),0)   # the gate has followed the input
        self.tuner(START);c.ge_audio(100);self.assertEqual(c.ge_state_fresh(1),0)       # frozen while tuning
        self.tuner(STOP)
        for slot in range(9):
            if c.ge_state_fresh(slot)!=-1:self.assertEqual(c.ge_state_fresh(slot),1,slot)
        self.assertEqual(c.ge_transition(),2)                                           # and the chain fades in (FROST_ROUTE_IN)
    def test_the_volume_pedal_holds_on_the_way_out(self):
        c=self.c;c.ge_dsp_expression_volume(0);c.ge_audio(200)
        self.assertLess(c.ge_input_gain(),1e-4)
        self.tuner(START);c.ge_audio(200);self.assertAlmostEqual(c.ge_input_gain(),1.0,places=4)   # the tuner hears all of it
        self.tuner(STOP);self.assertLess(c.ge_input_gain(),1e-4)                                     # heel: silent at once
        c.ge_audio(1);self.assertLess(c.ge_input_gain(),1e-4)
        c.ge_dsp_expression_volume(127);c.ge_audio(200);self.assertAlmostEqual(c.ge_input_gain(),1.0,places=4)
        self.tuner(START);c.ge_audio(50);self.tuner(STOP);self.assertAlmostEqual(c.ge_input_gain(),1.0,places=4)
    def test_through_the_footswitch(self):
        """The whole path: a hold opens the tuner on an ordinary block, a press closes it and the ring is clean."""
        c=self.c;self.put(4,SHIMMER);c.ge_audio(400)
        self.select(0);c.ge_foot_hold();self.assertEqual(c.ge_view(),TUNER)
        for _ in range(100):c.ge_pump(1);c.ge_tick_draw()
        self.assertEqual(c.ge_tuner(3),1);self.assertGreater(c.ge_ring_words(),1000)
        c.ge_foot();self.assertEqual(c.ge_view(),CHAIN)
        for _ in range(20):c.ge_tick();c.ge_tick_draw()
        self.assertEqual(c.ge_tuner(3),0);self.assertEqual(c.ge_ring_words(),0)
    # --- controller: FOOT=LATCH owns the footswitch
    def test_latch_long_press_toggles_hold_and_never_opens_the_tuner(self):
        c=self.c
        for t,hold in ((STUTTER,0),(TAPESTOP,0),(RICOCHET,4),(HAVOC,4),(FREEZE,0)):
            with self.subTest(type=t):
                c.ge_init();self.settle();self.put(4,t,on=0);self.select(4)
                self.assertEqual(c.ge_queue(4,5,1),1);self.settle()                    # FOOT=LATCH
                c.ge_foot_hold();self.settle()
                self.assertEqual(c.ge_view(),CHAIN)
                self.assertEqual((c.ge_actual_value(4,hold),c.ge_actual_enabled(4)),(1.,1))   # HOLD on, block switched on
                c.ge_foot_edge(1,50);c.ge_advance(3000);c.ge_tick_draw();self.settle()      # a very long press: still no tuner
                self.assertEqual(c.ge_view(),CHAIN);self.assertEqual(c.ge_actual_value(4,hold),1.)
                c.ge_foot_edge(0,40);self.settle();self.assertEqual(c.ge_actual_value(4,hold),0.)   # its release lets go
                c.ge_foot();self.settle();self.assertEqual(c.ge_actual_value(4,hold),1.)    # a tap as before
                self.assertEqual(c.ge_tuner(3),0)
    def test_latch_long_press_does_not_step_back_either(self):
        c=self.c
        for i in (1,3):self.assertEqual(c.ge_flash_save(i),1);self.settle()
        c.ge_long_press();settings_nav.set_value(c,settings_nav.HOLD,1);settings_nav.leave(c);self.settle()   # HOLD = BACK
        self.assertEqual(c.ge_flash_load(3),1);self.settle()
        self.put(4,STUTTER,on=0);self.select(4);self.assertEqual(c.ge_queue(4,5,1),1);self.settle()
        c.ge_foot_hold();self.settle()
        self.assertEqual(c.ge_current_preset(),3);self.assertEqual(c.ge_actual_value(4,0),1.)
    def test_moment_and_other_blocks_keep_their_behaviour(self):
        c=self.c;self.put(4,STUTTER,on=0);self.select(4)
        self.assertEqual(c.ge_value(4,5),2)                                             # momentary effects start on MOMENT
        c.ge_foot_edge(1,50);c.ge_advance(3000);c.ge_tick_draw();self.settle()
        self.assertEqual((c.ge_view(),c.ge_actual_value(4,0)),(CHAIN,1.))               # held: HOLD on, no tuner
        c.ge_foot_edge(0,40);self.settle();self.assertEqual(c.ge_actual_value(4,0),0.)
        self.assertEqual(c.ge_queue(4,5,0),1);self.settle()                            # FOOT=BYPASS: an ordinary block
        c.ge_foot_hold();self.assertEqual(c.ge_view(),TUNER);c.ge_foot();self.assertEqual(c.ge_view(),CHAIN)
        self.assertEqual(c.ge_queue(4,5,1),1);self.settle();self.select(0)             # LATCH, another block selected
        c.ge_foot_hold();self.assertEqual(c.ge_view(),TUNER);c.ge_foot()
if __name__=='__main__':unittest.main()
