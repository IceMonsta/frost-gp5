"""effects/voice (DEESS, ID 89; EXCITER, ID 90 shares its overlay module):
the de-esser through the bare kernel host (tests/deess_host.c, the timmy
host pattern). The settled block entry must match the per-sample entry in
every mode and chunk size, the extremes must stay finite, a 200 Hz tone
must pass a SPLIT de-esser untouched, a 7 kHz tone must go down further as
DEPTH rises (the dB table is printed) and DEPTH 0 must be bit-exact.
EXCITER is registered here (catalog entry only); its sound is not tested
(its DSP is another change). Host evidence only; the pedal DSP cost is a
placeholder in load_budget.h. """
import ctypes as ct,json,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
TYPE=89;FS=48000
FREQ,THRESH,DEPTH,MODE=range(4)
SPLIT,WIDE=0.,1.
def sine(n,f,a=.3):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def noise(n,a=1.5,seed=7):
    out=[];r=seed
    for _ in range(n):
        r=(r*1664525+1013904223)&0xffffffff;out.append(a*(r/2147483648.0-1.0))
    return out
def tone(x,f):
    s=c=0.
    for i,v in enumerate(x):
        w=2*math.pi*f*i/FS;s+=v*math.sin(w);c+=v*math.cos(w)
    return 2*math.hypot(s,c)/len(x)
def f32(x):return list((ct.c_float*len(x))(*x))
class DeessTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/deess_tests.dll' if os.name=='nt' else 'build/deess_tests.so'),ROOT/'tests/deess_host.c')))
        c.ds_sample.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float)];c.ds_sample.restype=None
        c.ds_block.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float),ct.c_uint];c.ds_block.restype=None
    def render(self,x,p,which='ds_sample',chunk=64,reset=True):
        c=self.c
        if reset:c.ds_reset()
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();q=(ct.c_float*len(p))(*p)
        (c.ds_block(a,b,len(x),q,chunk) if which=='ds_block' else getattr(c,which)(a,b,len(x),q))
        return list(b)
    def params(self,freq=50.,thresh=50.,depth=50.,mode=SPLIT):return [freq,thresh,depth,mode]
    def test_registry_and_picker(self):
        d=json.loads((ROOT/'web/effects-48k.json').read_text());e=d['effects'][str(TYPE)]
        self.assertEqual(e['short'],'DEESS');self.assertEqual(e['name'],'DE-ESSER');self.assertEqual(e['category'],5)
        self.assertEqual([p['name'] for p in e['params']],['FREQ','THRESH','DEPTH','MODE'])
        self.assertEqual([p['initial'] for p in e['params']],[50,50,50,0])
        mode=e['params'][MODE]
        self.assertEqual((mode['min'],mode['max'],mode['step'],mode['labels']),(0,1,1,['SPLIT','WIDE']))
        self.assertIn(TYPE,d['picker'][5])
        x=d['effects']['90']   # EXCITER registered with it (sound not tested here)
        self.assertEqual(x['short'],'EXCITER');self.assertEqual(x['name'],'AIR EXCITER');self.assertEqual(x['category'],5)
        self.assertEqual([p['name'] for p in x['params']],['TUNE','DRIVE','MIX','MODE'])
        self.assertEqual([p['initial'] for p in x['params']],[55,40,35,0])
        self.assertEqual(x['params'][3]['labels'],['AIR','CRISP'])
        self.assertIn(90,d['picker'][5])
    def test_block_entry_equals_the_sample_entry_in_every_mode_and_chunk(self):
        x=noise(5000)+sine(5000,220.5,.5)
        for mode in (SPLIT,WIDE):
            for knobs in ((50.,50.,50.),(0.,100.,100.),(100.,20.,80.),(25.,75.,10.)):
                want=self.render(x,self.params(*knobs,mode=mode))
                for chunk in (1,7,64):
                    self.assertEqual(self.render(x,self.params(*knobs,mode=mode),'ds_block',chunk),want,(mode,knobs,chunk))
    def test_every_mode_stays_finite_at_the_extremes(self):
        for mode in (SPLIT,WIDE):
            for freq in (0.,100.):
                for thresh in (0.,100.):
                    for depth in (0.,100.):
                        for x in (noise(3000,2.0),sine(3000,110.,2.0),[2.0 if (i//50)%2 else -2.0 for i in range(3000)]):
                            y=self.render(x,self.params(freq,thresh,depth,mode))
                            self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y),(mode,freq,thresh,depth))
    def test_silence_stays_silence_and_no_dc(self):
        for mode in (SPLIT,WIDE):
            y=self.render([0.]*FS,self.params(mode=mode))
            self.assertEqual(max(map(abs,y)),0.,mode)
        for mode in (SPLIT,WIDE):
            for f in (200.,7000.):
                y=self.render(sine(FS,f,.3),self.params(depth=100.,mode=mode))[FS//2:]
                self.assertLess(abs(sum(y)/len(y)),1e-3,(mode,f))
    def test_depth_zero_is_the_input_bit_for_bit(self):
        x=noise(8192)+sine(8192,1000.,.4)
        for mode in (SPLIT,WIDE):
            self.assertEqual(self.render(x,self.params(depth=0.,mode=mode)),f32(x),mode)
            self.assertEqual(self.render(x,self.params(depth=0.,mode=mode),'ds_block',7),f32(x),mode)
    def test_200hz_tone_is_unchanged_in_split(self):
        y=self.render(sine(FS,200.,.3),self.params(depth=100.,mode=SPLIT))[FS//2:]
        db=20*math.log10(tone(y,200.)/.3)
        print('200 Hz SPLIT DEPTH 100: %+.3f dB'%db)
        self.assertLess(abs(db),0.05)
    def test_7khz_goes_down_as_depth_rises(self):
        x=sine(FS,7000.,.3)   # a loud ess-band burst (one second of it)
        base=tone(self.render(x,self.params(depth=0.))[FS//2:],7000.)
        print('DEESS 7 kHz tone at 0.3, relative to DEPTH 0 (dB):')
        for mode,name in ((SPLIT,'SPLIT'),(WIDE,'WIDE')):
            levels=[]
            for depth in (0.,25.,50.,75.,100.):
                level=tone(self.render(x,self.params(depth=depth,mode=mode))[FS//2:],7000.)
                levels.append(level)
                print('  %s DEPTH %3d: %+.2f dB (%s)'%(name,depth,20*math.log10(level/base),name))
            for a,b in zip(levels,levels[1:]):self.assertLess(b,a,(name,levels))
            self.assertLess(20*math.log10(levels[-1]/levels[0]),-3.0,name)
if __name__=='__main__':unittest.main()
