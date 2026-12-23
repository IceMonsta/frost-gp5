"""effects/lofi (LOFI): a lo-fi tape reverb on the delay ring (tank at quarter rate), through the
real registry and the settled block entry. Host evidence only; its pedal DSP cost in
engine/load_budget.h comes from the ARM emulator (tools/shimmer_arm_bench.py)."""
import ctypes as ct,math,os,random,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
LOFI=72;TAPE=42;RV6=19
FS=48000
CLEAR=16*64            # the ring is cleared over the first 16 blocks (no wet meanwhile)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def chord(n):          # a decaying low chord, like a strum
    return [.25*math.exp(-i/(.8*FS))*(math.sin(2*math.pi*110*i/FS)+.7*math.sin(2*math.pi*165*i/FS)+.5*math.sin(2*math.pi*220*i/FS)) for i in range(n)]
class LofiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/lofi_tests.dll' if os.name=='nt' else 'build/lofi_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_lofi_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.ne_render_stereo.argtypes=[ct.POINTER(ct.c_float)]*3+[ct.c_uint];c.ne_stereo.argtypes=[ct.c_uint,ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def tearDown(self):self.c.ne_stereo(0,1)
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_reset(LOFI)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_lofi_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(LOFI),b'LOFI');self.assertEqual(c.lib_parameter_count(LOFI),7)
        self.assertEqual([c.lib_parameter_name(LOFI,p) for p in range(7)],[b'DECAY',b'WEAR',b'TONE',b'MIX',b'SIZE',b'TAIL',b'QUALITY'])
        self.assertEqual([c.lib_bound(LOFI,p,2) for p in range(7)],[55.,45.,45.,35.,70.,0.,0.])   # QUALITY STD by default
        self.assertEqual(c.lib_workspace(LOFI),c.lib_workspace(TAPE))      # the delay ring, one delay per chain
        self.assertEqual(c.lib_category(LOFI),c.lib_category(RV6))         # REVERB
    def test_dry_while_the_ring_clears_then_reverb(self):
        x=[.3*math.sin(2*math.pi*220*i/FS) for i in range(FS)]
        y=self.render(x,{3:100.})
        for i in range(CLEAR):self.assertAlmostEqual(y[i],0.,places=6)
        self.assertGreater(rms(y[FS//2:]),.05)
        y=self.render(x,{3:0.})
        self.assertLess(max(abs(u-v) for u,v in zip(x,y)),1e-6)
    def test_decay_sets_the_tail_length(self):
        x=[0.]*CLEAR+chord(int(.5*FS))+[0.]*int(3*FS)
        short=self.render(x,{0:0.,3:100.});long=self.render(x,{0:100.,3:100.})
        seg=slice(CLEAR+int(1.5*FS),CLEAR+int(2*FS))
        self.assertGreater(rms(long[seg]),30*rms(short[seg]))
    def test_extremes_stay_bounded_and_end_in_exact_silence(self):
        """Loud pulses at DECAY 100, WEAR 100: the saturator holds the loop, which cannot
        self-oscillate; the tail and its hiss end in exact zero, with no DC left behind."""
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*int(16*FS)
        for p in ({0:100.,1:100.,2:100.,3:100.,4:100.},{0:100.,1:0.,2:100.,3:100.,4:100.},{0:100.,1:100.,2:0.,3:100.,4:0.},
                  {0:100.,1:100.,2:100.,3:100.,4:100.,6:1.},{0:100.,1:100.,2:0.,3:100.,4:0.,6:1.}):
            y=self.render(x,p)
            self.assertLess(max(abs(v) for v in y),2.0,p)
            self.assertEqual(max(abs(v) for v in y[-2*FS:]),0.,p)
    def test_silence_in_silence_out_even_with_wear(self):
        y=self.render([0.]*(2*FS),{1:100.,3:100.})
        self.assertEqual(max(abs(v) for v in y),0.)
    def test_wear_wobbles_the_pitch(self):
        """A held 440 Hz tone: with WEAR 0 the tail stays on 440 Hz, with WEAR 100 the wow and
        flutter spread it (less energy left in the exact bin)."""
        x=[.2*math.sin(2*math.pi*440*i/FS) for i in range(2*FS)]
        def purity(w):
            y=self.render(x,{0:70.,1:w,3:100.})[FS:FS+8192]
            def tone(f):
                s=sum(v*complex(math.cos(2*math.pi*f*i/FS),-math.sin(2*math.pi*f*i/FS)) for i,v in enumerate(y));return abs(s)
            return tone(440)/(tone(440)+tone(436)+tone(444)+tone(432)+tone(448))
        self.assertLess(purity(100.),.9*purity(0.))
    def test_stereo_sums_to_the_mono_output(self):
        c=self.c;x=[0.]*CLEAR+chord(FS)+[0.]*FS;p={0:70.,1:60.,3:100.}
        mono=self.render(x,p)
        c.ne_stereo(1,1);c.ne_reset(LOFI)
        for i,v in p.items():c.ne_set(i,v)
        a=(ct.c_float*len(x))(*x);L=(ct.c_float*len(x))();R=(ct.c_float*len(x))()
        c.ne_render_stereo(a,L,R,len(x))
        self.assertLess(max(abs(l+r-2*m) for l,r,m in zip(L,R,mono)),1e-5)
        side=[.5*(l-r) for l,r in zip(L,R)];mid=[.5*(l+r) for l,r in zip(L,R)]
        self.assertGreater(rms(side[CLEAR+FS:]),.3*rms(mid[CLEAR+FS:]))
    def test_block_entry_matches_the_sample_entry(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(30000)]
        for q in (0.,1.):
            p={0:80.,1:70.,2:30.,4:50.,6:q}
            a,b=self.render(x,p,True),self.render(x,p,False)
            self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-4,q)
    def test_std_and_hq_tails_match(self):
        """STD trims the tank, not the sound: the tail about as loud and as long as HQ's."""
        x=[0.]*CLEAR+chord(int(.5*FS))+[0.]*int(3*FS)
        for d in (55.,90.):
            hq=self.render(x,{0:d,3:100.,6:1.});std=self.render(x,{0:d,3:100.,6:0.})
            for k in range(4):
                seg=slice(CLEAR+int((.5+.5*k)*FS),CLEAR+int((1+.5*k)*FS))
                g=20*math.log10((rms(std[seg])+1e-12)/(rms(hq[seg])+1e-12))
                self.assertLess(abs(g),3.,(d,k))
    def test_quality_change_keeps_the_tail(self):
        """Same rate and ring: switching QUALITY while the tail rings does not cut it."""
        c=self.c;x=[0.]*CLEAR+chord(FS//2)+[0.]*FS
        c.ne_reset(LOFI);c.ne_set(0,80.);c.ne_set(3,100.)
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        h=CLEAR+FS//2+FS//8;c.ne_render_lofi_block(a,b,h);c.ne_set(6,1.)
        c.ne_render_lofi_block(ct.cast(ct.byref(a,4*h),ct.POINTER(ct.c_float)),ct.cast(ct.byref(b,4*h),ct.POINTER(ct.c_float)),len(x)-h)
        y=list(b);before=rms(y[h-2048:h]);after=rms(y[h:h+2048])
        self.assertGreater(after,.5*before);self.assertLess(after,2*before)
class LofiChain(unittest.TestCase):
    """TAIL through the real chain (engine/effect.c frost_tail_on): ON keeps the tail ringing
    after the slot is switched off, OFF fades it out."""
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/lofi_chain.dll' if os.name=='nt' else 'build/lofi_chain.so'),ROOT/'tests/library_host.c')))
        c.lib_set.argtypes=[ct.c_uint,ct.c_uint,ct.c_uint,ct.c_float]
        c.lib_process_stereo.argtypes=[ct.c_uint]+[ct.POINTER(ct.c_float)]*3+[ct.c_uint]
    def tail_after_off(self,tail):
        c=self.c;c.lib_init(0);a=(ct.c_uint*6)(LOFI,255,255,255,255,255)
        self.assertEqual(c.lib_configure(0,a,6),1)
        for i,v in {0:90.,3:100.,5:tail}.items():self.assertEqual(c.lib_set(0,0,i,v),1)
        self.assertEqual(c.lib_enable(0,0,1),1)
        def run(x):
            b=(ct.c_float*len(x))(*x);l=(ct.c_float*len(x))();r=(ct.c_float*len(x))()
            self.assertEqual(c.lib_process_stereo(0,b,l,r,len(x)),0);return list(l)
        run([0.]*CLEAR+chord(FS//2))
        self.assertEqual(c.lib_enable(0,0,0),1)
        return rms(run([0.]*FS)[FS//4:FS//2])
    def test_tail_on_rings_on_after_switch_off(self):
        on,off=self.tail_after_off(1.),self.tail_after_off(0.)
        self.assertGreater(on,1e-3)
        self.assertLess(off,.05*on)
if __name__=='__main__':unittest.main()
