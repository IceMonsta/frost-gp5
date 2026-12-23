"""The momentary effects, STUTTER (91), TAPESTOP (92) and GLITCH (93), through their bare kernels
(tests/momentary_host.c). Host evidence only; the DSP costs in load_budget.h are from the ARM emulator. """
import ctypes as ct,json,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
FS=48000
STUTTER,TAPESTOP,GLITCH=range(3)
def sine(n,f=220.,a=.5):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def noise(n,a=1.5,seed=7):
    out=[];r=seed
    for _ in range(n):
        r=(r*1664525+1013904223)&0xffffffff;out.append(a*(r/2147483648.0-1.0))
    return out
def f32(x):return list((ct.c_float*len(x))(*x))
def stutter(hold,rate=55,duty=50,slew=15,mode=0):return [hold,rate,duty,slew,mode,2]
def tapestop(hold,stop=350,start=300,tone=60,curve=0):return [hold,stop,start,tone,curve,2]
def glitch(hold,size=45,pitch=50,slip=0,mix=100):return [hold,size,pitch,slip,mix,2]
def step(y):return max(abs(b-a) for a,b in zip(y,y[1:]))
class MomentaryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/momentary_tests.dll' if os.name=='nt' else 'build/momentary_tests.so'),ROOT/'tests/momentary_host.c')))
        c.mo_reset.argtypes=[ct.c_uint];c.mo_reset.restype=None
        c.mo_render.argtypes=[ct.c_uint,ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.POINTER(ct.c_float),ct.c_uint];c.mo_render.restype=None
    def render(self,kind,x,parts,chunk=64):
        """parts: (samples, params) in turn over x, from a reset."""
        self.c.mo_reset(kind);out=[];at=0
        for n,p in parts:
            seg=x[at:at+n];at+=n
            a=(ct.c_float*len(seg))(*seg);b=(ct.c_float*len(seg))();q=(ct.c_float*len(p))(*p)
            self.c.mo_render(kind,a,b,len(seg),q,chunk);out+=list(b)
        return out
    def press(self,make,on=FS,**kw):
        """0.25 s off, held for `on` samples, then off for 1.5 s."""
        return [(FS//4,make(0,**kw)),(on,make(1,**kw)),(3*FS//2,make(0,**kw))]
    def cases(self):
        yield STUTTER,stutter,[{},{'duty':0},{'duty':100,'slew':0},{'rate':100,'slew':100,'mode':1},{'rate':0,'mode':2}]
        yield TAPESTOP,tapestop,[{},{'stop':40,'start':0,'tone':0,'curve':1},{'stop':1200,'start':1000,'tone':100},{'stop':1200,'curve':1,'start':40}]
        yield GLITCH,glitch,[{},{'size':8,'pitch':0,'slip':100},{'size':90,'pitch':100,'slip':50,'mix':50},{'size':90,'slip':100}]

    def test_block_equals_sample_bit_for_bit(self):
        x=noise(3000)+sine(9000)+noise(3000,.7,9)
        for kind,make,sets in self.cases():
            for kw in sets:
                parts=[(1500,make(0,**kw)),(5000,make(1,**kw)),(333,make(0,**kw)),(2167,make(1,**kw)),(6000,make(0,**kw))]
                want=self.render(kind,x,parts,0)
                for chunk in (1,7,64):self.assertEqual(self.render(kind,x,parts,chunk),want,(kind,kw,chunk))
    def test_off_is_the_input_bit_for_bit_and_hold_at_load_does_nothing(self):
        x=noise(9000)
        for kind,make,_ in self.cases():
            self.assertEqual(self.render(kind,x,[(9000,make(0))]),f32(x),kind)
            self.assertEqual(self.render(kind,x,[(9000,make(1))]),f32(x),(kind,'hold at load'))
    def test_extremes_stay_finite(self):
        x=noise(FS,2.0)
        for kind,make,sets in self.cases():
            for kw in sets:
                y=self.render(kind,x,[(3000,make(0,**kw)),(30000,make(1,**kw)),(len(x)-33000,make(0,**kw))])
                self.assertTrue(all(math.isfinite(v) and abs(v)<=4.0 for v in y),(kind,kw))
    def test_no_clicks_on_hold_off_and_on(self):
        x=sine(FS//4+FS+3*FS//2)
        for kind,make,sets in self.cases():
            for kw in sets:
                y=self.render(kind,x,self.press(make,**kw))
                limit=.075 if kind==STUTTER else .06   # the sharpest STUTTER edge is 0.5 ms
                self.assertLess(step(y),limit,(kind,kw))
                # a press that is let go and taken again every few ms
                parts=[(FS//4,make(0,**kw))]+[(100+37*(i%5),make(i&1^1,**kw)) for i in range(60)]+[(FS,make(0,**kw))]
                self.assertLess(step(self.render(kind,x,parts)),limit,(kind,kw,'bounce'))
    def test_back_to_the_input_after_release(self):
        x=noise(FS//4+FS+3*FS//2,.5)
        for kind,make,sets in self.cases():
            for kw in sets:
                y=self.render(kind,x,self.press(make,**kw))
                self.assertEqual(y[-FS//10:],f32(x[-FS//10:]),(kind,kw))

    def test_stutter_killswitch_mutes(self):
        x=sine(FS)
        y=self.render(STUTTER,x,[(4000,stutter(0,duty=0)),(20000,stutter(1,duty=0))])
        self.assertEqual(max(map(abs,y[4000+2000:24000])),0.)
    def test_stutter_rate_and_ramp(self):
        x=[.5]*(4*FS)
        def openings(y):return sum(1 for a,b in zip(y,y[1:]) if a<.25<=b)
        y=self.render(STUTTER,x,[(100,stutter(0)),(3*FS,stutter(1,rate=50,slew=0))])
        self.assertAlmostEqual(openings(y[100:100+2*FS])/2.,8.,delta=.6)   # 2*16^0.5
        for mode,faster in ((1,True),(2,False)):
            y=self.render(STUTTER,x,[(100,stutter(0)),(3*FS,stutter(1,rate=50,slew=0,mode=mode))])
            first=openings(y[100:100+FS//2]);last=openings(y[2*FS:2*FS+FS//2])
            self.assertEqual(last>first,faster,(mode,first,last))

    def test_tapestop_slows_stops_clean_and_comes_back(self):
        x=sine(5*FS,440.)
        for curve in (0,1):
            for stop in (40,350,1200):
                n=int(stop*48.0)
                y=self.render(TAPESTOP,x,[(FS,tapestop(0,stop=stop,curve=curve)),(2*FS,tapestop(1,stop=stop,curve=curve)),(2*FS,tapestop(0,stop=stop,curve=curve))])
                stopped=y[FS+n+200:3*FS]
                self.assertEqual(max(map(abs,stopped)),0.,(curve,stop))   # silence, no DC
                if stop>40:
                    def crossings(s):return sum(1 for a,b in zip(s,s[1:]) if (a<0)!=(b<0))
                    w=n//4
                    self.assertGreater(crossings(y[FS:FS+w]),1.5*crossings(y[FS+2*w:FS+3*w])/1.0 if curve==0 else crossings(y[FS+2*w:FS+3*w]),(curve,stop))
    def test_tapestop_start_zero_returns_at_once(self):
        x=noise(3*FS,.5)
        y=self.render(TAPESTOP,x,[(FS,tapestop(0,start=0)),(FS,tapestop(1,start=0)),(FS,tapestop(0,start=0))])
        self.assertEqual(y[2*FS+250:],f32(x[2*FS+250:]))

    def test_glitch_loops_what_it_captured(self):
        x=noise(FS//2,.5)+[0.]*FS   # the guitar stops at the press
        for size,pitch,period in ((45,50,2*1080),(45,100,1080),(8,50,2*192),(90,50,2*2160)):
            y=self.render(GLITCH,x,[(FS//2,glitch(0,size=size,pitch=pitch)),(FS,glitch(1,size=size,pitch=pitch))])
            a=y[FS//2+1000:FS//2+1000+3*period]
            self.assertEqual(a[period:],a[:-period],(size,pitch))
            self.assertGreater(max(map(abs,y[FS:])),.1,(size,pitch))   # still sounding over silence
    def test_glitch_waits_for_enough_audio(self):
        x=noise(FS,.5)
        y=self.render(GLITCH,x,[(10,glitch(0,size=90)),(FS-10,glitch(1,size=90))])
        self.assertEqual(y[:3900],f32(x[:3900]))
        self.assertNotEqual(y[6000:],f32(x[6000:]))

    def test_registry(self):
        d=json.loads((ROOT/'web/effects-48k.json').read_text())
        for t,short,params in ((91,'STUTTER',['HOLD','RATE','DUTY','SLEW','MODE','FOOT']),
                (92,'TAPESTOP',['HOLD','STOP','START','TONE','CURVE','FOOT']),
                (93,'GLITCH',['HOLD','SIZE','PITCH','SLIP','MIX','FOOT'])):
            e=d['effects'][str(t)]
            self.assertEqual(e['short'],short);self.assertEqual([p['name'] for p in e['params']],params)
            self.assertEqual(e['params'][5]['labels'],['BYPASS','LATCH','MOMENT']);self.assertEqual(e['params'][5]['initial'],2)
            self.assertIn(t,d['picker'][4])
if __name__=='__main__':unittest.main()
