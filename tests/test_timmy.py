"""effects/timmy (CLEARDRV, ID 88): a transparent overdrive with CLEAR /
ASYM / RAY modes, through the bare kernel host (tests/timmy_host.c, the
rat_clip_host pattern). The settled block entry must match the per-sample
entry in every mode and chunk size, the modes must stay finite, bounded
and DC-free, ASYM must add even harmonics, BASS/TREBLE must move the
spectrum the right way, and the per-mode compensation must match BREAK
at its defaults on a 220.5 Hz sine (the RMS table is printed). Host
evidence only; the pedal DSP cost is a placeholder in load_budget.h. """
import ctypes as ct,json,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
TYPE=88;FS=48000
GAIN,BASS,TREBLE,LEVEL,MODE=range(5)
CLEAR,ASYM,RAY=0.,1.,2.
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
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
class TimmyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/timmy_tests.dll' if os.name=='nt' else 'build/timmy_tests.so'),ROOT/'tests/timmy_host.c')))
        for f in ('tm_sample','tm_break_sample'):
            getattr(c,f).argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float)];getattr(c,f).restype=None
        c.tm_block.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float),ct.c_uint];c.tm_block.restype=None
    def render(self,x,p,which='tm_sample',chunk=64,reset=True):
        c=self.c
        if reset:c.tm_reset()
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();q=(ct.c_float*len(p))(*p)
        (c.tm_block(a,b,len(x),q,chunk) if which=='tm_block' else getattr(c,which)(a,b,len(x),q))
        return list(b)
    def params(self,gain=40.,bass=60.,treb=65.,level=50.,mode=CLEAR,instr=0.):return [gain,bass,treb,level,mode,instr]   # INSTR 0 = GTR: the block reads p[5]
    def test_registry_and_picker(self):
        d=json.loads((ROOT/'web/effects-48k.json').read_text());e=d['effects'][str(TYPE)]
        self.assertEqual(e['short'],'CLEARDRV');self.assertEqual(e['name'],'TRANSPARENT OD');self.assertEqual(e['category'],0)
        self.assertEqual([p['name'] for p in e['params']],['GAIN','BASS','TREBLE','LEVEL','MODE','INSTR'])
        self.assertEqual([p['initial'] for p in e['params']],[40,60,65,50,0,0])
        mode=e['params'][MODE]
        self.assertEqual((mode['min'],mode['max'],mode['step'],mode['labels']),(0,2,1,['CLEAR','ASYM','RAY']))
        self.assertIn(TYPE,d['picker'][0])
        self.assertLess(d['picker'][0].index(TYPE),d['picker'][0].index(4))
    def test_block_entry_equals_the_sample_entry_in_every_mode_and_chunk(self):
        x=noise(5000)+sine(5000,220.5,.5)
        for mode in (CLEAR,ASYM,RAY):
            for knobs in ((40.,60.,65.,50.),(80.,20.,30.,70.),(0.,100.,100.,100.)):
                want=self.render(x,self.params(*knobs,mode=mode))
                for chunk in (1,7,64):
                    self.assertEqual(self.render(x,self.params(*knobs,mode=mode),'tm_block',chunk),want,(mode,knobs,chunk))
    def test_every_mode_stays_finite_and_inside_the_rail_at_the_extremes(self):
        for mode in (CLEAR,ASYM,RAY):
            for gain in (0.,100.):
                for bass in (0.,100.):
                    for treb in (0.,100.):
                        for level in (0.,100.):
                            for x in (noise(3000,2.0),sine(3000,110.,2.0),[2.0 if (i//50)%2 else -2.0 for i in range(3000)]):
                                y=self.render(x,self.params(gain,bass,treb,level,mode))
                                self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y),(mode,gain,bass,treb,level))
    def test_silence_stays_silence_and_no_dc(self):
        for mode in (CLEAR,ASYM,RAY):
            y=self.render([0.]*FS,self.params(mode=mode))
            self.assertEqual(max(map(abs,y[FS//2:])),0.,mode)
            self.assertLess(max(map(abs,y[4096:])),1e-6,mode)
            if mode!=ASYM:self.assertEqual(max(map(abs,y)),0.,mode)
        for mode in (CLEAR,ASYM,RAY):
            y=self.render(sine(16000,240.,.5),self.params(mode=mode))[8000:]
            self.assertLess(abs(sum(y)/len(y)),1e-3,mode)
    def test_asym_has_even_harmonics(self):
        x=sine(20000,240.,.3)
        h={m:tone(self.render(x,self.params(mode=m))[10000:],480.) for m in (CLEAR,ASYM,RAY)}
        print('2nd harmonic CLEAR %.3g ASYM %.3g RAY %.3g'%(h[CLEAR],h[ASYM],h[RAY]))
        self.assertGreaterEqual(20*math.log10(h[ASYM]/max(h[CLEAR],1e-12)),20.0)
        self.assertGreater(h[ASYM],0.01)
    def test_bass_and_treble_move_the_spectrum(self):
        y0=self.render(sine(20000,110.,.3),self.params(bass=0.))[10000:]
        y1=self.render(sine(20000,110.,.3),self.params(bass=100.))[10000:]
        self.assertGreater(tone(y1,110.),1.15*tone(y0,110.))
        y0=self.render(sine(20000,6000.,.3),self.params(treb=0.))[10000:]
        y1=self.render(sine(20000,6000.,.3),self.params(treb=100.))[10000:]
        self.assertGreater(tone(y1,6000.),2*tone(y0,6000.))
    def test_mode_switch_while_playing_is_not_a_click(self):
        x=sine(12000,220.5,.3);out=[]
        self.c.tm_reset()
        for mode,seg in ((CLEAR,x[:4100]),(ASYM,x[4100:8100]),(RAY,x[8100:])):
            out+=self.render(seg,self.params(mode=mode),reset=False)
        self.assertTrue(all(math.isfinite(v) and abs(v)<=8. for v in out))
        jumps=[abs(out[i]-out[i-1]) for i in (4100,8100)]
        self.assertLess(max(jumps),0.5,jumps)
    def test_rms_table_matches_break_within_1db(self):
        x=sine(20000,240.,.3)
        break_params=[40.,50.,50.,0.,0.]  # GAIN, TONE, VOLUME, MODE (OD), INSTR (GTR)
        br=rms(self.render(x,break_params,'tm_break_sample')[10000:])
        print('BREAK  RMS %.5f'%br);out={}
        for mode,name in ((CLEAR,'CLEAR'),(ASYM,'ASYM'),(RAY,'RAY')):
            out[name]=rms(self.render(x,self.params(mode=mode))[10000:])
            print('%s RMS %.5f (%+.3f dB vs BREAK)'%(name,out[name],20*math.log10(out[name]/br)))
        for name,v in out.items():
            self.assertLess(abs(20*math.log10(v/br)),1.0,name)
        self.assertLess(20*math.log10(max(out.values())/min(out.values())),0.5,out)
if __name__=='__main__':unittest.main()
