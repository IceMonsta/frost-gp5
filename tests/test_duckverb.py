"""effects/duckverb (DUCKVERB, ID 74): a ducking hall reverb on the delay ring (REVERB's STD
network at 22,050 Hz), through the real registry and the settled block entry. Host evidence
only; its pedal DSP cost in engine/load_budget.h comes from the ARM emulator
(tools/shimmer_arm_bench.py)."""
import ctypes as ct,json,math,os,random,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
DUCKVERB=74;TAPE=42;RV6=19
DECAY,TONE,DUCK,RELEASE,MIX,TAIL=range(6)
FS=48000
CLEAR=8*64             # the ring is cleared over the first 8 blocks (dry only meanwhile)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def chord(n):          # a decaying low chord, like a strum
    return [.25*math.exp(-i/(.8*FS))*(math.sin(2*math.pi*110*i/FS)+.7*math.sin(2*math.pi*165*i/FS)+.5*math.sin(2*math.pi*220*i/FS)) for i in range(n)]
def burst(n,seed=1):   # a sustained, steady phrase: band-limited noise at about -20 dBFS
    r=random.Random(seed);z=0.;out=[]
    for i in range(n):z+=.3*(r.uniform(-1,1)-z);out.append(.25*z)
    return out
class DuckverbTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/duckverb_tests.dll' if os.name=='nt' else 'build/duckverb_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_duckverb_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.ne_render_stereo.argtypes=[ct.POINTER(ct.c_float)]*3+[ct.c_uint];c.ne_stereo.argtypes=[ct.c_uint,ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def tearDown(self):self.c.ne_stereo(0,1)
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_reset(DUCKVERB)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_duckverb_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(DUCKVERB),b'DUCKVERB');self.assertEqual(c.lib_parameter_count(DUCKVERB),6)
        self.assertEqual([c.lib_parameter_name(DUCKVERB,p) for p in range(6)],[b'DECAY',b'TONE',b'DUCK',b'RELEASE',b'MIX',b'TAIL'])
        self.assertEqual([c.lib_bound(DUCKVERB,p,2) for p in range(6)],[60.,50.,70.,40.,40.,0.])
        self.assertEqual(c.lib_workspace(DUCKVERB),c.lib_workspace(TAPE))      # the delay ring, one delay per chain
        self.assertEqual(c.lib_category(DUCKVERB),c.lib_category(RV6))         # REVERB
    def test_catalog(self):
        d=json.loads((ROOT/'web/effects-48k.json').read_text())
        e=d['effects'][str(DUCKVERB)]
        self.assertEqual(e['short'],'DUCKVERB')
        self.assertEqual([p['name'] for p in e['params']],['DECAY','TONE','DUCK','RELEASE','MIX','TAIL'])
        self.assertEqual([p['initial'] for p in e['params']],[60,50,70,40,40,0])
        self.assertEqual(e['params'][5]['labels'],['OFF','ON'])
        self.assertIn(DUCKVERB,d['picker'][3])
    def test_dry_while_the_ring_clears_then_reverb(self):
        x=[.3*math.sin(2*math.pi*233*i/FS) for i in range(FS)]
        y=self.render(x,{MIX:100.,DUCK:0.})
        for i in range(CLEAR):self.assertEqual(y[i],0.)                        # MIX 100 is all wet, the ring is still clearing
        self.assertGreater(rms(y[FS//2:]),.03)
        y=self.render(x,{MIX:0.})
        self.assertLess(max(abs(u-v) for u,v in zip(x,y)),1e-6)
    def test_silence_in_silence_out(self):
        y=self.render([0.]*FS,{MIX:100.})
        self.assertEqual(max(abs(v) for v in y),0.)
    def test_decay_sets_the_tail_length(self):
        x=[0.]*CLEAR+chord(int(.5*FS))+[0.]*int(3*FS)
        short=self.render(x,{DECAY:0.,MIX:100.});long=self.render(x,{DECAY:100.,MIX:100.})
        seg=slice(CLEAR+int(1.5*FS),CLEAR+int(2*FS))
        self.assertGreater(rms(long[seg]),30*rms(short[seg]))
    def test_extremes_stay_bounded_and_end_in_exact_silence(self):
        """Loud square pulses at DECAY 100 (RT60 12.8 s): every line gain stays under 1 and the
        int16 ring truncates toward zero, so the tail ends in exact zero with no DC left, at
        DUCK 100 and at RELEASE 0 and 100, dark and bright."""
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*int(24*FS)
        for p in ({DECAY:100.,TONE:100.,DUCK:100.,RELEASE:0.,MIX:100.},{DECAY:100.,TONE:100.,DUCK:100.,RELEASE:100.,MIX:100.},
                  {DECAY:100.,TONE:0.,DUCK:0.,RELEASE:100.,MIX:100.},{DECAY:100.,TONE:100.,DUCK:0.,RELEASE:0.,MIX:100.}):
            y=self.render(x,p)
            self.assertLess(max(abs(v) for v in y),8.0,p)   # a 0.9 square at full DECAY peaks near 5; the render helper also bounds it
            self.assertEqual(max(abs(v) for v in y[-2*FS:]),0.,p)
    def test_wet_ducks_while_playing_and_blooms_in_the_pause(self):
        """A 2 s steady phrase, then silence. While it plays, DUCK 100 holds the wet about
        22 dB under DUCK 0's; 0.4 s into the pause (RELEASE 0, 60 ms) the two tails match.
        RELEASE 100 (1.5 s) is still well down at that point."""
        n=2*FS;x=[0.]*CLEAR+burst(n)+[0.]*FS;p={DECAY:70.,MIX:100.,RELEASE:0.}
        free=self.render(x,{**p,DUCK:0.});deep=self.render(x,{**p,DUCK:100.});slow=self.render(x,{**p,DUCK:100.,RELEASE:100.})
        play=slice(CLEAR+n-FS//2,CLEAR+n);pause=slice(CLEAR+n+int(.4*FS),CLEAR+n+int(.5*FS))
        r=rms(deep[play])/rms(free[play])
        self.assertLess(r,.12);self.assertGreater(r,.05)                       # never muted: the floor is 0.08
        self.assertAlmostEqual(rms(deep[pause])/rms(free[pause]),1.,delta=.06)
        self.assertLess(rms(slow[pause]),.6*rms(free[pause]))
        mid=self.render(x,{**p,DUCK:50.})
        self.assertGreater(rms(mid[play]),2*rms(deep[play]));self.assertLess(rms(mid[play]),.7*rms(free[play]))
    def test_block_entry_matches_the_sample_entry(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(30000)]
        for p in ({DECAY:80.,TONE:30.,DUCK:70.,RELEASE:20.,MIX:60.},{DECAY:100.,TONE:100.,DUCK:100.,RELEASE:100.,MIX:100.}):
            a,b=self.render(x,p,True),self.render(x,p,False)
            self.assertEqual(max(abs(u-v) for u,v in zip(a,b)),0.,p)
    def test_stereo_sums_to_the_mono_output(self):
        c=self.c;x=[0.]*CLEAR+chord(FS)+[0.]*FS;p={DECAY:70.,DUCK:80.,MIX:100.}
        mono=self.render(x,p)
        c.ne_stereo(1,1);c.ne_reset(DUCKVERB)
        for i,v in p.items():c.ne_set(i,v)
        a=(ct.c_float*len(x))(*x);L=(ct.c_float*len(x))();R=(ct.c_float*len(x))()
        c.ne_render_stereo(a,L,R,len(x))
        self.assertLess(max(abs(l+r-2*m) for l,r,m in zip(L,R,mono)),1e-6)
        side=[.5*(l-r) for l,r in zip(L,R)];mid=[.5*(l+r) for l,r in zip(L,R)]
        self.assertGreater(rms(side[CLEAR+FS:]),.3*rms(mid[CLEAR+FS:]))
        for i in range(CLEAR):self.assertEqual(side[i],0.)
    def test_no_dc_and_finite(self):
        """A strum then a phrase at the defaults and at the extremes: finite, and the tail's
        mean is negligible against its level (the input high-pass, no DC into the hall)."""
        x=[0.]*CLEAR+chord(FS)+[v+.05 for v in burst(FS,7)]+[0.]*(2*FS)
        for p in ({},{DECAY:100.,TONE:0.,DUCK:100.,RELEASE:100.,MIX:100.},{DECAY:0.,TONE:100.,DUCK:0.,RELEASE:0.,MIX:100.}):
            y=self.render(x,p)
            tail=y[CLEAR+2*FS:CLEAR+3*FS]
            self.assertLess(abs(sum(tail)/len(tail)),.02*rms(tail)+1e-7,p)
class DuckverbChain(unittest.TestCase):
    """TAIL through the real chain (engine/effect.c frost_tail_on, TAIL the last parameter): ON
    keeps the tail ringing after the slot is switched off, OFF fades it out."""
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/duckverb_chain.dll' if os.name=='nt' else 'build/duckverb_chain.so'),ROOT/'tests/library_host.c')))
        c.lib_set.argtypes=[ct.c_uint,ct.c_uint,ct.c_uint,ct.c_float]
        c.lib_process_stereo.argtypes=[ct.c_uint]+[ct.POINTER(ct.c_float)]*3+[ct.c_uint]
    def tail_after_off(self,tail):
        c=self.c;c.lib_init(0);a=(ct.c_uint*6)(DUCKVERB,255,255,255,255,255)
        self.assertEqual(c.lib_configure(0,a,6),1)
        for i,v in {DECAY:90.,MIX:100.,TAIL:tail}.items():self.assertEqual(c.lib_set(0,0,i,v),1)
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
