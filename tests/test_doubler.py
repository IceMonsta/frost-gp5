"""effects/doubler (DOUBLER, ID 77): a randomly drifting copy on the modulation ring, through the
real registry and the settled block entry. Host evidence only; its pedal DSP cost in
engine/load_budget.h comes from the ARM emulator (tools/shimmer_arm_bench.py)."""
import ctypes as ct,json,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
DOUBLER=77;CE2=22
FS=48000
TIGHT,DETUNE,MIX,WIDTH=range(4)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def note(n,f=196.0):return [.3*math.sin(2*math.pi*f*i/FS)*math.exp(-i/(1.2*FS)) for i in range(n)]
class DoublerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/doubler_tests.dll' if os.name=='nt' else 'build/doubler_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_doubler_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.ne_render_stereo.argtypes=[ct.POINTER(ct.c_float)]*3+[ct.c_uint];c.ne_stereo.argtypes=[ct.c_uint,ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def tearDown(self):self.c.ne_stereo(0,1)
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_reset(DOUBLER)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_doubler_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) for v in y));return y
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(DOUBLER),b'DOUBLER');self.assertEqual(c.lib_parameter_count(DOUBLER),4)
        self.assertEqual([c.lib_parameter_name(DOUBLER,p) for p in range(4)],[b'TIGHT',b'DETUNE',b'MIX',b'WIDTH'])
        self.assertEqual([c.lib_bound(DOUBLER,p,2) for p in range(4)],[40.,40.,50.,100.])
        self.assertEqual(c.lib_workspace(DOUBLER),c.lib_workspace(CE2))      # the modulation ring
        self.assertEqual(c.lib_category(DOUBLER),c.lib_category(CE2))        # MODULATION
    def test_catalog(self):
        e=json.loads((ROOT/'web/effects-48k.json').read_text())['effects'][str(DOUBLER)]
        self.assertEqual(e['short'],'DOUBLER');self.assertEqual([p['name'] for p in e['params']],['TIGHT','DETUNE','MIX','WIDTH'])
    def test_mix_zero_is_dry(self):
        x=note(FS//2);y=self.render(x,{MIX:0.})
        self.assertLess(max(abs(u-v) for u,v in zip(x,y)),1e-6)
    def test_the_double_is_late_and_level_is_kept(self):
        """MIX 100: a click comes back 10..40 ms later; MIX 50 keeps about the dry level (constant power)."""
        x=[0.]*FS;x[2000]=.5
        y=self.render(x,{MIX:100.,TIGHT:100.})
        peak=max(range(len(y)),key=lambda i:abs(y[i]))
        self.assertGreater(peak-2000,int(.009*FS));self.assertLess(peak-2000,int(.041*FS))
        g=[.2*math.sin(2*math.pi*330*i/FS)*(1+.3*math.sin(2*math.pi*2.3*i/FS)) for i in range(FS)]
        y=self.render(g,{MIX:50.})
        d=20*math.log10(rms(y[FS//4:])/rms(g[FS//4:]))
        self.assertLess(abs(d),3.5,d)
    def test_timing_drifts(self):
        """The copy's delay moves over time (a second take, not a fixed slapback)."""
        x=[0.]*(3*FS)
        for k in range(0,3*FS-1000,FS//4):x[k]=.5
        y=self.render(x,{MIX:100.,TIGHT:100.,DETUNE:100.})
        lags=[]
        for k in range(0,3*FS-4000,FS//4):
            seg=y[k:k+int(.045*FS)];lags.append(max(range(len(seg)),key=lambda i:abs(seg[i])))
        self.assertGreater(max(lags)-min(lags),int(.003*FS),lags)
    def test_block_entry_matches_the_sample_entry(self):
        x=note(FS)
        p={TIGHT:70.,DETUNE:80.,MIX:60.}
        a=self.render(x,p,True);b=self.render(x,p,False)
        self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-6)
    def test_stereo_sums_to_the_mono_output(self):
        c=self.c;x=note(FS);p={MIX:50.,WIDTH:100.}
        mono=self.render(x,p)
        c.ne_stereo(1,1);c.ne_reset(DOUBLER)
        for i,v in p.items():c.ne_set(i,v)
        a=(ct.c_float*len(x))(*x);L=(ct.c_float*len(x))();R=(ct.c_float*len(x))()
        c.ne_render_stereo(a,L,R,len(x))
        self.assertLess(max(abs(l+r-2*m) for l,r,m in zip(L,R,mono)),1e-5)
        side=rms([.5*(l-r) for l,r in zip(L,R)][FS//4:]);mid=rms(mono[FS//4:])
        self.assertGreater(side,.5*mid)                                   # wide: dry left, double right
    def test_wet_voice_is_high_passed_and_bright(self):
        def level(freq):
            x=[.3*math.sin(2*math.pi*freq*i/FS) for i in range(FS)]
            y=self.render(x,{MIX:100.})
            return rms(y[FS//2:])/rms(x[FS//2:])
        low,mid,high=level(82.),level(1000.),level(8000.)
        self.assertLess(low,.6,low)          # 180 Hz HP on the double: wet lows mostly gone
        self.assertGreater(mid,.8,mid)
        self.assertGreater(high,.7,high)     # no LP on the double (the old 7 kHz one rolled the top off)
    def test_mono_sum_does_not_boost_the_lows(self):
        x=[.3*math.sin(2*math.pi*55.*i/FS) for i in range(FS)]
        y=self.render(x,{MIX:50.})
        r=rms(y[FS//2:])/rms(x[FS//2:])
        self.assertLess(r,1.05,r)            # no low-end thump over the dry when engaged
    def test_silence_stays_silent(self):
        y=self.render([0.]*FS,{MIX:100.,DETUNE:100.})
        self.assertEqual(max(abs(v) for v in y),0.)
if __name__=='__main__':unittest.main()
