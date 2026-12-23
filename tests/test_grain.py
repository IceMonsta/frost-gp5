"""GRAIN (113): the granular delay, through the real registry and its block entry (tests/new_effects_host.c).
Host evidence only; the DSP cost in load_budget.h is an estimate until the pedal measures it."""
import ctypes as ct,math,unittest
from new_effect_probe import FS,Probe,rms,sine,tone
TIME,SIZE,DENSITY,PITCH,REVERSE,SPRAY,FEEDBACK,QUALITY,MIX=range(9)
ECO,HQ=0.,1.
def peak(y,lo,hi):return max(range(int(lo),int(hi)+1),key=lambda f:tone(y,f))
class GrainTests(Probe,unittest.TestCase):
    TYPE=113;NAME='grain'
    SETS=[{},{QUALITY:HQ,DENSITY:2.,PITCH:3.,REVERSE:50.,SPRAY:100.},{DENSITY:0.,PITCH:2.,FEEDBACK:90.,TIME:20.,SIZE:20.},{QUALITY:HQ,TIME:918.,SIZE:200.,MIX:30.}]
    def test_registry(self):
        self.check_registry(b'GRAIN',['TIME','SIZE','DENSITY','PITCH','REVERSE','SPRAY','FEEDBACK','QUALITY','MIX'],'DELAY',workspace=True)
        self.assertEqual(self.c.lib_parameter_count(self.TYPE),9)
    def test_block_equals_sample(self):
        for params in self.SETS:self.check_parity(params)
    def test_mix_zero_is_the_input(self):
        x=sine(220.,FS//2,.3);self.assertEqual(self.render(x,{MIX:0.,FEEDBACK:90.}),self.floats(x))
    def test_silence_stays_silence(self):
        self.assertEqual(self.render([0.]*FS,{FEEDBACK:90.}),[0.]*FS)
    def test_grains_start_after_time(self):
        """A burst at the start comes back about TIME later, not before (the ring is never read past what was written)."""
        for q in (ECO,HQ):
            x=sine(330.,FS//10,.3)+[0.]*FS
            y=self.render(x,{TIME:400.,SIZE:60.,DENSITY:2.,SPRAY:0.,MIX:100.,QUALITY:q})
            self.assertLess(rms(y[FS//10:int(.38*FS)]),1e-4,q)
            self.assertGreater(rms(y[int(.4*FS):int(.5*FS)]),.02,q)
    def test_pitch(self):
        x=sine(220.,2*FS,.3)
        for q in (ECO,HQ):
            for k,f in ((0.,110.),(1.,220.),(2.,440.)):
                y=self.render(x,{PITCH:k,SIZE:200.,DENSITY:0.,SPRAY:0.,QUALITY:q,MIX:100.})[FS:2*FS]   # one long grain at a time: the clearest pitch
                self.assertLess(abs(peak(y,f*.9,f*1.1)-f),f*.03,(q,k))
                self.assertGreater(tone(y,f),2*tone(y,220. if f!=220. else 440.),(q,k))
    def test_feedback_makes_it_last(self):
        x=sine(220.,FS//4,.3)+[0.]*(2*FS)
        dry=self.render(x,{FEEDBACK:0.,TIME:200.,MIX:100.});wet=self.render(x,{FEEDBACK:90.,TIME:200.,MIX:100.})
        late=slice(int(1.2*FS),int(1.6*FS))
        self.assertLess(rms(dry[late]),1e-4);self.assertGreater(rms(wet[late]),1e-3)
    def test_quality_change_starts_again(self):
        x=sine(220.,FS,.3);n=FS//2
        self.setup_effect({QUALITY:ECO});a=(ct.c_float*n)(*x[:n]);l=(ct.c_float*n)();r=(ct.c_float*n)();type(self).chunked(a,l,r,n,64)
        self.assertEqual(self.c.ne_set(QUALITY,HQ),1);a=(ct.c_float*n)(*x[n:]);l2=(ct.c_float*n)();type(self).chunked(a,l2,r,n,64)
        y=list(l2);self.assertTrue(all(map(math.isfinite,y)))
        self.assertLess(rms(y[:int(.25*FS)]),rms(x)*0.6)   # the HQ ring starts empty: the first TIME is mostly dry
    def test_level(self):
        x=sine(220.,2*FS,.3)
        for d in (0.,1.,2.):
            y=self.render(x,{DENSITY:d,SPRAY:0.,MIX:100.})[FS:2*FS]
            g=20*math.log10(rms(y)/rms(x[FS:]))
            self.assertLess(abs(g),4.,(d,g))
if __name__=='__main__':unittest.main()
