"""effects/hlpf (HLPF, ID 37, ex HPF) + effects/gain (GAIN, ID 0, ex Input Gain + Clean Boost):
the merged filter pair and gain pair, through the real registry and the settled block entries.
Types 38 (LPF) and 57 (BOOST) are deprecated passthroughs; presets using them map onto
37/0 on load (firmware/controller/preset_store.h)."""
import ctypes as ct,json,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
HLPF,GAIN,LPF,BOOST=37,0,38,57
FS=48000
HPFREQ,HPQ,LPFREQ,LPQ,HPSLOPE,LPSLOPE=range(6)
GAINDB,BRIGHT=range(2)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def sine(n,f):return [.3*math.sin(2*math.pi*f*i/FS) for i in range(n)]
class HlpfGainTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/hlpf_gain_tests.dll' if os.name=='nt' else 'build/hlpf_gain_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_hlpf_block,c.ne_render_gainboost_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_parameter_name.restype=ct.c_char_p
    def render(self,typ,x,params=None,blockfn=None):
        c=self.c;c.ne_reset(typ)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (blockfn or c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) for v in y));return y
    def level(self,typ,freq,params,blockfn=None):
        x=sine(FS,freq);y=self.render(typ,x,params,blockfn)
        return rms(y[FS//2:])/rms(x[FS//2:])
    def test_registry_and_catalog(self):
        c=self.c
        self.assertEqual(c.lib_name(HLPF),b'HLPF');self.assertEqual(c.lib_parameter_count(HLPF),6)
        self.assertEqual([c.lib_parameter_name(HLPF,p) for p in range(6)],[b'HP FREQ',b'HP Q',b'LP FREQ',b'LP Q',b'HP SLOPE',b'LP SLOPE'])
        self.assertEqual(c.lib_name(GAIN),b'GAIN');self.assertEqual(c.lib_parameter_count(GAIN),2)
        e=json.loads((ROOT/'web/effects-48k.json').read_text())['effects']
        self.assertEqual(e[str(HLPF)]['short'],'HLPF')
        self.assertEqual([(p['name'],p['unit'],p['min'],p['max']) for p in e[str(GAIN)]['params']],[('GAIN','DB',-240,240),('BRIGHT','',0,1)])
    def test_hlpf_stages_and_off_are_identity(self):
        x=sine(FS,440)
        y=self.render(HLPF,x,{HPFREQ:20.,LPFREQ:18000.},self.c.ne_render_hlpf_block)
        self.assertLess(max(abs(u-v) for u,v in zip(x,y)),1e-6)   # both stages OFF
        self.assertLess(self.level(HLPF,50.,{HPFREQ:200.,LPFREQ:18000.},self.c.ne_render_hlpf_block),.45)
        self.assertLess(self.level(HLPF,8000.,{HPFREQ:20.,LPFREQ:1000.},self.c.ne_render_hlpf_block),.4)
        hi=self.level(HLPF,1000.,{HPFREQ:200.,LPFREQ:18000.},self.c.ne_render_hlpf_block)
        self.assertTrue(.9<hi<1.1,hi)
    def test_hlpf_slope_steepens(self):
        one=self.level(HLPF,50.,{HPFREQ:200.,LPFREQ:18000.,HPSLOPE:0.},self.c.ne_render_hlpf_block)
        two=self.level(HLPF,50.,{HPFREQ:200.,LPFREQ:18000.,HPSLOPE:1.},self.c.ne_render_hlpf_block)
        self.assertLess(two,one*.7,(one,two))
    def test_hlpf_block_matches_sample(self):
        x=sine(FS,196);p={HPFREQ:120.,HPQ:1.2,LPFREQ:6000.,LPQ:0.9,HPSLOPE:1.,LPSLOPE:0.}
        a=self.render(HLPF,x,p,self.c.ne_render_hlpf_block);b=self.render(HLPF,x,p)
        self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-6)
    def test_gain_db_and_bright(self):
        for db,want in ((12.,3.98),(-12.,0.251),(0.,1.0)):
            got=self.level(GAIN,1000.,{GAINDB:db},self.c.ne_render_gainboost_block)
            self.assertTrue(abs(got/want-1)<.12,(db,got))
        on=self.level(GAIN,8000.,{GAINDB:0.,BRIGHT:1.},self.c.ne_render_gainboost_block)
        off=self.level(GAIN,8000.,{GAINDB:0.,BRIGHT:0.},self.c.ne_render_gainboost_block)
        self.assertGreater(on/off,1.25,(on,off))
    def test_gain_block_matches_sample(self):
        x=sine(FS,220);p={GAINDB:7.,BRIGHT:1.}
        a=self.render(GAIN,x,p,self.c.ne_render_gainboost_block);b=self.render(GAIN,x,p)
        self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-6)
    def test_deprecated_lpf_and_boost_are_passthrough(self):
        x=sine(FS//2,330)
        for typ in (LPF,BOOST):
            y=self.render(typ,x)
            self.assertLess(max(abs(u-v) for u,v in zip(x,y)),1e-6,typ)
if __name__=='__main__':unittest.main()
