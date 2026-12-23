"""effects/powersag (POWERSAG): the Airwindows PowerSag2 port, through the bare kernel host
(tests/powersag_host.c). Block entry equals the per-sample entry bit for bit in every
chunk size; the float kernel follows a double model (one-pole average with the window's
centre of mass, gain sqrt(window) / sum held to 1, the original's INV/WET); playing
under the sag point passes at LEVEL; loud playing sinks, and a longer RANGE sags from a
lower level; SAG 0 is the dry signal; SAG -100 is only what the sag took away; silence
stays silence. Host evidence only."""
import math,unittest
from aw_kernel import Kernel,sine,bits,rms,FS
RANGE,SAG,LEVEL=range(3)
def params(range_=30,sag=100,level=50):return [float(range_),float(sag),float(level)]
def reference(x,p):
    A=max(0,min(1,p[0]/100));wet=max(-1,min(1,p[1]/100));lev=(p[2]*.02)**2
    win=int(A**4*16383)+1;coef=2/(1.08843537*win+1);fl=1/math.sqrt(win);avg=0.0;out=[]
    for v in x:
        avg=min(1.0,avg+coef*(abs(v)-avg));g=min(1.0,fl/avg) if avg>fl else 1.0
        dry=v*(1+wet) if wet<0 else v
        out.append(lev*(dry-(v-g*v)*wet))
    return out
class PowersagTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.k=Kernel('powersag','ps',3)
    def test_block_matches_sample(self):
        x=sine(8000,110,.6)
        for p in (params(),params(80,60,70),params(10,-100)):
            ref=bits(self.k.run(x,p))
            for ch in (1,7,32,64):self.assertEqual(bits(self.k.run(x,p,ch)),ref,(p,ch))
    def test_matches_double_model(self):
        x=[a+b for a,b in zip(sine(FS//2,82.4,.5),sine(FS//2,660,.1))]
        for p in (params(),params(100,100,60),params(5,-60),params(60,40)):
            y=self.k.run(x,p);r=reference(x,p)
            err=max(abs(a-b) for a,b in zip(y,r))
            self.assertLess(err,1e-3,(p,err))
    def test_quiet_playing_passes(self):
        x=sine(FS//2,196,.05)   # average 0.032, under 1 / sqrt(133) = 0.087
        for lev in (50,70):
            y=self.k.run(x,params(level=lev))
            self.assertLess(max(abs(b-a*(lev*.02)**2) for a,b in zip(x,y)),1e-6)
    def test_loud_playing_sinks(self):
        x=sine(FS//2,196,.5);tail=slice(FS//4,FS//2)
        short=rms(self.k.run(x,params(30))[tail])/rms(x[tail]);long_=rms(self.k.run(x,params(80))[tail])/rms(x[tail])
        self.assertLess(short,.6);self.assertLess(long_,short)
    def test_sag_zero_is_dry(self):
        x=sine(8000,110,.6);y=self.k.run(x,params(sag=0))
        self.assertEqual(bits(y),bits(x))
    def test_inverse_is_what_the_sag_took(self):
        x=sine(8000,110,.6);full=self.k.run(x,params(sag=100));inv=self.k.run(x,params(sag=-100))
        self.assertLess(max(abs(a-(b+c)) for a,b,c in zip(x,full,inv)),1e-6)
    def test_silence_stays_silence(self):
        y=self.k.run(sine(4000,110,.6)+[0.0]*FS,params(100))
        self.assertTrue(all(v==0.0 for v in y[-FS//2:]))
if __name__=='__main__':unittest.main()
