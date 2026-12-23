"""effects/bassdrv (BASSDRV): the Airwindows BassDrive port, through the bare kernel host
(tests/bassdrv_host.c). The settled block entry must match the per-sample entry bit for bit
in every chunk size; the float kernel must follow a double-precision model of its own
processing (second-order sections, PRESENCE and HIGH in two alternating banks, sine soft
clips) within the float rounding of the LOW sections; at small signal every band must stay
close to the original's band filters near its peak; each band knob must bring in its own range (LOW the low end, PRESENCE the top); the
output must stay bounded by LEVEL; silence must stay silence. Host evidence only."""
import ctypes as ct,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
FS=48000
PRESENCE,HIGH,MID,LOW,DRIVE,LEVEL=range(6)
COEF=[(1.9152966321,-0.2828214615,0.2613069963,-0.8628193852,0.5387164389),
      (-0.5141967433,-0.2828214615,1.0195930909,-1.9633013869,2.1020162751),
      (-1.1790257790,-0.6292082828,2.7785843605,-4.6638295236,3.5142515802),
      (-1.9193504547,-0.9195964462,3.7538173833,-5.7487775603,3.9145559258)]
def sine(n,f,a=.3):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def bits(x):return [struct.pack('<f',v) for v in x]
def params(**k):
    p=[50.0]*6
    for name,v in k.items():p[globals()[name.upper()]]=float(v)
    return p
def clip(v):return math.copysign(math.sin(min(abs(v),math.pi/2)),v)
# The kernel's sections (k, b1, a1, a2), as in effects/bassdrv/bassdrv.c.
GAIN={'pres':0.914718975,'high':1.03381286}   # at the first section
SEC={'pres':[(1,-2,0,0),(1,1.73205081,-0.0546491853,-0.536777695),(1,2,0.915753371,-0.583824776)],
     'high':[(1,-0.716735899,0.687634297,-0.442152718),(1,-2,1.5831151,-0.70876895),(1,2,0,0)],
     'mid':[(2.13970666,0,1.80733141,-0.829617655),(1,-2,0,0),(1,-1.81628635,1.97384294,-0.97430113)],
     'low':[(2.03498994,-4.06997988,0,0),(1,0,1.99325192,-0.99328991),(1,-1.98288972,1.96789093,-0.968727165)]}
def reference(x,p):
    """The kernel's processing in double (sections, banks, soft clips)."""
    A,B,C,D,E=(v/100 for v in p[:5]);lev=p[5]*.02
    pres,high,mid,low,drive=A**5*8,B**3*4,C**2,D/4,E*2
    st={'pres':[[[0.0,0.0] for _ in range(3)] for _ in range(2)],'high':[[[0.0,0.0] for _ in range(3)] for _ in range(2)],
        'mid':[[0.0,0.0] for _ in range(3)],'low':[[0.0,0.0] for _ in range(3)]};fl=0;out=[]
    def band(z,v,secs):
        for s,(k,b1,a1,a2) in zip(z,secs):
            y=k*v+s[0];s[0]=b1*v+a1*y+s[1];s[1]=k*v+a2*y;v=y
        return v
    for xi in x:
        s=clip(band(st['pres'][fl],xi*pres*GAIN['pres'],SEC['pres']))+clip(band(st['high'][fl],clip(xi*high)*high*GAIN['high'],SEC['high']))
        s+=band(st['mid'],clip(xi*mid)*mid,SEC['mid'])+band(st['low'],clip(xi*low)*low,SEC['low'])
        out.append(lev*clip(s*drive));fl^=1
    return out
def original_band(k,f):
    """|H(z^2)| of the original's band k (two half-rate banks), which runs at 44.1 kHz, at f Hz."""
    a,c2,c3,c4,c5=COEF[k];z=complex(math.cos(4*math.pi*f/44100),-math.sin(4*math.pi*f/44100))   # z^-2 at full rate
    num=sum(t*z**i for i,t in enumerate((1,a,-1,-2*a,-1,a,1)));den=1-c5*z-c4*z**2-c3*z**3-c2*z**4
    return abs(num/den)
def goertzel(x,f):
    re=sum(v*math.cos(2*math.pi*f*i/FS) for i,v in enumerate(x));im=sum(v*math.sin(2*math.pi*f*i/FS) for i,v in enumerate(x))
    return 2*math.hypot(re,im)/len(x)
def rms(x):return math.sqrt(sum(v*v for v in x)/len(x))
class BassdrvTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/bassdrv_tests.dll' if os.name=='nt' else 'build/bassdrv_tests.so'),ROOT/'tests/bassdrv_host.c')))
        F=ct.POINTER(ct.c_float)
        c.bd_reset.argtypes=[];c.bd_reset.restype=None
        c.bd_sample.argtypes=[F,F,ct.c_uint,F];c.bd_sample.restype=None
        c.bd_block.argtypes=[F,F,ct.c_uint,F,ct.c_uint];c.bd_block.restype=None
    def run_(self,x,p,which='bd_sample',chunk=64):
        c=self.c;c.bd_reset();n=len(x)
        xa=(ct.c_float*n)(*x);ya=(ct.c_float*n)();pa=(ct.c_float*6)(*p)
        if which=='bd_sample':c.bd_sample(xa,ya,n,pa)
        else:c.bd_block(xa,ya,n,pa,chunk)
        return list(ya)
    def test_block_matches_sample(self):
        x=sine(5000,82.4,.5)
        for p in (params(),params(presence=90,high=80,drive=100),params(low=100,mid=0)):
            ref=bits(self.run_(x,p))
            for ch in (1,7,32,64):self.assertEqual(bits(self.run_(x,p,'bd_block',ch)),ref,(p,ch))
    def test_matches_double_reference(self):
        x=[a+b for a,b in zip(sine(FS,55,.4),sine(FS,1300,.1))]
        for p in (params(),params(presence=100,high=100,mid=100,low=100,drive=100),params(low=100,presence=0,high=0,mid=0,drive=30)):
            y=self.run_(x,p);r=reference(x,p)
            err=max(abs(a-b) for a,b in zip(y,r))
            # LOW's float sections (poles at 0.996) carry rounding near -50 dB of the output.
            self.assertLess(err,6e-3*max(1e-3,max(abs(v) for v in r)),(p,err))
    def test_bands_follow_the_original(self):
        # Small signal, one band at a time, so every clip is linear: output/input at f is the band's
        # gain times its filter. The original's filters run at 44.1 kHz; at 48 kHz every band stays
        # within 0.6 dB up to 4 kHz (1.5 dB at 6.3 kHz) where it is within 20 dB of its peak.
        knob={0:'presence',1:'high',2:'mid',3:'low'};gain={0:8.0,1:16.0,2:1.0,3:1/16}
        grid=[40,63,100,160,250,400,630,1000,1600,2500,4000,6300]
        for k in range(4):
            peak=max(original_band(k,f) for f in range(20,8000,5))
            for f in grid:
                h=original_band(k,f)
                if h<peak/10:continue
                n=int(FS*.6);amp=1e-4 if k<3 else 1e-2
                p=params(**{name:(100 if i==k else 0) for i,name in knob.items()},drive=50,level=50)
                y=self.run_(sine(n,f,amp),p)
                tail=y[n//3:];tail=tail[:len(tail)-len(tail)%1]
                got=goertzel(tail,f)/amp;want=gain[k]*h
                self.assertLess(abs(20*math.log10(got/want)),1.5 if f>4000 else .6,(knob[k],f,got,want))
    def test_bands(self):
        lo=sine(FS//2,60,.3);hi=sine(FS//2,4000,.3)
        a=rms(self.run_(lo,params(presence=0,high=0,mid=0,low=0,drive=60))[FS//4:])
        lo_on=rms(self.run_(lo,params(presence=0,high=0,mid=0,low=100,drive=60))[FS//4:])
        hi_on=rms(self.run_(hi,params(presence=100,high=0,mid=0,low=0,drive=60))[FS//4:])
        hi_low=rms(self.run_(hi,params(presence=0,high=0,mid=0,low=100,drive=60))[FS//4:])
        self.assertEqual(a,0.0)
        self.assertGreater(lo_on,0.01);self.assertGreater(hi_on,0.01)
        self.assertGreater(lo_on,5*hi_low)
    def test_bounded(self):
        x=sine(FS//2,110,1.5)
        for lev in (0,50,100):
            y=self.run_(x,params(presence=100,high=100,mid=100,low=100,drive=100,level=lev))
            self.assertLessEqual(max(abs(v) for v in y),lev*.02+1e-6)
    def test_silence(self):
        x=sine(3000,82.4,.5)+[0.0]*(3*FS)
        y=self.run_(x,params(presence=80,high=80,mid=80,low=80,drive=80))
        self.assertEqual(max(abs(v) for v in y[-FS:]),0.0)
if __name__=='__main__':unittest.main()
