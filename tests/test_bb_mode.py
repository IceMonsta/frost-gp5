"""effects/drives Bluesbreaker-style drive (BREAK, ID 12) fourth control MODE:
OD / BOOST / DIST. OD must stay bit-identical to the kernel before MODE existed
(the reference is copied verbatim from git show HEAD:effects/drives/drives.c),
the settled block entry must match the per-sample entry in every mode and chunk
size, and the three modes must stay finite, bounded and DC-free. Flipping MODE
mid-signal must not click: outside DIST the hard clipper's ADAA pair (z[8..9])
is held at its consistent zero, so entering DIST never divides by a stale
difference. Old three-value presets must load MODE as OD (its initial value).
Host evidence only; the pedal DSP cost is measured by the coordinating
session, not here."""
import ctypes as ct,json,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
BB,EMPTY,FS=12,255,48000
GAIN,TONE,VOLUME,MODE=range(4)
OD,BOOST,DIST=0.,1.,2.
GTR=0.
MODES=(OD,BOOST,DIST)
NAMES={OD:'OD',BOOST:'BOOST',DIST:'DIST'}
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def sine(n,f,a=.3):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def noise(n,a=1.5,seed=7):
    """Deterministic hard-edged input, values in -a..a."""
    out=[];r=seed
    for _ in range(n):
        r=(r*1664525+1013904223)&0xffffffff;out.append(a*(r/2147483648.0-1.0))
    return out
def max_step(x):return max(abs(x[i]-x[i-1]) for i in range(1,len(x)))
class BbModeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/bb_mode_tests.dll' if os.name=='nt' else 'build/bb_mode_tests.so'),ROOT/'tests/bb_mode_host.c')))
        for f in ('bm_block','bm_sample','bm_reference'):
            getattr(c,f).argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float)]+([ct.c_uint] if f=='bm_block' else [])
            getattr(c,f).restype=None
    # ---------------- helpers ----------------
    def render(self,x,p,which='bm_sample',chunk=64):
        c=self.c;c.bm_reset()
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();q=(ct.c_float*5)(*p)
        (c.bm_block(a,b,len(x),q,chunk) if which=='bm_block' else getattr(c,which)(a,b,len(x),q))
        return list(b)
    def params(self,gain=50.,tone=50.,vol=50.,mode=OD):return [gain,tone,vol,mode,GTR]
    def render_pieces(self,x,pieces,block=False):
        """Consecutive (MODE,count) pieces with the state carrying over (no
        reset between pieces), as when MODE is flipped while a signal plays.
        Returns the signal and the switch indices (piece boundaries)."""
        c=self.c;c.bm_reset();out=[];bounds=[];pos=0
        for mode,count in pieces:
            seg=x[pos:pos+count];pos+=count
            a=(ct.c_float*len(seg))(*seg);b=(ct.c_float*len(seg))();q=(ct.c_float*5)(*self.params(mode=mode))
            (c.bm_block(a,b,len(seg),q,64) if block else c.bm_sample(a,b,len(seg),q))
            out+=list(b);bounds.append(pos)
        return out,bounds[:-1]
    # ---------------- sound ----------------
    def test_od_is_bit_identical_to_the_kernel_before_mode(self):
        x=noise(6000)+sine(6000,220,.6)
        for p in ((50.,50.,50.),(0.,0.,0.),(100.,100.,100.),(37.,62.,71.),(95.,5.,50.)):
            ref=self.render(x,self.params(*p),'bm_reference')
            self.assertEqual(self.render(x,self.params(*p,mode=OD)),ref,p)
            self.assertEqual(self.render(x,self.params(*p,mode=OD),'bm_block'),ref,p)
    def test_block_entry_equals_the_sample_entry_in_every_mode_and_chunk(self):
        x=noise(5000)+sine(5000,196,.5)
        for mode in MODES:
            for knobs in ((50.,50.,50.),(80.,30.,60.),(20.,90.,40.)):
                want=self.render(x,self.params(*knobs,mode=mode))
                for chunk in (1,7,64):
                    self.assertEqual(self.render(x,self.params(*knobs,mode=mode),'bm_block',chunk),want,(mode,knobs,chunk))
    def test_every_mode_stays_finite_and_inside_the_rail(self):
        for mode in MODES:
            for gain in (0.,100.):
                for tone in (0.,100.):
                    for vol in (0.,100.):
                        for x in (noise(3000,2.0),sine(3000,110,2.0)):
                            y=self.render(x,self.params(gain,tone,vol,mode))
                            self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y),(mode,gain,tone,vol))
    def test_no_dc_after_settling(self):
        """240 Hz has an integer period (200 samples), so over whole periods the
        input itself contributes no mean: what is left is the model's own DC."""
        for mode in MODES:
            y=self.render(sine(16000,240.,.5),self.params(50.,50.,50.,mode))[8000:]
            self.assertLess(abs(sum(y)/len(y)),1e-3,mode)
    def test_switching_modes_mid_signal_gives_no_click_step(self):
        """No boundary step larger than 1.5x the largest sample-to-sample step of
        the two steady modes on the same signal. The broadband noise keeps the
        steady steps large (measured over the whole signal), so what is checked
        is the switching itself, in particular into DIST after OD/BOOST, where
        z[8..9] would otherwise be the stale ADAA pair of an earlier DIST run."""
        x=noise(20000,1.5)
        steady={m:max_step(self.render(x,self.params(mode=m))) for m in MODES}
        for block in (False,True):
            for a in MODES:
                for b in MODES:
                    if a==b:continue
                    y,(k,)=self.render_pieces(x,[(a,10000),(b,10000)],block)
                    self.assertLessEqual(abs(y[k]-y[k-1]),1.5*max(steady[a],steady[b]),(NAMES[a],NAMES[b],block))
            cycle=[MODES[i%3] for i in range(20)]
            y,bounds=self.render_pieces(x,[(m,1000) for m in cycle],block)
            for k in bounds:
                a,b=cycle[k//1000-1],cycle[k//1000]
                self.assertLessEqual(abs(y[k]-y[k-1]),1.5*max(steady[a],steady[b]),(NAMES[a],NAMES[b],k,block))
    def test_mode_levels_on_a_220_5_hz_sine(self):
        """The RMS of the three modes at GAIN/TONE/VOLUME 50 on a 220.5 Hz sine
        (amplitude 0.3) is printed; the modes must sound different from each
        other (BOOST clips later at 2.2 so it stays hotter than OD despite the
        0.45 output, and DIST's extra 0.55 hard clip caps it below OD despite
        the 0.85 output)."""
        out={}
        for mode in MODES:
            y=self.render(sine(12000,220.5,.3),self.params(50.,50.,50.,mode))[4096:]
            out[NAMES[mode]]=rms(y)
            print('%s RMS %.5f'%(NAMES[mode],out[NAMES[mode]]))
        self.assertGreater(out['BOOST'],out['OD']*1.05)
        self.assertLess(out['DIST'],out['OD']*0.95)
    # ---------------- registry / storage ----------------
    def test_mode_follows_the_old_controls_of_the_exported_model(self):
        # MODE comes after the three original knobs; only the GTR / BASS switch (INSTR) is appended after it.
        e=json.loads((ROOT/'web/effects-48k.json').read_text())['effects'][str(BB)]
        self.assertEqual([p['name'] for p in e['params']],['GAIN','TONE','VOLUME','MODE','INSTR'])
        mode=e['params'][MODE]
        self.assertEqual((mode['min'],mode['max'],mode['step'],mode['initial'],mode['labels']),(0,2,1,0,['OD','BOOST','DIST']))
    @classmethod
    def storage(cls):
        if not hasattr(cls,'_store'):
            cls._store=ct.CDLL(str(build(ROOT/('build/bb_mode_store.dll' if os.name=='nt' else 'build/bb_mode_store.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_SLOT_COUNT=9u'])))
            cls._store.ge_record_words.argtypes=[ct.POINTER(ct.c_uint8),ct.POINTER(ct.c_uint32)]
        return cls._store
    def test_three_value_presets_load_mode_as_od(self):
        """firmware/controller/preset_store.h store_record_to_words: a preset saved
        before MODE existed (three values) takes the fourth parameter's initial."""
        c=self.storage()
        def load(values,version=3):
            stride=44 if version==3 else 36
            rec=bytearray(40+stride*9);rec[:4]=bytes((0x46,0x50,version,9));rec[20]=9
            for i in range(9):rec[21+i]=i;rec[32+stride*i]=EMPTY
            rec[32:36]=bytes((BB,1,0,len(values)));struct.pack_into('<%df'%len(values),rec,36,*values)
            w=(ct.c_uint32*400)()
            self.assertEqual(c.ge_record_words((ct.c_uint8*len(rec))(*rec),w),1)
            f=lambda k:struct.unpack('<f',struct.pack('<I',w[k]))[0]
            return w[3],[f(3+36+j) for j in range(3)]+[f(68+j) for j in range(3)]
        for version in (2,3):
            type_,p=load([37.,62.,71.],version)
            self.assertEqual(type_,BB,version)
            self.assertEqual(p,[37.,62.,71.,OD,0.,0.],version)
            type_,p=load([10.,20.,30.,DIST],version)
            self.assertEqual(type_,BB,version)
            self.assertEqual(p,[10.,20.,30.,DIST,0.,0.],version)
if __name__=='__main__':unittest.main()
