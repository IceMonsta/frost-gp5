"""effects/fracture (FRACTURE): the Airwindows Fracture2 wavefolder port,
through the bare kernel host (tests/fracture_host.c, the exciter_host
pattern). The settled block entry must match the per-sample entry bit for
bit in every chunk size, MIX 0 must be the input times LEVEL bit for bit,
silence (also after loud playing and an impulse) must be exact silence,
the outputs must stay finite and bounded at the extremes (FRACTURE 4,
DRIVE 100, a hot input), the fold must be the original's curve (a sine
inside +/- pi/2, THRESH * sin + (1 - THRESH) beyond), a slow loud sine must
really fold (the original's shape), the ADAA must alias less than the
plain fold, and more FRACTURE must mean a brighter sound. The level against
the dry guitar at the defaults is printed. Registration is another change.
Host evidence only."""
import ctypes as ct,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
FS=48000
DRIVE,FRACT,THRESH,TONE,MIX,LEVEL=range(6)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def sine(n,f,a=.3):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def noise(n,a=1.,seed=7):
    out=[];r=seed
    for _ in range(n):
        r=(r*1664525+1013904223)&0xffffffff;out.append(a*(r/2147483648.0-1.0))
    return out
def pluck(n,f=110.,a=.4,seed=3):
    """A guitar-like note: a few harmonics, each decaying, the top ones faster."""
    return [a*math.exp(-i/(.9*FS))*sum(math.sin(2*math.pi*f*k*i/FS)*math.exp(-i*k/(1.5*FS))/k for k in range(1,9)) for i in range(n)]
def tone(x,f):
    s=c=0.
    for i,v in enumerate(x):
        w=2*math.pi*f*i/FS;s+=v*math.sin(w);c+=v*math.cos(w)
    return 2*math.hypot(s,c)/len(x)
def bits(x):return [struct.pack('<f',v) for v in x]
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
class FractureTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/fracture_tests.dll' if os.name=='nt' else 'build/fracture_tests.so'),ROOT/'tests/fracture_host.c')))
        c.fr_sample.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float)];c.fr_sample.restype=None
        c.fr_block.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float),ct.c_uint];c.fr_block.restype=None
        c.fr_curve.argtypes=[ct.c_float,ct.c_float];c.fr_curve.restype=ct.c_float
    def render(self,x,p,which='fr_sample',chunk=64,reset=True):
        c=self.c
        if reset:c.fr_reset()
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();q=(ct.c_float*len(p))(*p)
        (c.fr_block(a,b,len(x),q,chunk) if which=='fr_block' else c.fr_sample(a,b,len(x),q))
        return list(b)
    def params(self,drive=40.,fract=0.,thresh=50.,tone_=60.,mix=100.,level=50.):return [drive,fract,thresh,tone_,mix,level]
    def test_block_entry_equals_the_sample_entry_in_every_chunk(self):
        x=[u+v for u,v in zip(noise(6000,.4),sine(6000,220.5,.5))]
        for fract in (0.,2.,4.):
            for thresh in (0.,50.,100.):
                p=self.params(drive=70.,fract=fract,thresh=thresh)
                ref=bits(self.render(x,p))
                for chunk in (1,7,64):self.assertEqual(bits(self.render(x,p,'fr_block',chunk)),ref,(fract,thresh,chunk))
    def test_mix_zero_is_the_input_times_level(self):
        x=[f32(v) for v in noise(3000,.8)]
        self.assertEqual(bits(self.render(x,self.params(drive=100.,fract=4.,mix=0.))),bits(x))
        y=self.render(x,self.params(mix=0.,level=100.))
        self.assertEqual(bits(y),bits([f32(4.*v) for v in x]))
    def test_silence_stays_silence(self):
        p=self.params(drive=100.,fract=3.,thresh=100.,tone_=0.)
        self.assertEqual(max(map(abs,self.render([0.]*5000,p))),0.)
        y=self.render(noise(4000,1.)+[1.]+[0.]*30000,p)
        self.assertEqual(max(map(abs,y[-4096:])),0.)
    def test_finite_and_bounded_at_the_extremes(self):
        x=noise(20000,4.)+sine(20000,3000.,3.9)
        for fract in (0.,4.):
            for thresh in (0.,100.):
                y=self.render(x,self.params(drive=100.,fract=fract,thresh=thresh,tone_=100.,level=100.))
                self.assertTrue(all(math.isfinite(v) for v in y))
                self.assertLess(max(map(abs,y)),4.*.28*1.001)   # LEVEL 100 = x4, the fold never leaves +/- 1
    def test_the_fold_is_the_originals_curve(self):
        for thr in (0.,.37,1.):
            for i in range(-400,401):
                v=i*.08   # +/- 32
                want=math.sin(v) if abs(v)<=math.pi/2 else thr*math.sin(v)+(1-thr)*(1 if v>0 else -1)
                self.assertAlmostEqual(self.c.fr_curve(v,thr),want,delta=2e-5,msg=(v,thr))
    def test_a_slow_loud_sine_folds_like_the_original(self):
        """A 50 Hz sine driven to 3 pi / 2 at its peak, THRESH 100, TONE open: the output follows sin(u)
        (it turns back down past pi/2 and goes negative past pi), correlation > 0.995."""
        n=9600;x=sine(n,50.,.5);drive=1.5*math.pi/.5;knob=math.log2(drive)/.06
        y=self.render(x,self.params(drive=knob,thresh=100.,tone_=100.,level=50.))
        want=[math.sin(f32(v*f32(2**(knob*.06)))) for v in x]
        a=y[2000:];b=want[2000:]
        corr=sum(p*q for p,q in zip(a,b))/math.sqrt(sum(p*p for p in a)*sum(q*q for q in b))
        self.assertGreater(corr,.995)
        peak=max(range(2000,2000+882),key=lambda i:x[i])
        self.assertLess(y[peak],0.)   # sin(3 pi / 2) = -1: the top of the input comes out at the bottom
        self.assertLess(y[peak],-.2)   # about -0.28: the wet makeup times sin = -1
    def test_adaa_aliases_less_than_the_plain_fold(self):
        """A 3,997 Hz sine folded hard: the energy away from its harmonics (aliases) against a plain sin() fold."""
        n=4800;f=3997.;x=sine(n+400,f,.5)
        p=self.params(drive=70.,thresh=100.,tone_=100.,level=50.)
        y=self.render(x,p)[400:]
        d=f32(2**(70*.06));plain=[.28*math.sin(f32(v*d)) for v in x][400:]
        def alias_ratio(s):
            harm=sum(tone(s,k*f)**2/2 for k in range(1,6) if k*f<FS/2)
            return 1-harm/(rms(s)**2)
        a,b=alias_ratio(y),alias_ratio(plain)
        print('aliased share of the energy: ADAA %.3f, plain %.3f'%(a,b))
        self.assertLess(a,.8*b)
    def test_more_fracture_is_brighter(self):
        x=sine(9600,220.,.3);last=0.
        for fract in (0.,1.,2.,3.):
            y=self.render(x,self.params(drive=55.,fract=fract,thresh=100.,tone_=100.))[1000:]
            hi=sum(tone(y,220.*k)**2 for k in range(5,20))/sum(tone(y,220.*k)**2 for k in range(1,20))
            self.assertGreater(hi,last,fract);last=hi
    def test_level_against_the_dry_guitar(self):
        """Printed, not asserted beyond a sanity window: the wet makeup was set so the defaults sit near the dry note."""
        x=pluck(3*FS);y=self.render(x,self.params())
        db=20*math.log10(rms(y)/rms(x))
        print('FRACTURE defaults on a plucked note: %.1f dB against dry'%db)
        self.assertLess(abs(db),6.)
if __name__=='__main__':unittest.main()
