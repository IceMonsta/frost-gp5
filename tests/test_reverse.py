"""effects/reverse (REVERSE): a reverse reverb on the delay ring at half rate like TAPE, through
the real registry and the settled block entry. Host evidence only; its pedal DSP cost in
engine/load_budget.h comes from the ARM emulator (tools/shimmer_arm_bench.py)."""
import ctypes as ct,math,os,random,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
REVERSE=71;TAPE=42;RV6=19
FS=48000
CLEAR=16*64            # the ring is cleared over the first 16 blocks (dry meanwhile)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def ms(t):return int(t*FS/1000)
class ReverseTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/reverse_tests.dll' if os.name=='nt' else 'build/reverse_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_reverse_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_reset(REVERSE)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_reverse_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def burst(self,params,after=900):
        """A 5 ms noise burst once the ring is clear, MIX 100: returns the wash from the burst on."""
        r=random.Random(7);x=[0.]*CLEAR+[.5*r.uniform(-1,1) for _ in range(ms(5))]+[0.]*ms(after)
        p={2:100.};p.update(params);return self.render(x,p)[CLEAR:]
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(REVERSE),b'REVERSE');self.assertEqual(c.lib_parameter_count(REVERSE),5)
        self.assertEqual([c.lib_parameter_name(REVERSE,p) for p in range(5)],[b'TIME',b'SHAPE',b'MIX',b'TONE',b'QUALITY'])
        self.assertEqual([c.lib_bound(REVERSE,p,2) for p in range(5)],[400.,75.,50.,60.,0.])   # QUALITY STD by default
        self.assertEqual((c.lib_bound(REVERSE,0,0),c.lib_bound(REVERSE,0,1)),(100.,650.))
        self.assertEqual(c.lib_workspace(REVERSE),c.lib_workspace(TAPE))      # the delay ring, one delay per chain
        self.assertEqual(c.lib_category(REVERSE),c.lib_category(RV6))         # REVERB
    def test_dry_while_the_ring_clears(self):
        x=[.3*math.sin(2*math.pi*220*i/FS) for i in range(FS//2)]
        y=self.render(x,{2:100.})
        for i in range(CLEAR):self.assertAlmostEqual(y[i],0.,places=6)            # MIX 100 is all wash
        self.assertGreater(rms(y[FS//4:]),.05)                                  # the wash is there afterwards
        y=self.render(x,{2:0.})
        self.assertLess(max(abs(u-v) for u,v in zip(x,y)),1e-6)                 # MIX 0 is the dry guitar
    def test_the_wash_swells_up_and_stops_dead(self):
        for q in (0.,1.):
            y=self.burst({0:400.,1:100.,4:q})
            early,late,after=rms(y[ms(20):ms(120)]),rms(y[ms(300):ms(400)]),rms(y[ms(560):ms(760)])
            self.assertGreater(late,4*early,q)          # it grows towards TIME
            self.assertLess(after,.05*late,q)           # and is gone soon after it
    def test_shape_zero_is_a_flat_gated_wash(self):
        for q in (0.,1.):
            y=self.burst({0:400.,1:0.,4:q})
            early,late,after=rms(y[ms(40):ms(140)]),rms(y[ms(280):ms(380)]),rms(y[ms(560):ms(760)])
            self.assertLess(late/early,2.5,q);self.assertGreater(late/early,.4,q)
            self.assertLess(after,.05*late,q)
    def test_time_sets_the_length(self):
        for q in (0.,1.):
            short=self.burst({0:200.,1:100.,4:q});long=self.burst({0:600.,1:100.,4:q})
            self.assertLess(rms(short[ms(360):ms(460)]),.05*rms(short[ms(120):ms(200)]),q)
            self.assertGreater(rms(long[ms(480):ms(580)]),2*rms(long[ms(40):ms(140)]),q)
    def test_the_swell_has_no_holes(self):
        """HQ, a short burst, SHAPE 75: over the swell's second half the 10 ms level never drops
        more than 6 dB below its neighbours (the taps and long allpasses overlap)."""
        y=self.burst({0:600.,1:75.,4:1.},after=700)
        e=[20*math.log10(rms(y[k:k+441])+1e-9) for k in range(ms(300),ms(590),441)]
        for i in range(1,len(e)-1):self.assertGreater(e[i],min(e[i-1],e[i+1])-6.,i)
    def test_quality_change_clears_and_restarts(self):
        """QUALITY switched while the wash plays: 23 ms of dry only (the ring cleared for the
        other layout), then the wash again; nothing loud in between."""
        r=random.Random(9);x=[.3*r.uniform(-1,1) for _ in range(FS)]
        c=self.c;c.ne_reset(REVERSE);c.ne_set(0,300.);c.ne_set(2,100.)
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        h=FS//2;c.ne_render_reverse_block(a,b,h)
        c.ne_set(4,1.)
        c.ne_render_reverse_block(ct.cast(ct.byref(a,4*h),ct.POINTER(ct.c_float)),ct.cast(ct.byref(b,4*h),ct.POINTER(ct.c_float)),len(x)-h)
        y=list(b)
        self.assertLess(max(abs(v) for v in y[h+64:h+CLEAR]),1e-6)     # MIX 100: silent while clearing
        self.assertGreater(rms(y[h+ms(300):]),.05)
        self.assertLess(max(abs(v) for v in y),4.0)
    def test_wash_is_about_as_loud_as_the_guitar(self):
        """Guitar-like input (noise through one pole at 1.5 kHz): STD tops out near 5 kHz, so
        white noise would only measure the missing top."""
        r=random.Random(3);a=1-math.exp(-2*math.pi*1500/FS);z=0.;x=[]
        for _ in range(FS):z+=a*(.4*r.uniform(-1,1)-z);x.append(z)
        for shape,q in ((0.,0.),(100.,0.),(0.,1.),(100.,1.)):
            y=self.render(x,{0:300.,1:shape,2:100.,3:100.,4:q})
            g=20*math.log10(rms(y[FS//2:])/rms(x[FS//2:]))
            self.assertGreater(g,-6.,(shape,q));self.assertLess(g,3.,(shape,q))
    def test_block_entry_matches_the_sample_entry(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(30000)]
        for q in (0.,1.):
            p={0:250.,1:60.,3:30.,4:q}
            a,b=self.render(x,p,True),self.render(x,p,False)
            self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-4,q)
    def test_extremes_stay_bounded_and_go_silent(self):
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*(2*FS)
        for t,q in ((100.,0.),(650.,0.),(100.,1.),(650.,1.)):
            y=self.render(x,{0:t,1:100.,2:100.,3:100.,4:q})
            self.assertLess(max(abs(v) for v in y),6.0,(t,q))   # a periodic +/-0.9 square can line up with the taps (+13 dB)
            self.assertEqual(max(abs(v) for v in y[-FS//2:]),0.,(t,q))               # no feedback: exact silence
    def test_turning_time_glides(self):
        """TIME moved while the wash plays: no sample-to-sample jump bigger than the wash makes."""
        r=random.Random(5);x=[.3*r.uniform(-1,1) for _ in range(FS)]
        c=self.c;c.ne_reset(REVERSE);c.ne_set(0,200.);c.ne_set(2,100.)
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        h=FS//2;c.ne_render_reverse_block(a,b,h)
        c.ne_set(0,700.)
        c.ne_render_reverse_block(ct.cast(ct.byref(a,4*h),ct.POINTER(ct.c_float)),ct.cast(ct.byref(b,4*h),ct.POINTER(ct.c_float)),len(x)-h)
        y=list(b);steady=max(abs(y[i]-y[i-1]) for i in range(h//2,h));moving=max(abs(y[i]-y[i-1]) for i in range(h,h+FS//4))
        self.assertLess(moving,2*steady)
if __name__=='__main__':unittest.main()
