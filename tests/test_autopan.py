"""effects/autopan (AUTOPAN): the Airwindows AutoPan port, through the bare
kernel host (tests/autopan_host.c). The settled block entry must match the
per-sample entry bit for bit, in mono and in stereo, in every chunk size;
left + right must be exactly twice the mono output; DEPTH 0 must be the
input bit for bit; PHASE 0 must be a left-right pan whose mono sum stays
put, PHASE 100 a tremolo with both sides equal, PHASE 50 the swirl (the two
sides a quarter cycle apart); with DRIFT 0 the sweep must stay on the tapped
tempo, with DRIFT 100 each cycle must take its own time within the
original's spread; the gain must glide without steps, and silence must stay
silence. Registration is another change. Host evidence only."""
import ctypes as ct,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
FS=48000
RATE,DEPTH,PHASE,DRIFT=range(4)
def sine(n,f,a=.3):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def bits(x):return [struct.pack('<f',v) for v in x]
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
def peaks(x):
    """The top of each sweep of a slow curve: the highest sample of every run above 90 % of the range."""
    hi=max(x);lo=min(x);t=lo+.9*(hi-lo);out=[];i=0
    while i<len(x):
        if x[i]>t:
            j=i
            while j<len(x) and x[j]>t:j+=1
            out.append(max(range(i,j),key=lambda k:x[k]));i=j
        else:i+=1
    return out
class AutopanTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/autopan_tests.dll' if os.name=='nt' else 'build/autopan_tests.so'),ROOT/'tests/autopan_host.c')))
        F=ct.POINTER(ct.c_float)
        c.ap_sample.argtypes=[F,F,F,ct.c_uint,F];c.ap_sample.restype=None
        c.ap_block.argtypes=[F,F,F,ct.c_uint,F,ct.c_uint];c.ap_block.restype=None
        c.ap_stereo.argtypes=[ct.c_uint,ct.c_uint];c.ap_stereo.restype=None
    def run_(self,x,p,stereo,which='ap_sample',chunk=64):
        c=self.c;c.ap_reset();c.ap_stereo(1 if stereo else 0,1)
        a=(ct.c_float*len(x))(*x);l=(ct.c_float*len(x))();r=(ct.c_float*len(x))();q=(ct.c_float*len(p))(*p)
        (c.ap_block(a,l,r,len(x),q,chunk) if which=='ap_block' else c.ap_sample(a,l,r,len(x),q))
        return list(l),list(r)
    def mono(self,x,p,**k):return self.run_(x,p,False,**k)[0]
    def stereo(self,x,p,**k):return self.run_(x,p,True,**k)
    def params(self,rate=.5,depth=100.,phase=0.,drift=100.):return [rate,depth,phase,drift]
    def test_block_entry_equals_the_sample_entry(self):
        x=sine(3*FS,330.,.5)
        for p in (self.params(rate=7.3,phase=0.),self.params(rate=3.,phase=37.,drift=60.),self.params(rate=9.9,phase=100.,depth=55.)):
            ref=bits(self.mono(x,p))
            refl,refr=self.stereo(x,p)
            for chunk in (1,13,64):
                self.assertEqual(bits(self.mono(x,p,which='ap_block',chunk=chunk)),ref,(p,chunk))
                l,r=self.stereo(x,p,which='ap_block',chunk=chunk);self.assertEqual((bits(l),bits(r)),(bits(refl),bits(refr)),(p,chunk))
    def test_left_plus_right_is_twice_the_mono_output(self):
        x=sine(2*FS,220.,.6)
        for ph in (0.,50.,100.):
            p=self.params(rate=4.,phase=ph);m=self.mono(x,p);l,r=self.stereo(x,p)
            self.assertLess(max(abs(a+b-2*c) for a,b,c in zip(l,r,m)),1e-6,ph)
    def test_depth_zero_is_the_input(self):
        x=[f32(v) for v in sine(FS,440.,.7)]
        l,r=self.stereo(x,self.params(rate=5.,depth=0.));self.assertEqual(bits(l),bits(x));self.assertEqual(bits(r),bits(x))
    def test_phase_zero_pans_and_the_mono_sum_stays_put(self):
        x=[.5]*(4*FS);p=self.params(rate=1.,phase=0.,drift=0.)
        m=self.mono(x,p);self.assertLess(max(abs(v-.5) for v in m),1e-6)
        l,r=self.stereo(x,p)
        self.assertGreater(max(l),.99);self.assertLess(min(l),.01);self.assertGreater(max(r),.99);self.assertLess(min(r),.01)
        self.assertLess(max(abs(a+b-1.) for a,b in zip(l,r)),1e-6)   # always opposite: one side up, the other down
    def test_phase_hundred_is_a_tremolo(self):
        x=[.5]*(2*FS);p=self.params(rate=2.,phase=100.,drift=0.)
        l,r=self.stereo(x,p);self.assertEqual(bits(l),bits(r))
        m=self.mono(x,p);self.assertGreater(max(m),.99);self.assertLess(min(m),.01)
    def test_phase_fifty_is_the_swirl(self):
        """A quarter cycle apart: the two sides' swings are uncorrelated over whole cycles, and the right one leads."""
        x=[.5]*(4*FS);l,r=self.stereo(x,self.params(rate=1.,phase=50.,drift=0.))
        a=[v-.5 for v in l[:4*FS]];b=[v-.5 for v in r[:4*FS]]
        corr=sum(p*q for p,q in zip(a,b))/math.sqrt(sum(p*p for p in a)*sum(q*q for q in b))
        self.assertLess(abs(corr),.01)
        pl,pr=peaks(l),peaks(r);self.assertAlmostEqual((pl[1]-pr[1])/FS,.25,delta=.002)
    def test_drift_zero_stays_on_the_tapped_tempo(self):
        """RATE 2 HZ (120 BPM), DRIFT 0: the 40th sweep peaks on time to a few samples."""
        x=[.5]*(21*FS);l,_=self.stereo(x,self.params(rate=2.,phase=0.,drift=0.))
        pk=peaks(l);gaps=[b-a for a,b in zip(pk,pk[1:])]
        self.assertLess(max(abs(g-FS/2) for g in gaps),3)
        self.assertLess(abs((pk[40]-pk[0])-40*FS/2),4)
    def test_drift_hundred_varies_every_cycle_within_the_originals_spread(self):
        x=[.5]*(60*FS);l,_=self.stereo(x,self.params(rate=2.,phase=0.,drift=100.))
        pk=peaks(l);gaps=[(b-a)/(FS/2) for a,b in zip(pk,pk[1:])]
        self.assertGreater(len(set(round(g,3) for g in gaps)),len(gaps)//2)
        self.assertGreater(min(gaps),1/1.2361-.01);self.assertLess(max(gaps),1/.76394+.01)
        mean=sum(gaps)/len(gaps);print('DRIFT 100: %d cycles, %.3f .. %.3f of the nominal time, mean %.3f'%(len(gaps),min(gaps),max(gaps),mean))
        self.assertAlmostEqual(mean,1.,delta=.1)
    def test_the_gain_glides(self):
        """No steps: at 10 HZ a full-scale sweep moves each side by at most 2 pi f / fs (+ the drift) a sample."""
        x=[1.]*(3*FS);l,r=self.stereo(x,self.params(rate=10.,phase=30.,drift=100.))
        step=max(max(abs(b-a) for a,b in zip(l,l[1:])),max(abs(b-a) for a,b in zip(r,r[1:])))
        self.assertLess(step,2*math.pi*10/FS*1.25)
    def test_silence(self):
        l,r=self.stereo([0.]*FS,self.params(rate=10.));self.assertEqual(max(map(abs,l+r)),0.)
if __name__=='__main__':unittest.main()
