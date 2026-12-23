"""effects/pitchdly (PITCHDLY): the Airwindows PitchDelay port, through the bare kernel host
(tests/pitchdly_host.c). The settled block entry must match the per-sample entry bit for bit
in every chunk size; MIX 0 must be the input bit for bit; the ring must be cleared after a
reset (no other effect's words come out); an impulse must come back at the time TIME sets;
PITCH 50 must keep a tone's pitch, PITCH about 86 must raise it an octave and about 24 lower
it one; REGEN 0 must give few repeats and REGEN 100 must stay bounded; silence must stay
silence. Registration is another change. Host evidence only."""
import ctypes as ct,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
FS=48000
TIME,REGEN,FREQ,RESO,PITCH,MIX=range(6)
N=16384
def sine(n,f,a=.3):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def bits(x):return [struct.pack('<f',v) for v in x]
def params(**k):
    p=[50.0,0.0,60.0,0.0,50.0,100.0]
    for name,v in k.items():p[globals()[name.upper()]]=float(v)
    return p
def speed(t):tk=1-t/100;return min(21,max(1,.91875+18.375*tk**4))
def level(x,f):
    """Goertzel: the amplitude of frequency f in x (Hann window)."""
    n=len(x);w=2*math.cos(2*math.pi*f/FS);a=b=0.0
    for i,v in enumerate(x):v*=.5-.5*math.cos(2*math.pi*i/n);a,b=v+w*a-b,a
    return math.sqrt(max(a*a+b*b-w*a*b,0.0))/n
class PitchdlyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/pitchdly_tests.dll' if os.name=='nt' else 'build/pitchdly_tests.so'),ROOT/'tests/pitchdly_host.c')))
        F=ct.POINTER(ct.c_float)
        c.pd_reset.argtypes=[ct.c_uint];c.pd_reset.restype=None
        c.pd_sample.argtypes=[F,F,ct.c_uint,F];c.pd_sample.restype=None
        c.pd_block.argtypes=[F,F,ct.c_uint,F,ct.c_uint];c.pd_block.restype=None
    def run_(self,x,p,which='pd_sample',chunk=64,garbage=0):
        c=self.c;c.pd_reset(garbage);n=len(x)
        xa=(ct.c_float*n)(*x);ya=(ct.c_float*n)();pa=(ct.c_float*6)(*p)
        if which=='pd_sample':c.pd_sample(xa,ya,n,pa)
        else:c.pd_block(xa,ya,n,pa,chunk)
        return list(ya)
    def test_block_matches_sample(self):
        x=sine(9000,330)
        for p in (params(),params(regen=80,pitch=86,time=20,reso=60),params(pitch=10,mix=50)):
            ref=bits(self.run_(x,p))
            for ch in (1,7,32,64):
                self.assertEqual(bits(self.run_(x,p,'pd_block',ch)),ref,(p,ch))
    def test_mix_zero_is_dry(self):
        x=sine(6000,220)
        self.assertEqual(bits(self.run_(x,params(mix=0,regen=90))),bits(x))
    def test_reset_clears_ring(self):
        y=self.run_([0.0]*FS,params(time=0),garbage=1)
        self.assertEqual(max(abs(v) for v in y),0.0)
    def test_echo_time(self):
        for t in (100,60,30):
            x=[0.0]*FS;x[2000]=1.0
            y=self.run_(x,params(time=t,freq=100))
            want=N/speed(t)*2
            pk=max(range(2100,len(y)),key=lambda i:abs(y[i]))
            self.assertLess(abs((pk-2000)-want),0.03*want+40,(t,pk-2000,want))
    def test_pitch(self):
        for knob,ratio in ((50,1.0),(86.2,2.0),(24.4,0.5)):
            x=sine(3*FS,440,.2)
            y=self.run_(x,params(time=100,pitch=knob,freq=100,mix=100))
            seg=y[FS:2*FS];want=level(seg,440*ratio)
            for other in (220,440,880):
                if other!=440*ratio:self.assertGreater(want,3*level(seg,other),(knob,other))
    def test_regen_bounded_and_decays(self):
        x=[0.0]*(4*FS);x[100]=1.0
        y=self.run_(x,params(time=10,regen=0,freq=100))
        self.assertLess(max(abs(v) for v in y[FS:]),1e-3)
        x=sine(FS,220,.5)+[0.0]*(3*FS)
        y=self.run_(x,params(time=10,regen=100,reso=100,pitch=80))
        self.assertTrue(all(math.isfinite(v) for v in y))
        self.assertLess(max(abs(v) for v in y),4.0)
    def test_null_ring_passes_dry(self):
        c=self.c;x=sine(6000,220)
        c.pd_null_ring()
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();p=(ct.c_float*6)(*params(time=0,pitch=0,regen=100))
        c.pd_block(a,b,len(x),p,64)
        self.assertEqual(bits(list(b)),bits(x))
    def test_stress_sweep_wraps_and_stays_bounded(self):
        x=sine(200000,110,.4)   # ~4.5 s: at TIME 0 / reverse pitch the head wraps constantly
        for time,pitch in ((0.,0.),(0.,100.),(0.,50.),(100.,0.),(50.,14.),(10.,90.)):
            y=self.run_(x,params(time=time,pitch=pitch,regen=100,mix=100))
            self.assertTrue(all(math.isfinite(v) for v in y),(time,pitch))
            self.assertLess(max(abs(v) for v in y),8.,(time,pitch))
    def test_silence(self):
        x=sine(2000,330)+[0.0]*(6*FS)
        y=self.run_(x,params(time=50,regen=30,freq=60))
        self.assertEqual(max(abs(v) for v in y[-FS:]),0.0)
if __name__=='__main__':unittest.main()
