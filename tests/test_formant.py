"""FORMANT (108): the vowel formant filter, a momentary effect like FILTRAMP, through the real registry and its block
entry (tests/new_effects_host.c). Host evidence only; the DSP cost in load_budget.h is a static estimate until the
ARM emulator measures it (tools/block_arm_bench.py, key 28)."""
import ctypes as ct,math,unittest
from new_effect_probe import FS,sine,tone
from test_momentary2 import Momentary,HOLD
VOWEL,TARGET,GLIDE,RES,FOOT,SHIFT,MODE,MIX,LEVEL=0,1,2,3,5,6,7,8,9
MORPH,ENGAGE,TOUCH=0.,1.,2.
class FormantTests(Momentary,unittest.TestCase):
    TYPE=108;NAME='formant'
    # MORPH glides from one vowel to the other; ENGAGE fades the filter in; TOUCH opens it with the playing.
    SETS=[{VOWEL:75.,TARGET:25.,GLIDE:250.,MODE:MORPH},
          {VOWEL:0.,TARGET:100.,GLIDE:10.,RES:100.,SHIFT:12.,MODE:ENGAGE},
          {VOWEL:50.,TARGET:0.,GLIDE:2000.,RES:0.,SHIFT:-12.,MODE:MORPH,MIX:50.},
          {VOWEL:0.,TARGET:100.,GLIDE:10.,RES:100.,MODE:TOUCH,LEVEL:100.}]
    def test_moving_knobs_keep_block_equal_to_sample(self):
        """2026-12-17: RES, SHIFT and GLIDE's derived values are kept in the state, keyed by the knob, so the
        sample entry (64 one-sample calls a block while a knob moves) stops recomputing them. With those knobs
        and VOWEL changing every 64 samples, the block entry and the sample entry stay identical."""
        x=self.signal(64*300);n=64
        def render(sample):
            self.setup_effect({MODE:TOUCH,TARGET:100.});out=[]
            for k in range(300):
                for i,v in {VOWEL:float(k%101),RES:float((k*13)%101),SHIFT:float(k%25-12),GLIDE:10.+(k*37)%1990,HOLD:float((k//60)%2)}.items():
                    self.assertEqual(self.c.ne_set(i,v),1)
                a=(ct.c_float*n)(*x[n*k:n*k+n]);l=(ct.c_float*n)();r=(ct.c_float*n)()
                if sample:self.c.ne_render_stereo(a,l,r,n)
                else:type(self).chunked(a,l,r,n,64)
                out+=list(l)
            return out
        want=render(True)
        self.assertTrue(all(math.isfinite(v) for v in want))
        self.assertEqual(render(False),want)
    def test_registry(self):
        self.check_registry(b'FORMANT',['VOWEL','TARGET','GLIDE','RES','HOLD','FOOT','SHIFT','MODE','MIX','LEVEL'],'MODULATION',workspace=False)
        self.assertEqual(self.c.lib_parameter_count(self.TYPE),10)
    def test_off_is_the_input_and_hold_at_load_does_nothing(self):
        # ENGAGE is the one mode that is the input bit for bit while HOLD is off; MORPH and TOUCH always filter.
        x=self.signal(FS);engage=self.SETS[1]
        self.assertEqual(self.held(x,engage,()),self.floats(x))
        self.setup_effect(engage);self.assertEqual(self.c.ne_set(HOLD,1.),1)
        n=len(x);a=(ct.c_float*n)(*x);l=(ct.c_float*n)();r=(ct.c_float*n)();type(self).chunked(a,l,r,n,64)
        self.assertEqual(list(l),self.floats(x))
    def test_back_to_the_input_in_engage(self):
        x=self.signal();y=self.held(x,self.SETS[1],(self.ON,self.OFF))
        self.assertEqual(y[self.OFF+FS//2:],self.floats(x[self.OFF+FS//2:]))
    def test_hold_at_load_waits_in_morph(self):
        """Loaded with HOLD on, MORPH stays on VOWEL until HOLD goes off and on again."""
        x=self.signal(FS);n=len(x);a=(ct.c_float*n)(*x)
        def render(hold):
            self.setup_effect(self.SETS[0]);self.assertEqual(self.c.ne_set(HOLD,hold),1)
            l=(ct.c_float*n)();r=(ct.c_float*n)();type(self).chunked(a,l,r,n,64);return list(l)
        self.assertEqual(render(1.),render(0.))
    def peaks(self,vowel,shift=0.):
        """The three loudest resonances of a buzz (a 100 Hz pulse train) through one vowel held still."""
        n=FS//2;x=[.3 if i%480==0 else 0. for i in range(n)]
        y=self.held(x,{VOWEL:vowel,TARGET:vowel,RES:100.,SHIFT:shift,MODE:MORPH},())[n//4:]
        amp={f:tone(y,f) for f in range(200,4001,100)}
        tops=[f for f in amp if amp[f]>=amp.get(f-100,0) and amp[f]>=amp.get(f+100,0)]
        return sorted(sorted(tops,key=lambda f:-amp[f])[:3])
    def test_vowels_have_their_formants(self):
        # Harmonics of 100 Hz near each vowel's table (formant.c): A 730/1090/2440, I 270/2290/3010, U 300/870/2240.
        for vowel,want in ((0.,(700,1100,2400)),(50.,(300,2300,3000)),(100.,(300,900,2200))):
            got=self.peaks(vowel)
            for f in want:self.assertTrue(any(abs(f-g)<=200 for g in got),(vowel,got,want))
    def test_shift_moves_the_formants_up(self):
        low=self.peaks(0.);high=self.peaks(0.,12.)   # A's first formant, 730 Hz, goes up an octave
        self.assertLess(min(low),900);self.assertGreater(min(high),1200)
    def test_level_stays_near_unity(self):
        """LEVEL 50 is unity: a bright tone (a 110 Hz sawtooth) comes out within about 6 dB on every vowel. A tone that
        is mostly its fundamental comes out quieter, since no vowel has a formant down at 110 Hz."""
        x=[.3*sum(math.sin(2*math.pi*110*k*i/FS)/k for k in range(1,37)) for i in range(FS)]
        rin=math.sqrt(sum(v*v for v in x)/len(x))
        for vowel in (0.,25.,50.,75.,100.):
            y=self.held(x,{VOWEL:vowel,TARGET:vowel},())[FS//4:]
            rout=math.sqrt(sum(v*v for v in y)/len(y))
            self.assertLess(abs(20*math.log10(rout/rin)),6.,vowel)
    def test_touch_follows_the_playing(self):
        """TOUCH: a soft note stays near VOWEL, a hard one moves toward TARGET."""
        p={VOWEL:0.,TARGET:100.,GLIDE:10.,MODE:TOUCH}
        soft=self.held(sine(220,FS,.02),p,())[FS//2:];hard=self.held(sine(220,FS,.4),p,())[FS//2:]
        def gain(y,a):return math.sqrt(sum(v*v for v in y)/len(y))/(a/math.sqrt(2))
        self.assertNotAlmostEqual(gain(soft,.02),gain(hard,.4),places=1)
    def test_extremes_stay_finite(self):
        x=[(.9 if (i//54)%2 else -.9) for i in range(FS)]
        for p in ({RES:100.,SHIFT:12.,VOWEL:50.,TARGET:50.,LEVEL:100.},{RES:100.,SHIFT:-12.,VOWEL:100.,TARGET:0.,GLIDE:10.,MODE:TOUCH,LEVEL:100.}):
            y=self.held(x,p,(FS//4,FS//2))
            # A full-scale square wave at RES 100 and LEVEL 100 (twice unity) peaks near 4.5; FILTRAMP's peaks near 3.8.
            self.assertTrue(all(math.isfinite(v) and abs(v)<6. for v in y),p)
if __name__=='__main__':unittest.main()
