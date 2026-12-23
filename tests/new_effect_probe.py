"""What test_octavia, test_slicer and test_opto share: renders through tests/new_effects_host.c's block entries."""
import ctypes as ct,json,math,os,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
FS=48000;F=ct.POINTER(ct.c_float)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def sine(f,n,a=.2):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def tone(y,f):
    """Amplitude of one frequency (Hann window)."""
    n=len(y);w=2*math.pi*f/FS;a=b=0.
    for i,v in enumerate(y):h=v*(1-math.cos(2*math.pi*i/n));a+=h*math.cos(w*i);b+=h*math.sin(w*i)
    return 2*math.hypot(a,b)/n
class Probe:
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/%s_tests'%cls.NAME+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float];c.ne_render.argtypes=[F,F,ct.c_uint];c.ne_render_stereo.argtypes=[F,F,F,ct.c_uint]
        cls.chunked=getattr(c,'ne_render_%s_chunked'%cls.NAME);cls.chunked.argtypes=[F,F,F,ct.c_uint,ct.c_uint];cls.chunked.restype=None
        c.lib_name.restype=c.lib_parameter_name.restype=ct.c_char_p
    def tearDown(self):self.c.ne_stereo(0,1)
    @staticmethod
    def floats(x):return list((ct.c_float*len(x))(*x))
    def setup_effect(self,params):
        self.c.ne_reset(self.TYPE)
        for i,v in (params or {}).items():self.assertEqual(self.c.ne_set(i,v),1,(i,v))
    def stereo(self,x,params=None,chunk=64,output=1):
        self.c.ne_stereo(output,1);self.setup_effect(params);n=len(x);a=(ct.c_float*n)(*x);l=(ct.c_float*n)();r=(ct.c_float*n)()
        type(self).chunked(a,l,r,n,chunk);self.c.ne_stereo(0,1);l,r=list(l),list(r)
        self.assertTrue(all(map(math.isfinite,l)) and all(map(math.isfinite,r)));return l,r
    def render(self,x,params=None,chunk=64):
        l,r=self.stereo(x,params,chunk,0);self.assertEqual(l,r);return l
    def check_registry(self,name,params,category,workspace,stereo=False):
        c=self.c;self.assertEqual(c.lib_name(self.TYPE),name);self.assertEqual([c.lib_parameter_name(self.TYPE,p).decode() for p in range(c.lib_parameter_count(self.TYPE))],params)
        cat=json.loads((ROOT/'web/effects-48k.json').read_text());e=cat['effects'][str(self.TYPE)]
        self.assertEqual(e['short'],name.decode());self.assertEqual([p['name'] for p in e['params']],params)
        self.assertEqual(cat['categories'][e['category']],category);self.assertIn(self.TYPE,cat['picker'][e['category']])
        self.assertEqual('room' in e,workspace)
        l,r=self.stereo(sine(330,FS),{4:100.} if stereo else None);self.assertEqual(l!=r,stereo)
    def check_parity(self,params):
        """Bit for bit: blocks of 64, odd blocks, single samples and the registry's sample entry, mono and stereo."""
        n=FS//2;x=[v*(1+.5*math.sin(i*.0007)) for i,v in enumerate(sine(196,n,.3))]
        for out in (0,1):
            want=self.stereo(x,params,64,out)
            for chunk in (1,7,63):self.assertEqual(self.stereo(x,params,chunk,out),want,(out,chunk))
            self.c.ne_stereo(out,1);self.setup_effect(params);a=(ct.c_float*n)(*x);l=(ct.c_float*n)();r=(ct.c_float*n)();self.c.ne_render_stereo(a,l,r,n)
            self.assertEqual(max(max(abs(p-q) for p,q in zip(l,want[0])),max(abs(p-q) for p,q in zip(r,want[1]))),0.)
