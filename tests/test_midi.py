"""MIDI through the real controller queue, DSP and simulated persistent storage."""
import ctypes as ct
import os
import struct
import subprocess
import shutil
import unittest
import test_live_host as live_tests
from test_live_host import ROOT,N
from host import build

class MidiTests(live_tests.LiveHostTests):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/midi_host'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        cls.c.ge_actual_value.restype=ct.c_float
    def cc(self, cc, value): self.c.ge_midi(11, 0xb0, cc, value)
    def pc(self, preset): self.c.ge_midi(12, 0xc0, preset, 0)
    def test_all_effect_parameters_reach_dsp_at_both_midi_endpoints(self):
        c=self.c;c.ge_to_dsp.argtypes=[ct.c_uint,ct.c_uint,ct.c_int];c.ge_to_dsp.restype=ct.c_float
        for slot in range(N):
            self.assertEqual(self.host([0x7e,0x17,slot,255])[2],1);self.settle(60)
        for effect in range(110):
            self.assertEqual(self.host([0x7e,0x17,0,effect])[2],1);self.settle(60)
            self.assertEqual(c.ge_actual_type(0),effect)
            for param in range(self.slot(0)['count']):
                for midi,field in ((0,0),(127,1)):
                    target=c.ge_human_meta(effect,param,field)
                    self.cc(10+param,midi);self.settle(40)
                    self.assertEqual(self.slot(0)['values'][param],target,(effect,param,midi))
                    self.assertAlmostEqual(c.ge_actual_value(0,param),c.ge_to_dsp(effect,param,target),places=4)
    def test_switches_expression_and_rapid_cc_coalesce(self):
        self.cc(1,0);self.settle();self.assertEqual(self.c.ge_actual_enabled(0),0)
        self.cc(1,127);self.settle();self.assertEqual(self.c.ge_actual_enabled(0),1)
        self.cc(102,0);self.cc(103,0)
        for value in range(128):self.cc(101,value)
        self.settle();self.assertEqual(self.slot(0)['values'][0],240)   # GAIN's maximum, +24 dB
        self.cc(100,0);self.assertEqual(self.c.ge_midi_volume(),0)
        self.cc(100,127);self.assertEqual(self.c.ge_midi_volume(),127)
    def test_direct_raw_values_and_expression_scaling(self):
        c=self.c;c.ge_to_dsp.argtypes=[ct.c_uint,ct.c_uint,ct.c_int];c.ge_to_dsp.restype=ct.c_float
        for slot in range(N):
            self.assertEqual(self.host([0x7e,0x17,slot,255])[2],1);self.settle(60)
        # Same input, deliberately different paths; positive minima, choices,
        # valid step rounding, signed ranges and large ranges all reach the DSP.
        cases = [
            (30,1,50,50,39), (30,1,64,64,50), (30,1,127,100,100),
            (19,3,2,2,0), (19,3,64,3,2),
            (54,0,0,2,2), (54,0,8,8,3), (54,0,127,16,16),
            (36,3,0,10,10), (36,3,13,15,20), (36,3,127,100,100),
            (7,2,0,-100,-100), (7,2,64,1,1), (7,2,127,100,100),
            (7,0,64,255,255), (7,0,127,500,500),
        ]
        for effect,param,midi,direct,expression in cases:
            self.assertEqual(self.host([0x7e,0x17,0,effect])[2],1);self.settle(80)
            for cc,expected in ((10+param,direct),(101,expression)):
                self.cc(102,0);self.cc(103,param);self.cc(cc,midi);self.settle(60)
                with self.subTest(effect=effect,param=param,midi=midi,cc=cc):
                    self.assertEqual(self.slot(0)['values'][param],expected)
                    self.assertAlmostEqual(c.ge_actual_value(0,param),c.ge_to_dsp(effect,param,expected),places=4)

    # External footswitch gestures (channel 16): what a Chocolate Plus set up by the Controller page sends.
    def fsw_press(self,n,tap=None,double=None,hold=None,define=True,pair=None,joins=None):
        """Like the controller: every press repeats the footswitch's definition (the last one given here).
        pair: the action of n and n+1 together; joins: n is in a pair (its own or the previous footswitch's)."""
        defs=self.__dict__.setdefault('fsw_defs',{});pairs=self.__dict__.setdefault('fsw_pairs',{});joined=self.__dict__.setdefault('fsw_joins',{})
        if tap or double or hold:defs[n]=(*(tap or (0,0,0,0)),*(double or (0,0,0,0)),*(hold or (0,0,0,0)))
        if pair is not None:pairs[n]=pair
        if joins is not None:joined[n]=joins
        kind,a,b,c=pairs.get(n,(0,0,0,0))
        if define:
            for i,v in enumerate(defs.get(n,(0,)*12)):self.c.ge_midi(11,0xbf,16+i,v)
            if kind:
                if b:self.c.ge_midi(11,0xbf,30,b)
                if c:self.c.ge_midi(11,0xbf,31,c)
                self.c.ge_midi(11,0xbf,32+kind,a)
        self.c.ge_midi(11,0xbf,38 if kind or joined.get(n) else 28,n)
    def fsw_release(self,n):self.c.ge_midi(11,0xbf,29,n)
    def fsw_wait(self,ms):
        self.c.ge_advance(ms);self.c.ge_tick()
    def test_footswitch_tap_runs_on_the_press_without_double_or_hold(self):
        c=self.c;BYPASS=(3,0,0,0)
        self.assertEqual(c.ge_midi_bypass(),0)
        self.fsw_press(0,tap=BYPASS);self.assertEqual(c.ge_midi_bypass(),1)        # toggled at once
        self.fsw_release(0);self.fsw_wait(500);self.assertEqual(c.ge_midi_bypass(),1)
        self.fsw_press(0,define=False);self.fsw_release(0);self.assertEqual(c.ge_midi_bypass(),0)   # the setup is kept
        self.fsw_press(5,define=False);self.fsw_release(5);self.fsw_wait(3000);self.assertEqual(c.ge_midi_bypass(),0)   # never set up: nothing
    def test_footswitch_double_press_and_late_second_press(self):
        c=self.c;BYPASS=(3,0,0,0);BLOCK1=(3,1,0,0)
        before=c.ge_enabled(0)
        self.fsw_press(1,tap=BYPASS,double=BLOCK1);self.fsw_release(1)
        self.assertEqual(c.ge_midi_bypass(),0)                                         # waits for a possible second press
        self.fsw_wait(401);self.assertEqual(c.ge_midi_bypass(),1);self.assertEqual(c.ge_enabled(0),before)
        self.fsw_press(1);self.fsw_release(1);c.ge_advance(380)                        # a second press within 400 ms
        self.fsw_press(1);self.settle(20);self.assertEqual(c.ge_enabled(0),1-before)   # double press: the effect (once the pedal is idle)
        self.fsw_release(1);self.fsw_wait(500);self.assertEqual(c.ge_midi_bypass(),1)  # and no tap with it
        self.fsw_press(1);self.fsw_release(1);c.ge_advance(500)
        self.fsw_press(1);self.assertEqual(c.ge_midi_bypass(),0)                       # too late (over 400 ms): two taps
        self.fsw_release(1);self.fsw_wait(401);self.assertEqual(c.ge_midi_bypass(),1);self.settle(20);self.assertEqual(c.ge_enabled(0),1-before)
    def test_footswitch_hold_two_seconds_and_a_short_press(self):
        c=self.c;TUNER=14;BYPASS=(3,0,0,0);TUNER_TOGGLE=(3,105,0,0)
        self.fsw_press(2,tap=BYPASS,hold=TUNER_TOGGLE);self.fsw_wait(1500)
        self.assertNotEqual(c.ge_view(),TUNER);self.assertEqual(c.ge_midi_bypass(),0)
        self.fsw_wait(500);self.settle(20);self.assertEqual(c.ge_view(),TUNER)         # 2 s held: the tuner opens
        self.fsw_release(2);self.fsw_wait(100);self.assertEqual(c.ge_midi_bypass(),0)  # no tap on that release
        self.fsw_press(2);self.fsw_wait(2000);self.fsw_release(2);self.settle(20);self.assertNotEqual(c.ge_view(),TUNER)   # toggled back
        self.fsw_press(2);self.fsw_wait(300);self.fsw_release(2);self.assertEqual(c.ge_midi_bypass(),1)    # a short press is the tap
    def test_footswitch_tap_tempo_is_timed_on_the_press(self):
        c=self.c;TAP=(1,104,127,0);BYPASS=(3,0,0,0)
        self.fsw_press(3,tap=TAP,double=BYPASS,hold=BYPASS);c.ge_advance(150);self.fsw_release(3)
        c.ge_advance(350);self.fsw_press(3);self.assertEqual(c.ge_midi_tempo(),500)     # 500 ms between the presses, however long each was held
        self.fsw_release(3);self.fsw_wait(400);self.assertEqual(c.ge_midi_bypass(),0)  # no double press on a tap tempo footswitch
        self.fsw_press(3);self.fsw_wait(2000);self.assertEqual(c.ge_midi_bypass(),1)    # the hold still works
        self.fsw_release(3)
    def test_footswitch_switch_pressed_while_busy_keeps_its_parity(self):
        """Presses that wait for a busy pedal: a switch pressed twice cancels out, three times switches once;
        a fixed value runs once (each run when the pedal is idle again)."""
        c=self.c;BLOCK1=(3,1,0,0);OFF1=(1,1,0,0)
        self.settle(20);self.fsw_press(0,tap=BLOCK1);self.fsw_release(0);self.settle(40)
        for presses in (2,3,1,4):
            start=c.ge_enabled(0)
            c.ge_host_wrote_flash();self.assertEqual(c.ge_midi_editable(),0)
            for _ in range(presses):self.fsw_press(0);self.fsw_release(0)
            self.settle(5);self.assertEqual(c.ge_enabled(0),start)                     # nothing while busy
            self.fsw_wait(2001);self.settle(40);self.assertEqual(c.ge_midi_editable(),1)
            self.assertEqual(c.ge_enabled(0),start^(presses&1),presses)
        c.ge_host_wrote_flash()
        for _ in range(2):self.fsw_press(0,tap=OFF1);self.fsw_release(0)
        self.fsw_wait(2001);self.settle(40);self.assertEqual(c.ge_enabled(0),0)
    def test_footswitch_switches_the_preset_ctl_effects(self):
        c=self.c;CTL=(5,0,0,0)
        before=[c.ge_enabled(i) for i in range(N)]
        c.ge_set_ctl_mask(0b000011)                                                    # this preset's CTL: slots 0 and 1
        self.fsw_press(0,tap=CTL);self.fsw_release(0);self.settle(40)
        self.assertEqual([c.ge_enabled(i) for i in range(N)],[v^(i in (0,1)) for i,v in enumerate(before)])
        self.fsw_press(0);self.fsw_release(0);self.settle(40)
        self.assertEqual([c.ge_enabled(i) for i in range(N)],before)
        c.ge_set_ctl_mask(0);self.fsw_press(0);self.fsw_release(0);self.settle(40)     # a preset without CTL effects: nothing
        self.assertEqual([c.ge_enabled(i) for i in range(N)],before)
    # Two neighbours pressed together: the pair's action rides on the left footswitch (A+B on A).
    def test_footswitch_pair_runs_instead_of_both(self):
        c=self.c;TUNER=14;BYPASS=(3,0,0,0);VOL=(1,100,100,0);TUNER_TOGGLE=(3,105,0,0)
        self.cc(100,0);bypass=c.ge_midi_bypass()
        self.fsw_press(0,tap=BYPASS,hold=BYPASS,pair=TUNER_TOGGLE);self.fsw_wait(30)
        self.fsw_press(1,tap=VOL,joins=True)                                            # B 30 ms after A
        self.assertEqual(c.ge_midi_bypass(),bypass);self.assertEqual(c.ge_midi_volume(),0)   # neither tap
        self.settle(20);self.assertEqual(c.ge_view(),TUNER)                             # but the pair: the tuner
        self.fsw_wait(2500);self.fsw_release(1);self.fsw_release(0);self.fsw_wait(500)
        self.assertEqual(c.ge_midi_bypass(),bypass);self.assertEqual(c.ge_midi_volume(),0)   # no hold, no tap on release
        self.fsw_press(1);self.fsw_wait(60);self.fsw_press(0);self.settle(20)          # the other order: B first
        self.assertNotEqual(c.ge_view(),TUNER)
        self.fsw_release(0);self.fsw_release(1);self.fsw_wait(500)
        self.assertEqual(c.ge_midi_bypass(),bypass);self.assertEqual(c.ge_midi_volume(),0)
    def test_footswitch_in_a_pair_acts_alone_after_100_ms(self):
        c=self.c;TUNER=14;BYPASS=(3,0,0,0);VOL=(1,100,100,0);TUNER_TOGGLE=(3,105,0,0)
        self.cc(100,0)
        self.fsw_press(1,tap=VOL,joins=True);self.fsw_wait(99);self.assertEqual(c.ge_midi_volume(),0)   # still waiting for A
        self.fsw_wait(1);self.settle(2);self.assertEqual(c.ge_midi_volume(),100)       # alone: its own tap
        bypass=c.ge_midi_bypass()
        self.fsw_press(0,tap=BYPASS,hold=BYPASS,pair=TUNER_TOGGLE);self.settle(20)     # B already acted: no pair
        self.assertNotEqual(c.ge_view(),TUNER)
        self.fsw_release(0);self.fsw_release(1);self.assertEqual(c.ge_midi_bypass(),1-bypass)   # A's tap, on release (A has a hold)
        self.cc(100,0);self.fsw_press(1);self.fsw_wait(40);self.fsw_release(1)          # a quick press acts on its release
        self.assertEqual(c.ge_midi_volume(),100)
        self.cc(100,0);self.fsw_press(0);self.fsw_wait(150);self.fsw_press(1)           # B 150 ms after A: no pair
        self.assertEqual(c.ge_midi_volume(),0)                                          # B waits its own 100 ms
        self.fsw_wait(100);self.settle(2);self.assertEqual(c.ge_midi_volume(),100)
        self.settle(20);self.assertNotEqual(c.ge_view(),TUNER)
        self.fsw_release(0);self.fsw_release(1)
    def test_tap_tempo_in_a_pair_keeps_its_spacing(self):
        c=self.c;TAP=(1,104,127,0)
        self.fsw_press(3,tap=TAP,joins=True);self.fsw_wait(30);self.fsw_release(3)     # released before 100 ms
        self.fsw_wait(70)                                                               # its tap: 100 ms after the press
        self.fsw_wait(400);self.fsw_press(3);self.fsw_wait(100)                         # 500 ms later, held longer
        self.assertEqual(c.ge_midi_tempo(),500);self.fsw_release(3)
    def test_led_colours_from_the_website(self):
        """CC 40/41 on channel 16 (the Controller page's colour picker): shown at once, saved 1.5 s after the last change."""
        c=self.c;LED=lambda r,g,b:0x01000000|r|(g<<8)|(b<<16)
        c.ge_midi(11,0xbf,40,6);c.ge_midi(11,0xbf,41,1)                                # RED when on, DARK when off
        self.assertEqual((c.ge_led_choice(0),c.ge_led_choice(1)),(6,1))
        self.assertIn(c.ge_led(),(LED(32,0,0),LED(0,0,0)))                              # the footswitch shows it at once
        c.ge_midi(11,0xbf,40,11);c.ge_midi(11,0xbf,41,5)                              # out of range: ignored
        self.assertEqual((c.ge_led_choice(0),c.ge_led_choice(1)),(6,1))
        self.settle(50);c.ge_reboot();self.settle()                                    # 1 s later: not saved yet
        self.assertEqual((c.ge_led_choice(0),c.ge_led_choice(1)),(10,1))               # the defaults: EFFECT / DARK
        c.ge_midi(11,0xbf,40,2);self.settle(40);c.ge_midi(11,0xbf,41,3);self.settle(100)   # BLUE, then DIM WHITE; 2 s later
        c.ge_reboot();self.settle()
        self.assertEqual((c.ge_led_choice(0),c.ge_led_choice(1)),(2,3))                # saved with the global settings
    def test_instrument_from_the_website(self):
        """CC 45 on channel 16 (the website's INPUT panel): GLOBAL SETTINGS > AUDIO > INSTRUMENT (the INSTR new effects start with), saved 1.5 s later."""
        c=self.c;c.ge_bass_input_label.restype=ct.c_char_p
        self.assertEqual((c.ge_bass_input(),c.ge_bass_input_label()),(0,b'GTR'))
        c.ge_midi(11,0xbf,45,127);self.settle()
        self.assertEqual((c.ge_bass_input(),c.ge_bass_input_label()),(1,b'BASS'))
        c.ge_midi(11,0xbf,45,64);self.assertEqual(c.ge_bass_input(),1)                 # 64..127: BASS
        self.settle(100);c.ge_reboot();self.settle()
        self.assertEqual(c.ge_bass_input(),1)                                           # saved with the global settings
        c.ge_midi(11,0xbf,45,0);self.settle(100);c.ge_reboot();self.settle()
        self.assertEqual(c.ge_bass_input(),0)                                           # back to GTR, saved
        c.ge_midi(11,0xb0,45,127);self.settle();self.assertEqual(c.ge_bass_input(),0)     # channel 1 CC 45 is not this
    def test_led_colour_waiting_to_be_saved_survives_a_dsp_reconnect(self):
        """A DSP reconnect (fw_dsp_ready -> midi_init) within the 1.5 s save delay used to drop the pending save."""
        c=self.c
        c.ge_midi(11,0xbf,40,7);c.ge_midi(11,0xbf,41,2)                                # ORANGE when on, DIM BLUE when off
        self.settle(10);c.ge_reconnect()                                               # 0.2 s later the DSP comes back
        self.settle();self.settle(100)                                                 # idle again, 2 s later
        c.ge_reboot();self.settle()
        self.assertEqual((c.ge_led_choice(0),c.ge_led_choice(1)),(7,2))                # still saved
    def test_looper_state_shows_on_the_footswitch_light(self):
        """CC 42 on channel 16 (the website's looper): the light shows its state while the page keeps sending it."""
        c=self.c;LED=lambda r,g,b:0x01000000|r|(g<<8)|(b<<16)
        normal=c.ge_led()
        c.ge_midi(11,0xbf,42,2);self.assertEqual(c.ge_led(),LED(32,0,0))                # recording: red
        c.ge_midi(11,0xbf,42,3);self.assertEqual(c.ge_led(),LED(32,14,0))               # overdubbing: orange
        c.ge_midi(11,0xbf,42,4);self.assertEqual(c.ge_led(),LED(0,32,0))                # playing: green
        c.ge_advance(2000);c.ge_midi(11,0xbf,42,1);c.ge_advance(2000)
        self.assertEqual(c.ge_led(),LED(0,10,32))                                        # refreshed: still shown
        c.ge_advance(600);self.assertEqual(c.ge_led(),normal)                           # 2.5 s of silence: back to the effect
        c.ge_midi(11,0xbf,42,4);c.ge_midi(11,0xbf,42,0);self.assertEqual(c.ge_led(),normal)   # 0: looper off
        c.ge_midi(11,0xbf,42,9);self.assertEqual(c.ge_led(),normal)                     # unknown state: off
        c.ge_midi(11,0xbf,42,6);self.assertEqual(c.ge_led(),LED(18,0,32))               # drum mode: purple
        c.ge_midi(11,0xbf,43,64);c.ge_midi(11,0xbf,44,5);self.settle(3)                 # position and track/section: the screen redraws
    def midi_log(self,which=0):
        out=[];first=0
        while True:
            r=self.host([0x7e,0x22,first]+([1] if which else []));self.assertEqual(r[:3],bytes([0x7e,0x22,1]))
            total,clock=struct.unpack_from('<II',r,3);kept,f,n,w=r[11],r[12],r[13],r[14];self.assertEqual((f,w),(first,which))
            for k in range(n):
                ms,=struct.unpack_from('<I',r,23+8*k);out.append((ms>>31,bytes(r[27+8*k:31+8*k])))
            first+=n
            if not n or first>=kept:return total,clock,kept,out
    def test_midi_log_keeps_what_arrived_for_the_diagnostic_report(self):
        """7E 22 reads the last MIDI messages before any filtering, for the website's diagnostic report: a
        controller on the USB HOST port sending PC 0 (preset 01 on every press), a channel Frost ignores. Timing clock is
        only counted; a footswitch action Frost runs itself is marked."""
        c=self.c;t0,k0,_,_=self.midi_log()
        c.ge_midi(12,0xc0,0,0)                                                       # PC 0, channel 1
        c.ge_midi(11,0xb3,7,100)                                                     # CC 7 on channel 4: ignored, logged
        for _ in range(5):c.ge_midi(15,0xf8,0,0)                                     # clock: counted only
        for i,v in enumerate([2,4,0,0]+[0]*8):c.ge_midi(11,0xbf,16+i,v)              # footswitch A: press = PC 4
        c.ge_midi(11,0xbf,28,0);c.ge_midi(11,0xbf,29,0)                              # pressed, released
        total,clock,kept,log=self.midi_log()
        self.assertEqual(clock-k0,5);self.assertEqual(total-t0,2+12+2+1)
        self.assertEqual(kept,min(64,total));self.assertEqual(len(log),kept)
        new=log[-(total-t0):]
        self.assertEqual(new[0],(0,bytes([0x0c,0xc0,0,0])));self.assertEqual(new[1],(0,bytes([0x0b,0xb3,7,100])))
        self.assertIn((1,bytes([0x0c,0xc0,4,0])),new)                                # the press ran PC 4 itself
        self.assertEqual(new[-1],(0,bytes([0x0b,0xbf,29,0])))
        for _ in range(80):c.ge_midi(11,0xb0,100,1)                                    # more than it keeps
        total,clock,kept,log=self.midi_log();self.assertEqual(kept,64);self.assertEqual(log[-1],(0,bytes([0x0b,0xb0,100,1])))
        # SysEx: a controller's message is logged by its start, continuation packets are only counted.
        t1=self.midi_log()[0]
        c.ge_midi(4,0xf0,0x00,0x32);c.ge_midi(4,0x01,0x02,0x03);c.ge_midi(7,0x04,0x05,0xf7)
        total,_,_,log=self.midi_log();self.assertEqual(total-t1,1);self.assertEqual(log[-1],(0,bytes([4,0xf0,0,0x32])))
        # A controller on the USB HOST port presses (PC 0), then the website connects and talks: its first command keeps
        # a copy of the log, and its own traffic (SysEx, the looper light on CC 42) cannot push the press out of it. That
        # command's SysEx start is logged before the command runs: the copy leaves it out, so it ends with the press.
        c.ge_advance(11000);c.ge_midi(12,0xc0,0,0);c.ge_midi(4,0xf0,0x7e,0x18);c.ge_site_command()
        total,_,kept,copy=self.midi_log(1);self.assertEqual(kept,63);self.assertEqual(len(copy),63)
        self.assertNotIn((0,bytes([4,0xf0,0x7e,0x18])),copy)
        self.assertEqual(copy[-1],(0,bytes([0x0c,0xc0,0,0])));self.assertEqual(copy[-2],(0,bytes([4,0xf0,0,0x32])))
        for _ in range(100):c.ge_midi(4,0xf0,0x7e,0x18)                              # the website's commands: not logged
        for _ in range(70):c.ge_midi(11,0xbf,42,1)
        self.assertNotIn((0,bytes([0x0c,0xc0,0,0])),self.midi_log()[3])               # pushed out of the live log
        self.assertEqual(self.midi_log(1)[3][-1],(0,bytes([0x0c,0xc0,0,0])))          # kept in the copy
        c.ge_advance(5000);c.ge_site_command()                                       # still connected: the same copy
        self.assertEqual(self.midi_log(1)[3][-1],(0,bytes([0x0c,0xc0,0,0])))
        c.ge_advance(11000);c.ge_midi(12,0xc0,5,0);c.ge_midi(4,0xf0,0x7e,0x1c);c.ge_site_command()   # 10 s later: a new copy
        self.assertEqual(self.midi_log(1)[3][-1],(0,bytes([0x0c,0xc0,5,0])))
        c.ge_advance(11000);c.ge_midi(12,0xc0,6,0);c.ge_site_command()               # no SysEx start just before: all kept
        self.assertEqual(self.midi_log(1)[3][-1],(0,bytes([0x0c,0xc0,6,0])));self.assertEqual(self.midi_log(1)[2],64)
    def test_footswitch_control_alternates_two_values(self):
        c=self.c;MIX=(4,10,127,0)
        self.fsw_press(0,tap=MIX);self.fsw_release(0);self.settle(40);first=self.slot(0)['values'][0]
        self.fsw_press(0);self.fsw_release(0);self.settle(40);second=self.slot(0)['values'][0]
        self.fsw_press(0);self.fsw_release(0);self.settle(40)
        self.assertNotEqual(first,second);self.assertEqual(self.slot(0)['values'][0],first)
    def test_bad_channels_packets_and_unsupported_parameters_are_ignored(self):
        before=self.slot(0)
        for packet in ((11,0xb1,32,127),(27,0xb0,32,127),(12,0xb0,32,127),(11,0xb0,32,255),(11,0xb0,39,127)):
            self.c.ge_midi(*packet)
        self.settle();self.assertEqual(self.slot(0),before)
        from version import build_version
        self.assertEqual(self.host([0x7e,0x1e]),b'\x7e\x1e\x01FROST_FW:'+build_version().encode()+b'\x00')
    def test_scene_is_one_revision_and_replays_after_lost_reply(self):
        before=self.chain()[3];enabled=self.chain()[2]
        expected=[int(t!=255 and bool(21&(1<<s))) if s<6 else enabled[s] for s,t in enumerate(self.chain()[0])]   # CC 106: blocks 1..6 only
        self.c.ge_drop(1,1);self.cc(106,21);self.settle()
        self.assertEqual(self.chain()[3],before+1)
        self.assertEqual(self.chain()[2],expected)
        self.assertEqual([self.c.ge_actual_enabled(s) for s in range(N)],expected)
        before=self.chain();self.cc(106,64);self.settle();self.assertEqual(self.chain(),before)
    def test_blocks_7_to_9_have_their_own_ccs(self):
        """Nine slots: on/off CC 7..9, knobs CC 70..99, scene CC 107;
        the six-block CCs leave them alone."""
        if N<9:
            before=self.chain()
            for cc,v in ((7,0),(70,127),(90,127),(107,0)):self.cc(cc,v)
            self.settle();self.assertEqual(self.chain(),before);return
        GATE,BOOST,DROP=1,57,34
        for slot,t in ((6,GATE),(7,BOOST),(8,DROP)):
            self.assertEqual(self.host([0x7e,0x17,slot,t])[2],1);self.settle(60)
            self.assertEqual(self.host([0x7e,0x16,slot,1])[2],1);self.settle(60)
        self.cc(7,0);self.settle();self.assertEqual(self.c.ge_actual_enabled(6),0)
        self.cc(7,127);self.settle();self.assertEqual(self.c.ge_actual_enabled(6),1)
        self.cc(9,0);self.settle();self.assertEqual(self.c.ge_actual_enabled(8),0)
        for cc,slot,param in ((80,7,0),(81,7,1),(90,8,0),(91,8,1)):
            for midi,field in ((0,0),(127,1)):
                self.cc(cc,midi);self.settle(40)
                self.assertEqual(self.slot(slot)['values'][param],self.c.ge_human_meta(self.c.ge_actual_type(slot),param,field),(cc,midi))
        early=[self.c.ge_actual_enabled(s) for s in range(6)]
        self.cc(107,0b101);self.settle()                                               # blocks 7 and 9 on, 8 off
        self.assertEqual([self.c.ge_actual_enabled(s) for s in range(N)],early+[1,0,1])
        self.cc(106,0);self.settle()                                                    # blocks 1..6 off, 7..9 kept
        self.assertEqual([self.c.ge_actual_enabled(s) for s in range(N)],[0]*6+[1,0,1])
        before=self.chain();self.cc(107,8);self.settle();self.assertEqual(self.chain(),before)   # out of range
    def test_program_change_mailbox_website_recall_and_navigation_write_flash_once_settled(self):
        """Quick switching never writes flash (a write pauses the IR link); beta.11:
        the preset you stop on is written once after 2 s and is the boot preset."""
        for preset in (2,5,9):
            self.assertEqual(self.c.ge_flash_save(preset),1);self.settle()
        writes=self.c.ge_flash_ops();quick=lambda:self.settle(40)          # 0.8 s per step
        self.pc(2);self.pc(5);quick();self.assertEqual(self.c.ge_current_preset(),5)
        self.assertEqual(self.c.ge_flash_ops(),writes)
        self.pc(127);quick();self.assertEqual(self.c.ge_current_preset(),5)
        self.pc(101);quick();self.assertEqual(self.c.ge_current_preset(),6)      # an empty place
        self.pc(102);quick();self.assertEqual(self.c.ge_current_preset(),6)
        self.pc(100);quick();self.assertEqual(self.c.ge_current_preset(),5)
        self.assertEqual(self.host([0x7e,0x1d,2]),b'\x7e\x1d\x01');quick()
        status=self.host([0x7e,0x1c]);self.assertEqual(status[3:7],bytes([2,255,0,0]))
        self.assertEqual(self.host([0x7e,0x1d,60]),b'\x7e\x1d\x00')
        self.assertEqual(self.host([0x7e,0x1d,30]),b'\x7e\x1d\x01');quick()             # the website loads empty places too
        self.assertEqual(self.host([0x7e,0x1c])[3],30);self.host([0x7e,0x1d,2]);quick()
        self.assertEqual(self.c.ge_flash_ops(),writes)
        self.settle();self.assertGreater(self.c.ge_flash_ops(),writes);self.assertEqual(self.c.ge_global(6),2)
        once=self.c.ge_flash_ops();self.settle();self.assertEqual(self.c.ge_flash_ops(),once)
        self.c.ge_reboot();self.settle();self.assertEqual(self.c.ge_current_preset(),2)
    def test_a_preset_loads_while_the_tuner_is_open(self):
        """The tuner stays open. test_tuner_exit_audio.py listens to the same."""
        c=self.c;self.assertEqual(c.ge_type_change(4,68),1);self.settle()      # SHIMMER: uses the delay ring the tuner borrows
        self.assertEqual(c.ge_flash_save(2),1);self.settle()
        self.assertEqual(c.ge_type_change(4,2),1);self.settle();self.assertEqual(c.ge_flash_save(5),1);self.settle()
        self.cc(105,127);self.settle();self.assertEqual((c.ge_view(),c.ge_tuner(3)),(14,1))
        for preset,kind in ((2,68),(5,2),(2,68)):
            self.pc(preset);self.settle()
            self.assertEqual((c.ge_current_preset(),c.ge_actual_type(4)),(preset,kind))
            self.assertEqual((c.ge_view(),c.ge_tuner(3),c.ge_faults()),(14,1,0))
        self.cc(105,0);self.settle()
        self.assertEqual((c.ge_tuner(3),c.ge_current_preset(),c.ge_actual_type(4),c.ge_faults()),(0,2,68,0))
    def test_navigation_programs_wrap_queue_and_work_from_footswitches(self):
        c=self.c
        for preset in (2,5,9):
            self.assertEqual(c.ge_flash_save(preset),1);self.settle()
        self.host([0x7e,0x1d,0]);self.settle()
        self.pc(100);self.settle();self.assertEqual(c.ge_current_preset(),59)
        self.pc(101);self.settle();self.assertEqual(c.ge_current_preset(),0)
        self.pc(5);self.settle()
        for program in (101,100,101):self.pc(program)
        self.settle();self.assertEqual(c.ge_current_preset(),6)
        for program in (0,60,99,102,127):self.pc(program)
        c.ge_midi(12,0xc1,100,0)  # Navigation only accepts channel 1.
        self.cc(106,127);self.cc(107,127)  # Old navigation messages are invalid scene masks.
        self.settle();self.assertEqual(c.ge_current_preset(),6)
        self.fsw_press(0,tap=(2,100,0,0));self.fsw_release(0);self.settle()
        self.assertEqual(c.ge_current_preset(),5)
        self.fsw_press(0,tap=(2,101,0,0));self.fsw_release(0);self.settle()
        self.assertEqual(c.ge_current_preset(),6)
    def test_relative_preset_cc_wraps_and_shares_the_program_change_queue(self):
        """CC 113 (after PR #67): 1 next, 127 previous, other values ignored; it shares the PC 100/101 queue."""
        c=self.c
        stored=[0,1,59]
        for preset in stored:
            self.assertEqual(c.ge_flash_save(preset),1);self.settle()
        self.pc(stored[-1]);self.settle()
        self.cc(113,1);self.settle()
        self.assertEqual(c.ge_current_preset(),stored[0])
        c.ge_advance(100);self.cc(113,127);self.settle()
        self.assertEqual(c.ge_current_preset(),stored[-1])
        self.cc(100,47)
        for value in (0,2,63,64,65,126):
            self.cc(113,value)
        c.ge_midi(11,0xb1,113,1)   # channel 1 only
        self.settle()
        self.assertEqual(c.ge_current_preset(),stored[-1])
        self.assertEqual(c.ge_midi_volume(),47)   # CC 100 stays the overall volume
        self.pc(stored[-1]);c.ge_advance(100)
        self.cc(113,1)
        self.pc(101)
        self.settle()
        self.assertEqual(c.ge_current_preset(),stored[1])
    def test_relative_preset_cc_one_step_per_detent(self):
        """Two messages for one detent (encoders that send twice, or USB plus the website's bridge) within 40 ms are
        one step; the same direction later, or the other direction at once, is a new step."""
        c=self.c
        stored=[22,23,24]
        for preset in stored:
            self.assertEqual(c.ge_flash_save(preset),1);self.settle()
        self.pc(stored[0]);self.settle()
        self.cc(113,1);c.ge_advance(5);self.cc(113,1);self.settle()
        self.assertEqual(c.ge_current_preset(),stored[1])
        c.ge_advance(100);self.cc(113,1);self.settle()
        self.assertEqual(c.ge_current_preset(),stored[2])
        c.ge_advance(100);self.cc(113,127);c.ge_advance(5);self.cc(113,127);self.settle()
        self.assertEqual(c.ge_current_preset(),stored[1])
        c.ge_advance(100);self.cc(113,1);self.cc(113,127);self.settle()   # a real reversal is never dropped
        self.assertEqual(c.ge_current_preset(),stored[1])
    def test_tuner_bypass_and_preserved_effect_states(self):
        before=self.chain()[2]
        self.cc(114,127);self.settle();self.assertEqual(self.c.ge_dsp_global_flags()&2,0)
        self.cc(0,127);self.settle();self.assertEqual(self.c.ge_dsp_global_flags()&2,2)
        self.assertEqual(self.chain()[2],before)
        self.cc(114,0);self.settle();self.assertEqual(self.c.ge_dsp_global_flags()&2,2)
        self.cc(105,127);self.settle();self.assertEqual(self.c.ge_view(),14)
        self.cc(105,0);self.settle();self.assertNotEqual(self.c.ge_view(),14)
        self.cc(0,0);self.settle();self.assertEqual(self.c.ge_dsp_global_flags()&2,0)
        self.assertEqual(self.chain()[2],before)
        self.c.ge_bypass_sample.argtypes=[ct.c_uint,ct.c_float,ct.c_float];self.c.ge_bypass_sample.restype=ct.c_float
        self.assertAlmostEqual(self.c.ge_bypass_sample(1,.25,.75),.25,places=5)
        self.assertAlmostEqual(self.c.ge_bypass_sample(0,.25,.75),.75,places=5)
    def test_global_bypass_precedes_unsent_expression_edits(self):
        self.cc(101,0);self.cc(0,127);self.c.ge_pump(1)
        self.assertEqual(self.c.ge_dsp_global_flags()&2,2)
    def test_tap_and_clock_control_delay_and_modulation(self):
        for slot,effect in ((4,5),(5,6)):
            self.assertEqual(self.host([0x7e,0x17,slot,effect])[2],1);self.settle()
        self.cc(104,127);self.c.ge_advance(500);self.cc(104,127);self.settle()
        self.assertEqual(self.slot(4)['values'][0],250)                # TIME ends at 459 ms: the beat plays as its half
        self.assertEqual(self.slot(5)['values'][0],200)
        self.cc(108,127)
        for _ in range(25):self.c.ge_advance(21);self.c.ge_midi(15,0xf8,0,0)
        self.settle();self.assertEqual(self.c.ge_midi_tempo(),504)
        self.c.ge_midi(15,0xfc,0,0)
        for _ in range(25):self.c.ge_advance(12);self.c.ge_midi(15,0xf8,0,0)
        self.assertEqual(self.c.ge_midi_tempo(),504)
        self.cc(108,0);self.c.ge_midi(15,0xfa,0,0)
        self.assertEqual(self.c.ge_midi_tempo(),504)
    def test_tap_tempo_settings_and_tap_note(self):
        c=self.c
        for slot,effect in ((4,5),(5,6)):
            self.assertEqual(self.host([0x7e,0x17,slot,effect])[2],1);self.settle()
        self.cc(109,127);self.cc(111,127);self.cc(110,1)
        self.assertEqual((c.ge_tap_tempo_on(),c.ge_tap_target_on(),c.ge_tap_note_value()),(1,1,1))
        self.assertEqual(c.ge_tap_saved(),0)                           # overrides only: the saved settings are untouched
        self.cc(104,127);c.ge_advance(500);self.cc(104,127);self.settle()
        self.assertEqual(self.slot(4)['values'][0],375)                # dotted eighth of a 500 ms beat
        self.assertEqual(self.slot(5)['values'][0],267)                # one cycle per 375 ms
        self.cc(110,3);self.assertEqual(c.ge_tap_note_value(),1)        # out of range: ignored
        self.cc(110,2);self.cc(104,127);c.ge_advance(400);self.cc(104,127);self.settle()
        self.assertEqual(self.slot(4)['values'][0],200)                # eighth of a 400 ms beat
        self.cc(109,0);self.cc(111,0);self.cc(110,0)
        self.assertEqual((c.ge_tap_tempo_on(),c.ge_tap_target_on(),c.ge_tap_note_value()),(0,0,0))
        self.cc(104,127);c.ge_advance(500);self.cc(104,127);self.settle()
        self.assertEqual(self.slot(4)['values'][0],250)                # MIDI tap works with TAP TEMPO OFF
        self.cc(109,127);c.ge_reboot();self.settle();self.assertEqual(c.ge_tap_tempo_on(),0)   # restart drops the override

class WebsiteRecallTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('node'),'Node.js needed')
    def test_recall_completion_errors_and_non_repetition(self):
        subprocess.run(['node',str(ROOT/'tests/js/midi_presets.mjs')],cwd=ROOT,check=True,capture_output=True,text=True)

class MidiAudioSafetyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/midi_audio'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/line_host.c',includes=[ROOT/'tests/stubs'])))
        cls.c.line_sample.restype=ct.c_int32
    def bypass(self):
        p=struct.pack('<HH6I',0x7f4a,28,1,10,1,0,0,2)
        self.c.protocol_send(0x7f4a,(ct.c_uint8*len(p))(*p),len(p))
        self.assertEqual(self.c.protocol_reply(12),0)
    def block(self):
        self.assertEqual(self.c.line_block(268435456,65536,0),1)
        return [self.c.line_sample(i) for i in range(64)]
    def setUp(self):
        self.c.line_init();self.bypass()
        for _ in range(257):self.block()
    def test_global_bypass_is_dry_and_numeric_fault_stays_muted(self):
        self.assertEqual(self.block(),[268435456]*64)
        self.c.line_eq_nan();self.assertEqual(self.block(),[0]*64)
        self.assertEqual(self.block(),[0]*64)
    def test_bypass_does_not_defeat_overload_shedding(self):
        self.c.line_late(1);self.assertEqual(self.block(),[0]*64)

if __name__=='__main__':unittest.main()
