"""The momentary effects RICOCHET (97), FILTRAMP (98) and HAVOC (99) through the real registry, their workspaces and
their block entries (tests/new_effects_host.c). Host evidence only; the DSP costs in load_budget.h come from the ARM
emulator. """
import ctypes as ct,math,unittest
from new_effect_probe import F,FS,Probe,sine
HOLD=4
class Momentary(Probe):
    """Probe plus renders with HOLD switched between blocks."""
    def held(self,x,params,edges,chunk=64,sample=False):
        """edges: the samples at which HOLD toggles, starting off."""
        self.setup_effect(params);n=len(x);a=(ct.c_float*n)(*x);l=(ct.c_float*n)();r=(ct.c_float*n)()
        at=0;hold=0
        for end in list(edges)+[n]:
            self.assertEqual(self.c.ne_set(HOLD,float(hold)),1)
            if end>at:
                m=end-at
                args=(ct.cast(ct.byref(a,4*at),F),ct.cast(ct.byref(l,4*at),F),ct.cast(ct.byref(r,4*at),F),m)
                if sample:self.c.ne_render_stereo(*args)
                else:type(self).chunked(*args,chunk)
            at=end;hold^=1
        return list(l)
    def signal(self,n=4*FS):
        x=[.3*math.sin(2*math.pi*110*i/FS)+.3*math.sin(2*math.pi*440*i/FS) for i in range(n)]
        return x
    ON,OFF=FS,5*FS//2
    def test_block_equals_sample_and_stays_finite(self):
        x=self.signal()
        for p in self.SETS:
            want=self.held(x,p,(self.ON,self.OFF),sample=True)
            self.assertTrue(all(math.isfinite(v) and abs(v)<=2.5 for v in want),p)
            for chunk in (1,7,64):self.assertEqual(self.held(x,p,(self.ON,self.OFF),chunk),want,(p,chunk))
    def test_off_is_the_input_and_hold_at_load_does_nothing(self):
        x=self.signal(FS)
        self.assertEqual(self.held(x,self.SETS[0],()),self.floats(x))
        self.setup_effect(dict(self.SETS[0],**{}));self.assertEqual(self.c.ne_set(HOLD,1.),1)
        n=len(x);a=(ct.c_float*n)(*x);l=(ct.c_float*n)();r=(ct.c_float*n)();type(self).chunked(a,l,r,n,64)
        self.assertEqual(list(l),self.floats(x))
    def test_it_acts_while_held_without_clicks(self):
        x=sine(220,4*FS,.3)
        for p in self.SETS:
            y=self.held(x,p,(self.ON,self.OFF))
            self.assertNotEqual(y[self.ON+FS//4:self.OFF],self.floats(x[self.ON+FS//4:self.OFF]),p)
            for edge in (self.ON,self.OFF):
                self.assertLess(max(abs(y[i]-y[i-1]) for i in range(edge-2,edge+256)),.5,(p,edge))
class RicochetTests(Momentary,unittest.TestCase):
    TYPE=97;NAME='ricochet'
    SETS=[{0:1.,1:35.,2:25.,3:100.},{0:4.,1:500.,2:500.,3:50.},{0:0.,1:20.,2:1500.,3:100.}]
    def test_registry(self):self.check_registry(b'RICOCHET',['PITCH','RISE','FALL','MIX','HOLD','FOOT'],'MODULATION',workspace=True)
    def test_back_to_the_input(self):
        x=self.signal();y=self.held(x,self.SETS[0],(self.ON,self.OFF))
        self.assertEqual(y[-FS//2:],self.floats(x[-FS//2:]))
    def test_an_octave_down(self):
        x=sine(440,4*FS,.3);y=self.held(x,{0:1.,1:35.,2:25.,3:100.},(self.ON,self.OFF))[self.ON+FS//4:self.OFF]
        def ups(v):return sum(1 for a,b in zip(v,v[1:]) if a<0<=b)*FS/len(v)
        self.assertLess(ups(y),300.)
class FiltrampTests(Momentary,unittest.TestCase):
    TYPE=98;NAME='filtramp'
    SETS=[{0:85.,1:65.,2:35.,3:0.},{0:100.,1:100.,2:25.,3:1.},{0:0.,1:100.,2:1200.,3:2.},{0:100.,1:100.,2:35.,3:0.}]
    def test_registry(self):self.check_registry(b'FILTRAMP',['SWEEP','RES','SPEED','MODE','HOLD','FOOT','INSTR'],'MODULATION',workspace=False)
    def test_back_to_the_input(self):
        x=self.signal();y=self.held(x,self.SETS[0],(self.ON,self.OFF))
        self.assertEqual(y[self.OFF+FS//2:],self.floats(x[self.OFF+FS//2:]))
class HavocTests(Momentary,unittest.TestCase):
    TYPE=99;NAME='havoc'
    SETS=[{0:55.,1:60.,2:45.,3:55.},{0:20.,1:100.,2:100.,3:100.},{0:85.,1:0.,2:0.,3:0.}]
    def test_registry(self):self.check_registry(b'HAVOC',['TIME','CHAOS','TONE','TAIL','HOLD','FOOT'],'MODULATION',workspace=True)
    def test_tail_dies_away(self):
        x=self.signal(FS)+[0.]*(9*FS)
        for p in self.SETS:
            y=self.held(x,p,(FS//4,FS))
            self.assertLess(max(map(abs,y[-FS//2:])),1e-3,p)
if __name__=='__main__':unittest.main()
