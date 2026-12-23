"""WHAMMY (112): the pedal pitch shifter, through the real registry and its block entry
(tests/new_effects_host.c). Host evidence only; the DSP cost in load_budget.h is an estimate until the
pedal measures it."""
import ctypes as ct,math,unittest
from new_effect_probe import FS,Probe,rms,tone
INTERVAL,PEDAL,EXP,MODE,MIX,LEVEL=range(6)
OCT_DN,FIFTH_DN,FOURTH_UP,FIFTH_UP,OCT_UP,TWO_OCT_UP,DIVE=map(float,range(7))
def note(f,n,a=.3):
    return [a*math.exp(-1.5*i/FS)*(math.sin(2*math.pi*f*i/FS)+.5*math.sin(4*math.pi*f*i/FS)) for i in range(n)]
def peak(y,lo,hi):return max(range(int(lo),int(hi)+1),key=lambda f:tone(y,f))
class WhammyTests(Probe,unittest.TestCase):
    TYPE=112;NAME='whammy'
    SETS=[{},{INTERVAL:OCT_DN,PEDAL:60.,EXP:0.},{INTERVAL:TWO_OCT_UP,EXP:0.,MIX:50.},{MODE:1.,PEDAL:80.,EXP:0.},{INTERVAL:DIVE,EXP:0.,LEVEL:70.}]
    def tearDown(self):
        self.c.ne_set_expression(0);super().tearDown()
    def shifted(self,f,params):
        y=self.render(note(f,FS),params);return y[FS//4:3*FS//4]
    def test_registry(self):
        self.check_registry(b'WHAMMY',['INTERVAL','PEDAL','EXP','MODE','MIX','LEVEL'],'PITCH',workspace=True)
        self.assertEqual(self.c.lib_parameter_count(self.TYPE),6)
    def test_block_equals_sample(self):
        for params in self.SETS:self.check_parity(params)
    def test_toe_plays_the_interval(self):
        for k,ratio in ((OCT_DN,.5),(FIFTH_DN,2**(-7/12)),(FOURTH_UP,2**(5/12)),(FIFTH_UP,1.5),(OCT_UP,2.),(TWO_OCT_UP,4.),(DIVE,.25)):
            for f in (110.,196.):
                g=f*ratio;y=self.shifted(f,{INTERVAL:k,PEDAL:100.,EXP:0.})
                if g<40:g*=2   # 2 octaves down from A: look at its octave
                self.assertLess(abs(peak(y,g*.94,g*1.06)-g),max(2.,g*.01),(k,f))
                self.assertGreater(tone(y,g),2*tone(y,f),(k,f))   # the shifted note, not the guitar's own
    def test_picked_low_notes_reach_the_octave(self):
        """2026-12-22: a pick attack forces the first splice, and the short grains after it never reached a low note's
        period: E2 and F2 stayed at their own pitch with a warble. Steady tones do not show it."""
        for f in (82.41,87.31,98.0):
            x=[.3*math.exp(-1.2*i/FS)*sum(math.sin(2*math.pi*f*h*i/FS+h)/h**1.2 for h in range(1,7))
               +(.1*math.exp(-i/10.)*(1 if i%3 else -1) if i<50 else 0.) for i in range(FS)]
            y=self.render(x,{EXP:0.})[14400:14400+24000]
            self.assertGreater(tone(y,2*f),4*tone(y,f),f)   # the octave's fundamental against what is left of the note's own
    def test_half_way_is_half_the_interval(self):
        y=self.shifted(196.,{INTERVAL:OCT_UP,PEDAL:50.,EXP:0.});g=196.*2**.5
        self.assertLess(abs(peak(y,g*.94,g*1.06)-g),3.)
    def test_heel_is_the_input(self):
        x=note(196.,FS//2);self.assertEqual(self.render(x,{PEDAL:0.,EXP:0.}),self.floats(x))
    def test_expression_pedal_sets_the_position(self):
        """EXP ON: once a pedal has moved, it sets the position (here the toe, with the PEDAL knob at the heel)."""
        x=note(196.,FS//2)
        self.assertEqual(self.render(x,{PEDAL:0.,EXP:1.}),self.floats(x))   # no pedal yet: the knob, heel
        self.c.ne_set_expression(128)   # MIDI 127: toe
        y=self.render(note(196.,FS),{PEDAL:0.,EXP:1.,INTERVAL:OCT_UP})[FS//4:3*FS//4]
        self.assertLess(abs(peak(y,370,414)-392),3)
        self.c.ne_set_expression(128)
        self.assertEqual(self.render(x,{PEDAL:0.,EXP:0.}),self.floats(x))   # EXP OFF ignores it
    def test_detune_is_a_few_cents_up(self):
        y=self.shifted(440.,{MODE:1.,PEDAL:100.,EXP:0.,INTERVAL:OCT_DN})   # INTERVAL is ignored
        g=440.*2**(.25/12)
        self.assertGreater(tone(y,g),tone(y,438.),'25 cents up')
        self.assertLess(abs(peak(y,420,460)-g),2.)
    def test_level_follows_the_guitar(self):
        x=note(196.,FS)
        for k in (OCT_DN,FIFTH_UP,OCT_UP):
            y=self.render(x,{INTERVAL:k,EXP:0.})
            d=20*math.log10(rms(y[FS//4:3*FS//4])/rms(x[FS//4:3*FS//4]))
            self.assertLess(abs(d),3.,(k,d))
if __name__=='__main__':unittest.main()
