"""effects/tape (TAPE) QUALITY: 0 = HQ (the echo at 22,050 Hz, the sound presets had before the
switch), 1 = STD (11,025 Hz, about half the DSP). Through the real registry and the settled
block entry. Host evidence only; the DSP costs in engine/load_budget.h come from the ARM
emulator (tools/shimmer_arm_bench.py)."""
import ctypes as ct,math,os,random,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
TAPE=42
FS=48000
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def ms(t):return int(t*FS/1000)
class TapeQualityTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/tape_quality.dll' if os.name=='nt' else 'build/tape_quality.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        c.ne_render.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def render(self,x,params,chunk=64):
        """chunk 64: the block entry as on the pedal; chunk 1: one sample at a time."""
        c=self.c;c.ne_reset(TAPE)
        for i,v in params.items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        y=[]
        for i in range(0,len(x),chunk):
            seg=x[i:i+chunk];a=(ct.c_float*len(seg))(*seg);b=(ct.c_float*len(seg))()
            c.ne_render(a,b,len(seg));y+=list(b)
        self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def test_registry_quality_after_tail_hq_by_default(self):
        c=self.c;self.assertEqual(c.lib_parameter_count(TAPE),8)
        self.assertEqual(c.lib_parameter_name(TAPE,6),b'TAIL');self.assertEqual(c.lib_parameter_name(TAPE,7),b'QUALITY')
        self.assertEqual(c.lib_bound(TAPE,7,2),0.)       # 0 = HQ: presets saved before the switch keep their sound
    def test_the_echo_comes_at_time_in_both_qualities(self):
        x=[0.]*200+[.5]+[0.]*ms(700)
        for q in (0.,1.):
            y=self.render(x,{0:300.,1:0.,2:100.,7:q})
            k=max(range(len(y)),key=lambda i:abs(y[i]))
            self.assertLess(abs(k-200-ms(300)),ms(1.5),q)  # within 1.5 ms (the resampling's delay)
    def test_std_is_darker(self):
        r=random.Random(4);x=[.2*r.uniform(-1,1) for _ in range(FS)]
        def top(q):
            y=self.render(x,{0:100.,1:0.,2:100.,3:0.,4:0.,7:q})[ms(200):]
            return rms([y[i]-y[i-1] for i in range(1,len(y))])/rms(y)   # high-frequency share
        self.assertLess(top(1.),.8*top(0.))
    def test_full_feedback_and_drive_stay_bounded(self):
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*(3*FS)
        for q in (0.,1.):
            y=self.render(x,{0:120.,1:100.,2:100.,3:100.,4:0.,5:100.,7:q})
            self.assertLess(max(abs(v) for v in y),4.0,q)
    def test_block_entry_matches_the_sample_entry(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(30000)]
        for q in (0.,1.):
            p={0:250.,1:60.,2:50.,3:60.,5:40.,7:q}
            a,b=self.render(x,p,64),self.render(x,p,1)
            self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-6,q)
    def test_turning_time_glides(self):
        r=random.Random(5);x=[.3*r.uniform(-1,1) for _ in range(FS)]
        for q in (0.,1.):
            c=self.c;c.ne_reset(TAPE);c.ne_set(0,150.);c.ne_set(1,50.);c.ne_set(2,100.);c.ne_set(7,q)
            a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
            h=FS//2;c.ne_render(a,b,h);c.ne_set(0,700.)
            c.ne_render(ct.cast(ct.byref(a,4*h),ct.POINTER(ct.c_float)),ct.cast(ct.byref(b,4*h),ct.POINTER(ct.c_float)),len(x)-h)
            y=list(b);steady=max(abs(y[i]-y[i-1]) for i in range(h//2,h));moving=max(abs(y[i]-y[i-1]) for i in range(h,h+FS//4))
            self.assertLess(moving,2*steady,q)
    def test_quality_change_starts_an_empty_tape(self):
        x=[0.]*200+[.5]+[0.]*ms(900)
        c=self.c;c.ne_reset(TAPE);c.ne_set(0,300.);c.ne_set(1,80.);c.ne_set(2,100.)
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        h=ms(400);c.ne_render(a,b,h);c.ne_set(7,1.)
        c.ne_render(ct.cast(ct.byref(a,4*h),ct.POINTER(ct.c_float)),ct.cast(ct.byref(b,4*h),ct.POINTER(ct.c_float)),len(x)-h)
        y=list(b)
        self.assertGreater(max(abs(v) for v in y[:h]),.02)       # the first echo, HQ
        self.assertLess(max(abs(v) for v in y[h+64:]),1e-6)      # STD starts empty: the repeats are gone
if __name__=='__main__':unittest.main()
