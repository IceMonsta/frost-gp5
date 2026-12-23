"""effects/bass (BASS): a bass line one octave below the guitar
(an analog-style octave divider), through the real registry/sample path.
Host evidence only; the pedal DSP cost in engine/load_budget.h is an estimate
until measured on the pedal."""
import ctypes as ct,cmath,json,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
BASS,POG,DROP=66,28,34
FS=48000
def rms(x):return math.sqrt(sum(v*v for v in x)/len(x))
def tone(x,f):
    s=sum(v*cmath.exp(-2j*math.pi*f*i/FS) for i,v in enumerate(x));return 2*abs(s)/len(x)
def note(f0,n,a=.3,h=(1.,1.3,.6,.35)):
    """A plucked string: decaying, with a second harmonic louder than the
    fundamental (the hard case for an octave divider: the bridge pickup)."""
    return [a*math.exp(-i/30000.)*sum(g*math.sin(2*math.pi*f0*(k+1)*i/FS+.7*k) for k,g in enumerate(h))/sum(h) for i in range(n)]
def rising(x):return sum(1 for a,b in zip(x,x[1:]) if a<0<=b)
class BassTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/bass_tests.dll' if os.name=='nt' else 'build/bass_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float];c.ne_render.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_bound.restype=ct.c_float;c.lib_name.restype=ct.c_char_p
    def render(self,x,params=None):
        self.c.ne_reset(BASS)
        for i,v in (params or {}).items():self.assertEqual(self.c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();self.c.ne_render(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) for v in y));return y
    def test_registry_controls_category_and_picker(self):
        c=self.c
        self.assertEqual(c.lib_name(BASS),b'BASS');self.assertEqual(c.lib_category(BASS),8)   # PITCH
        self.assertEqual(c.lib_workspace(BASS),0);self.assertEqual(c.lib_parameter_count(BASS),4)
        self.assertEqual(c.lib_state_bytes(),160)              # SHIMMER sets the size (denser tail, 2026-12-12); nothing else grew
        self.assertEqual([c.lib_bound(BASS,p,2) for p in range(4)],[100.,0.,50.,50.])   # SUB 100, DRY 0: bass only
        d=json.loads((ROOT/'web/effects-48k.json').read_text())
        self.assertEqual([p['name'] for p in d['effects'][str(BASS)]['params']],['SUB','DRY','TONE','LEVEL'])
        self.assertEqual(d['effects'][str(BASS)]['category'],8)
        self.assertEqual(d['picker'][8],[DROP,POG,BASS,86,101,105,111,112,115])   # SUBOCT, FREQOUT (101), NASTY (105), SYNTH (111), WHAMMY (112)
    def test_one_octave_down_from_low_e_to_g(self):
        for f0 in (82.41,110.,146.83,196.):
            y=self.render(note(f0,FS))[FS//4:]
            sub,fund=tone(y,f0/2),tone(y,f0)
            self.assertGreater(sub,4*fund,f0)                  # the octave below leads
            self.assertAlmostEqual(rising(y)/(len(y)/FS),f0/2,delta=f0*.06,msg=f0)   # half as many cycles
    def test_follows_the_playing_and_is_silent_between_notes(self):
        soft,hard=(rms(self.render(note(110.,FS//2,a))[FS//8:]) for a in (.08,.32))
        self.assertAlmostEqual(hard/soft,4.,delta=1.2)
        self.assertEqual(max(abs(v) for v in self.render([0.]*FS)),0.)
        hiss=[.0008*math.sin(i*1.7)*math.sin(i*.013) for i in range(FS)]
        self.assertLess(max(abs(v) for v in self.render(hiss)[FS//4:]),.002)   # the gate: no sub from noise
    def test_dry_level_and_rail(self):
        x=note(146.83,8192)
        y=self.render(x,{0:0.,1:100.})                         # SUB 0, DRY 100, LEVEL 50: the guitar unchanged
        self.assertLess(max(abs(a-b) for a,b in zip(x,y)),1e-6)
        self.assertEqual(max(abs(v) for v in self.render(x,{3:0.})),0.)   # LEVEL 0 mutes
        y=self.render(note(82.41,FS,1.),{0:100.,1:100.,3:100.});self.assertLessEqual(max(abs(v) for v in y),8.)
        bright,dark=(tone(self.render(note(110.,FS),{2:t})[FS//4:],165.) for t in (100.,0.))
        self.assertGreater(bright,2*dark)                      # TONE opens the harmonics of the sub
if __name__=='__main__':unittest.main()
