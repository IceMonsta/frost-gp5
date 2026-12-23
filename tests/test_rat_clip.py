"""effects/drives RAT (MOUSE, ID 15) fourth control CLIP: STD / TURBO / DIRTY.
STD must stay bit-identical to the kernel before CLIP existed (the reference is
copied verbatim from git show HEAD:effects/drives/drives.c), the settled block
entry must match the per-sample entry in every mode and chunk size, and the three
modes must stay finite, bounded and DC-free. Old three-value presets must load
CLIP as STD (its initial value). Host evidence only; the pedal DSP cost is
measured by the coordinating session, not here."""
import ctypes as ct,json,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
RAT,EMPTY,FS=15,255,48000
DIST,FILTER,VOLUME,CLIP=range(4)
STD,TURBO,DIRTY=0.,1.,2.
GTR=0.
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def sine(n,f,a=.3):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def noise(n,a=1.5,seed=7):
    """Deterministic hard-edged input, values in -a..a."""
    out=[];r=seed
    for _ in range(n):
        r=(r*1664525+1013904223)&0xffffffff;out.append(a*(r/2147483648.0-1.0))
    return out
def tone(x,f):
    s=c=0.
    for i,v in enumerate(x):
        w=2*math.pi*f*i/FS;s+=v*math.sin(w);c+=v*math.cos(w)
    return 2*math.hypot(s,c)/len(x)
class RatClipTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/rat_clip_tests.dll' if os.name=='nt' else 'build/rat_clip_tests.so'),ROOT/'tests/rat_clip_host.c')))
        for f in ('rc_block','rc_sample','rc_reference'):
            getattr(c,f).argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float)]+([ct.c_uint] if f=='rc_block' else [])
            getattr(c,f).restype=None
    # ---------------- helpers ----------------
    def render(self,x,p,which='rc_sample',chunk=64):
        c=self.c;c.rc_reset()
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();q=(ct.c_float*5)(*p)
        (c.rc_block(a,b,len(x),q,chunk) if which=='rc_block' else getattr(c,which)(a,b,len(x),q))
        return list(b)
    def params(self,dist=50.,filt=50.,vol=50.,clip=STD):return [dist,filt,vol,clip,GTR]
    # ---------------- sound ----------------
    def test_std_is_bit_identical_to_the_kernel_before_clip(self):
        x=noise(6000)+sine(6000,220,.6)
        for p in ((50.,50.,50.),(0.,0.,0.),(100.,100.,100.),(37.,62.,71.),(95.,5.,50.)):
            ref=self.render(x,self.params(*p),'rc_reference')
            self.assertEqual(self.render(x,self.params(*p,clip=STD)),ref,p)
            self.assertEqual(self.render(x,self.params(*p,clip=STD),'rc_block'),ref,p)
    def test_block_entry_equals_the_sample_entry_in_every_mode_and_chunk(self):
        x=noise(5000)+sine(5000,196,.5)
        for clip in (STD,TURBO,DIRTY):
            for knobs in ((50.,50.,50.),(80.,30.,60.),(20.,90.,40.)):
                want=self.render(x,self.params(*knobs,clip=clip))
                for chunk in (1,7,64):
                    self.assertEqual(self.render(x,self.params(*knobs,clip=clip),'rc_block',chunk),want,(clip,knobs,chunk))
    def test_every_mode_stays_finite_and_inside_the_rail(self):
        for clip in (STD,TURBO,DIRTY):
            for dist in (0.,100.):
                for filt in (0.,100.):
                    for vol in (0.,100.):
                        for x in (noise(3000,2.0),sine(3000,110,2.0)):
                            y=self.render(x,self.params(dist,filt,vol,clip))
                            self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y),(clip,dist,filt,vol))
    def test_no_dc_after_settling(self):
        """240 Hz has an integer period (200 samples), so over whole periods the
        input itself contributes no mean: what is left is the model's own DC."""
        for clip in (STD,TURBO,DIRTY):
            y=self.render(sine(16000,240.,.5),self.params(50.,50.,50.,clip))[8000:]
            self.assertLess(abs(sum(y)/len(y)),1e-3,clip)
    def test_mode_levels_on_a_220_hz_sine(self):
        """The RMS of the three modes at DIST/FILTER/VOLUME 50 on a 220 Hz sine is
        printed; the modes must sound different from each other (clipping at 1.45
        leaves TURBO hotter than STD, clipping at 0.30 keeps DIRTY lower)."""
        out={}
        for clip,name in ((STD,'STD'),(TURBO,'TURBO'),(DIRTY,'DIRTY')):
            y=self.render(sine(12000,220,.3),self.params(50.,50.,50.,clip))[4096:]
            out[name]=rms(y)
            print('%s RMS %.5f'%(name,out[name]))
        self.assertGreater(out['TURBO'],out['STD']*1.05)
        self.assertLess(out['DIRTY'],out['STD']*0.95)
    # ---------------- registry / storage ----------------
    def test_clip_follows_the_old_controls_of_the_exported_model(self):
        # CLIP comes after the three original knobs; only the GTR / BASS switch (INSTR) is appended after it.
        e=json.loads((ROOT/'web/effects-48k.json').read_text())['effects'][str(RAT)]
        self.assertEqual([p['name'] for p in e['params']],['DIST','FILTER','VOLUME','CLIP','INSTR'])
        clip=e['params'][CLIP]
        self.assertEqual((clip['min'],clip['max'],clip['step'],clip['initial'],clip['labels']),(0,2,1,0,['STD','TURBO','DIRTY']))
    @classmethod
    def storage(cls):
        if not hasattr(cls,'_store'):
            cls._store=ct.CDLL(str(build(ROOT/('build/rat_clip_store.dll' if os.name=='nt' else 'build/rat_clip_store.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_SLOT_COUNT=9u'])))
            cls._store.ge_record_words.argtypes=[ct.POINTER(ct.c_uint8),ct.POINTER(ct.c_uint32)]
        return cls._store
    def test_three_value_presets_load_clip_as_std(self):
        """firmware/controller/preset_store.h store_record_to_words: a preset saved
        before CLIP existed (three values) takes the fourth parameter's initial."""
        c=self.storage()
        def load(values,version=3):
            stride=44 if version==3 else 36
            rec=bytearray(40+stride*9);rec[:4]=bytes((0x46,0x50,version,9));rec[20]=9
            for i in range(9):rec[21+i]=i;rec[32+stride*i]=EMPTY
            rec[32:36]=bytes((RAT,1,0,len(values)));struct.pack_into('<%df'%len(values),rec,36,*values)
            w=(ct.c_uint32*400)()
            self.assertEqual(c.ge_record_words((ct.c_uint8*len(rec))(*rec),w),1)
            f=lambda k:struct.unpack('<f',struct.pack('<I',w[k]))[0]
            return w[3],[f(3+36+j) for j in range(3)]+[f(68+j) for j in range(3)]
        for version in (2,3):
            type_,p=load([37.,62.,71.],version)
            self.assertEqual(type_,RAT,version)
            self.assertEqual(p,[37.,62.,71.,STD,0.,0.],version)
            type_,p=load([10.,20.,30.,DIRTY],version)
            self.assertEqual(type_,RAT,version)
            self.assertEqual(p,[10.,20.,30.,DIRTY,0.,0.],version)
if __name__=='__main__':unittest.main()
