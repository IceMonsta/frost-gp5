"""effects/clipper (CLIPPER, ID 76): TANH / CLIP / HEAVY clippers with ADAA1, through the real
registry and the settled block entry. Host evidence only; its pedal DSP cost in
engine/load_budget.h comes from the ARM emulator (tools/shimmer_arm_bench.py)."""
import ctypes as ct,json,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
CLIPPER=76;DS1=15
FS=48000
DRIVE,TONE,LEVEL,TYPE=range(4)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def tone(y,f):
    re=sum(v*math.cos(2*math.pi*f*i/FS) for i,v in enumerate(y));im=sum(v*math.sin(2*math.pi*f*i/FS) for i,v in enumerate(y))
    return math.hypot(re,im)*2/len(y)
class ClipperTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/clipper_tests.dll' if os.name=='nt' else 'build/clipper_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_clipper_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_reset(CLIPPER)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_clipper_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) for v in y));return y
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(CLIPPER),b'CLIPPER');self.assertEqual(c.lib_parameter_count(CLIPPER),5)
        self.assertEqual([c.lib_parameter_name(CLIPPER,p) for p in range(5)],[b'DRIVE',b'TONE',b'LEVEL',b'TYPE',b'INSTR'])
        self.assertEqual([c.lib_bound(CLIPPER,p,2) for p in range(5)],[50.,60.,50.,0.,0.])
        self.assertEqual(c.lib_category(CLIPPER),c.lib_category(DS1))    # DISTORTION
        self.assertEqual(c.lib_workspace(CLIPPER),0)                      # no ring
    def test_catalog(self):
        e=json.loads((ROOT/'web/effects-48k.json').read_text())['effects'][str(CLIPPER)]
        self.assertEqual(e['short'],'CLIPPER');self.assertEqual(e['params'][3]['labels'],['TANH','CLIP','HEAVY'])
    def test_clean_at_drive_zero(self):
        """DRIVE 0, TONE 100, LEVEL 50: a quiet note comes out at about its own level."""
        x=[.05*math.sin(2*math.pi*440*i/FS) for i in range(FS//2)]
        for t in (0.,1.):
            y=self.render(x,{DRIVE:0.,TONE:100.,TYPE:t})
            g=20*math.log10(rms(y[FS//4:])/rms(x[FS//4:]))
            self.assertLess(abs(g),1.5,(t,g))
    def test_bounded_at_full_drive(self):
        x=[.9*math.sin(2*math.pi*110*i/FS)+.3*math.sin(2*math.pi*1830*i/FS) for i in range(FS//2)]
        for t in (0.,1.,2.):
            y=self.render(x,{DRIVE:100.,TONE:100.,LEVEL:100.,TYPE:t})
            self.assertLess(max(abs(v) for v in y),3.0,t)                  # +12 dB LEVEL on a clipped (~0.5-0.7) signal
    def test_harmonics_by_type(self):
        """TANH has even harmonics (its offset), CLIP is symmetric (odd only), HEAVY is the most compressed."""
        n=9600;x=[.3*math.sin(2*math.pi*200*i/FS) for i in range(n+4800)]
        h={}
        for t in (0.,1.,2.):
            y=self.render(x,{DRIVE:70.,TONE:100.,TYPE:t})[4800:]
            h[t]=(tone(y,200),tone(y,400),tone(y,600),rms(y)/max(abs(v) for v in y))
        self.assertGreater(h[0][1],.05*h[0][0])          # TANH: a clear 2nd harmonic
        self.assertLess(h[1][1],.01*h[1][0])             # CLIP: no 2nd harmonic
        self.assertGreater(h[1][2],.05*h[1][0])          # CLIP: a clear 3rd
        self.assertGreater(h[2][3],h[0][3])              # HEAVY: squarer (higher rms / peak) than TANH
    def test_block_entry_matches_the_sample_entry(self):
        x=[.6*math.sin(2*math.pi*196*i/FS)*(1 if (i//5000)%2==0 else 0) for i in range(20000)]
        for t in (0.,1.,2.):
            a=self.render(x,{DRIVE:80.,TONE:40.,TYPE:t},True);b=self.render(x,{DRIVE:80.,TONE:40.,TYPE:t},False)
            self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-6,t)
    def test_silence_and_no_dc(self):
        """Silence in, exact silence out after the DC blocker settles; a clipped note leaves no DC."""
        x=[.8*math.sin(2*math.pi*150*i/FS) for i in range(FS)]+[0.]*(3*FS)
        for t in (0.,1.,2.):
            y=self.render(x,{DRIVE:100.,TYPE:t})
            self.assertLess(abs(sum(y[FS//4:FS])/(3*FS//4)),2e-3,t)       # no DC while playing
            self.assertEqual(max(abs(v) for v in y[-FS:]),0.,t)
    def test_type_change_is_clean(self):
        c=self.c;x=[.7*math.sin(2*math.pi*220*i/FS) for i in range(8192)]
        c.ne_reset(CLIPPER);c.ne_set(DRIVE,90.)
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        c.ne_render_clipper_block(a,b,4096);c.ne_set(TYPE,2.)
        c.ne_render_clipper_block(ct.cast(ct.byref(a,4*4096),ct.POINTER(ct.c_float)),ct.cast(ct.byref(b,4*4096),ct.POINTER(ct.c_float)),4096)
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<2. for v in y))
if __name__=='__main__':unittest.main()
