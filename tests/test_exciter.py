"""effects/voice (EXCITER): a parallel harmonic exciter (AIR biased clip,
even harmonics; CRISP symmetric clip, odd harmonics) through the bare
kernel host (tests/exciter_host.c, the timmy_host pattern). The settled
block entry must match the per-sample entry in both modes and chunk
sizes, MIX 0 must be the input bit for bit, silence (also after a reset,
also after an impulse in AIR) must be exact silence with no DC left, the
outputs must stay finite and bounded at the extremes, AIR must add a 2nd
harmonic at 4 kHz where CRISP does not (and CRISP's 3rd must exceed
AIR's), a 200 Hz tone must move less than 0.1 dB, and a MODE change while
playing must not click. The added-signal level on pink-like noise at the
defaults is printed. Registration (metadata/library/...) is another
change and is not tested here. Host evidence only. """
import ctypes as ct,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
FS=48000
TUNE,DRIVE,MIX,MODE=range(4)
AIR,CRISP=0.,1.
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def sine(n,f,a=.3):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def noise(n,a=1.5,seed=7):
    out=[];r=seed
    for _ in range(n):
        r=(r*1664525+1013904223)&0xffffffff;out.append(a*(r/2147483648.0-1.0))
    return out
def pink(n,seed=11):
    # Voss-McCartney: seven octave rows, row k refreshed every 2^k samples; pink-like, normalised to 0.25 RMS after a warm-up.
    rows=[0.0]*7;out=[];r=seed
    for i in range(n):
        for k in range(7):
            if i%(1<<k)==0:
                r=(r*1664525+1013904223)&0xffffffff;rows[k]=r/2147483648.0-1.0
        out.append(sum(rows))
    out=out[4096:]
    s=rms(out)
    return [v*(0.25/s) for v in out]
def tone(x,f):
    s=c=0.
    for i,v in enumerate(x):
        w=2*math.pi*f*i/FS;s+=v*math.sin(w);c+=v*math.cos(w)
    return 2*math.hypot(s,c)/len(x)
def bits(x):return [struct.pack('<f',v) for v in x]
class ExciterTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/exciter_tests.dll' if os.name=='nt' else 'build/exciter_tests.so'),ROOT/'tests/exciter_host.c')))
        c.ex_sample.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float)];c.ex_sample.restype=None
        c.ex_block.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float),ct.c_uint];c.ex_block.restype=None
    def render(self,x,p,which='ex_sample',chunk=64,reset=True):
        c=self.c
        if reset:c.ex_reset()
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();q=(ct.c_float*len(p))(*p)
        (c.ex_block(a,b,len(x),q,chunk) if which=='ex_block' else getattr(c,which)(a,b,len(x),q))
        return list(b)
    def params(self,tune=55.,drive=40.,mix=35.,mode=AIR):return [tune,drive,mix,mode]
    def test_block_entry_equals_the_sample_entry_in_both_modes_and_chunks(self):
        x=[u+v for u,v in zip(noise(5000),sine(5000,220.5,.5))]
        for mode in (AIR,CRISP):
            for knobs in ((55.,40.,35.),(0.,0.,100.),(100.,100.,100.),(20.,80.,5.)):
                want=self.render(x,self.params(*knobs,mode=mode))
                for chunk in (1,7,64):
                    self.assertEqual(self.render(x,self.params(*knobs,mode=mode),'ex_block',chunk),want,(mode,knobs,chunk))
    def test_mix_zero_is_the_input_bit_for_bit(self):
        x=[-0.0,0.0,1e-30,-1e-30,2.0,-2.0]+sine(2000,440.,.5)+noise(1000,2.0)
        for mode in (AIR,CRISP):
            for tune,drive in ((55.,40.),(0.,100.),(100.,100.)):
                y=self.render(x,self.params(tune,drive,0.,mode))
                self.assertEqual(bits(y),bits(x),(mode,tune,drive))
        # also mid-stream, after playing wet
        out=self.render(x[:1000],self.params(mode=AIR))
        out+=self.render(x[1000:],self.params(mode=CRISP,mix=0.),reset=False)
        self.assertEqual(bits(out[1000:]),bits(x[1000:]))
    def test_silence_after_reset_is_exact_from_the_first_sample(self):
        for mode in (AIR,CRISP):
            for knobs in ((55.,40.,35.),(0.,100.,100.),(100.,100.,100.)):
                y=self.render([0.]*4096,self.params(*knobs,mode=mode))
                self.assertEqual(max(map(abs,y)),0.,(mode,knobs))
                self.assertEqual(bits(y),bits([0.0]*4096),(mode,knobs))
    def test_no_dc_left_after_an_impulse_in_air(self):
        x=[1.0]+[0.]*((FS)-1)
        y=self.render(x,self.params(mode=AIR))
        seg=y[8000:16000]
        print('AIR after impulse: mean %.3g mean|x| %.3g last-block max %.3g'%(sum(seg)/len(seg),sum(map(abs,seg))/len(seg),max(map(abs,y[-4096:]))))
        self.assertLess(abs(sum(seg)/len(seg)),1e-9)
        self.assertLess(sum(map(abs,seg))/len(seg),1e-9)
        self.assertEqual(max(map(abs,y[-4096:])),0.)
    def test_finite_and_bounded_at_the_extremes(self):
        for mode in (AIR,CRISP):
            for tune in (0.,100.):
                for x in (noise(3000,2.0),sine(3000,110.,2.0),[2.0 if (i//50)%2 else -2.0 for i in range(3000)]):
                    y=self.render(x,self.params(tune,100.,100.,mode))
                    self.assertTrue(all(math.isfinite(v) and abs(v)<=4.0 for v in y),(mode,tune,max(map(abs,y))))
    def test_air_adds_a_second_harmonic_crisp_does_not(self):
        x=sine(24000,4000.,.3)   # 12000 settled samples = exactly 1000 cycles at 4 kHz (harmonics orthogonal)
        h={}
        for mode,name in ((AIR,'AIR'),(CRISP,'CRISP')):
            y=self.render(x,self.params(mode=mode))[12000:]
            h[name]=(tone(y,8000.),tone(y,12000.))
            print('%s at 4 kHz: 2nd %.5g 3rd %.5g'%(name,h[name][0],h[name][1]))
        self.assertGreater(h['AIR'][0],0.0003)
        self.assertGreater(h['AIR'][0],5*h['CRISP'][0])
        self.assertGreater(h['AIR'][0],3*h['AIR'][1])
        self.assertGreater(h['CRISP'][1],h['AIR'][1])
        self.assertGreater(h['CRISP'][1],5*h['CRISP'][0])
    def test_200hz_tone_moves_less_than_a_tenth_of_a_db(self):
        x=sine(24000,200.,.3);dry=rms(x[12000:])
        for mode,name in ((AIR,'AIR'),(CRISP,'CRISP')):
            y=self.render(x,self.params(mode=mode))[12000:]
            db=20*math.log10(rms(y)/dry)
            print('200 Hz %s: %+.4f dB'%(name,db))
            self.assertLess(abs(db),0.1,name)
    def test_mode_switch_while_playing_is_not_a_click(self):
        x=sine(12000,4000.,.3);out=[]
        self.c.ex_reset()
        for mode,seg in ((AIR,x[:4100]),(CRISP,x[4100:8100]),(AIR,x[8100:])):
            out+=self.render(seg,self.params(mode=mode),reset=False)
        self.assertTrue(all(math.isfinite(v) for v in out))
        jumps=[abs(out[i]-out[i-1]) for i in (4100,8100)]
        steady=max([abs(out[i]-out[i-1]) for i in range(1000,4000)]+[abs(out[i]-out[i-1]) for i in range(5000,8000)])
        print('MODE switch jumps %.4g %.4g (steady max %.4g)'%(jumps[0],jumps[1],steady))
        self.assertLess(max(jumps),0.5,jumps)
        self.assertLess(max(jumps),steady+0.1,jumps)
    def test_added_level_on_pink_like_noise_printed(self):
        x=pink(48000);dry=rms(x)
        for mode,name in ((AIR,'AIR'),(CRISP,'CRISP')):
            y=self.render(x,self.params(mode=mode))
            add=rms([v-u for v,u in zip(y,x)])
            db=20*math.log10(add/dry)
            print('EXCITER added level %s (pink-like, defaults): %.2f dB against dry'%(name,db))
            self.assertTrue(math.isfinite(db) and -40.0<db<0.0,(name,db))
if __name__=='__main__':unittest.main()
