"""effects/freqout (FREQOUT): controlled harmonic feedback, through the bare
kernel host (tests/freqout_host.c). The settled block entry must match the
per-sample entry bit for bit in all seven TYPEs and both DRY settings; GAIN 0
must be the input bit for bit; silence must stay exact silence and the
harmonic must die out to exact zero after the note (no self-oscillation);
2ND on a decaying A2 (110 Hz) and E4 (330 Hz) must put the harmonic's peak at
220 / 660 Hz, SUB, 3RD and 5TH at 0.5, 3 and 5 x; DRY OFF must leave no dry
guitar; ONSET must set how fast it swells. Host evidence only."""
import cmath,ctypes as ct,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
FS=48000
def guitar(f,secs=3.,a=.3,tau=2.,n_h=8):
    """A plucked-string stand-in: harmonics 1/h, decaying with time constant tau."""
    w=[2*math.pi*f*h/FS for h in range(1,n_h+1)]
    x=[sum(math.sin(wh*i)/(h+1) for h,wh in enumerate(w)) for i in range(int(secs*FS))]
    g=a/max(map(abs,x[:2000]));k=-1/(tau*FS)
    return [g*v*math.exp(k*i) for i,v in enumerate(x)]
def bits(x):return [struct.pack('<f',v) for v in x]
def fft(x):
    """Iterative radix-2 FFT of a list whose length is a power of two (standard library only)."""
    n=len(x);j=0;x=list(x)
    for i in range(1,n):
        b=n>>1
        while j&b:j^=b;b>>=1
        j|=b
        if i<j:x[i],x[j]=x[j],x[i]
    m=2
    while m<=n:
        h=m//2;tw=[cmath.exp(-2j*math.pi*k/m) for k in range(h)]
        for s in range(0,n,m):
            for k in range(h):
                u=x[s+k];v=x[s+k+h]*tw[k];x[s+k]=u+v;x[s+k+h]=u-v
        m*=2
    return x
def spectrum(y,n=65536):
    """Magnitudes of the Hann-windowed y, zero-padded to n points, and the bin width in Hz."""
    L=len(y);w=[.5-.5*math.cos(2*math.pi*i/(L-1)) for i in range(L)]
    X=fft([v*wi for v,wi in zip(y,w)]+[0.]*(n-L));return [abs(v) for v in X[:n//2+1]],FS/n
def peak_hz(y,lo=40.,hi=4000.):
    s,df=spectrum(y);a,b=int(math.ceil(lo/df)),int(hi/df)
    return df*max(range(a,b+1),key=s.__getitem__)
class FreqoutTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=c=ct.CDLL(str(build(ROOT/('build/freqout_tests.dll' if os.name=='nt' else 'build/freqout_tests.so'),ROOT/'tests/freqout_host.c')))
        F=ct.POINTER(ct.c_float)
        c.fo_sample.argtypes=[F,F,ct.c_uint,F];c.fo_sample.restype=None
        c.fo_block.argtypes=[F,F,ct.c_uint,F,ct.c_uint];c.fo_block.restype=None
        c.fo_state_bytes.restype=ct.c_uint
    def run_(self,x,p,block=0):
        c=self.c;c.fo_reset();n=len(x)
        a=(ct.c_float*n)(*x);y=(ct.c_float*n)();q=(ct.c_float*4)(*p)
        (c.fo_block(a,y,n,q,block) if block else c.fo_sample(a,y,n,q))
        return list(y)
    def test_state_fits_the_slot(self):
        self.assertLessEqual(self.c.fo_state_bytes(),160)
    def test_block_entry_equals_the_sample_entry(self):
        x=guitar(110.,1.5)+[0.]*(FS//2)+guitar(330.,1.)
        for typ in range(7):
            for dry in (0,1):
                p=[65.,20.,float(typ),float(dry)];ref=bits(self.run_(x,p))
                for chunk in (1,13,64):self.assertEqual(bits(self.run_(x,p,chunk)),ref,(typ,dry,chunk))
    def test_gain_zero_is_the_input(self):
        x=guitar(196.,1.);self.assertEqual(bits(self.run_(x,[0.,40.,2.,0.],64)),bits([struct.unpack('<f',struct.pack('<f',v))[0] for v in x]))
    def test_silence_and_no_self_oscillation(self):
        self.assertEqual(max(map(abs,self.run_([0.]*FS,[100.,0.,2.,1.],64))),0.)
        y=self.run_(guitar(110.,1.5,tau=.3)+[0.]*(3*FS),[100.,0.,6.,1.],64)
        self.assertGreater(max(map(abs,y[:FS])),.05)
        self.assertEqual(max(map(abs,y[-FS:])),0.)
    def test_harmonic_peaks(self):
        for f in (110.,330.):
            for typ,k in ((0,.5),(1,1.),(2,2.),(3,3.),(4,5.)):
                if f*k>3600:continue
                y=self.run_(guitar(f,2.),[65.,0.,float(typ),1.],64)
                pk=peak_hz(y[FS//2:FS+FS//2],lo=30.)
                print('f %.0f TYPE %d: peak %.1f Hz (want %.1f)'%(f,typ,pk,f*k))
                self.assertAlmostEqual(pk,f*k,delta=max(3.,.02*f*k),msg=(f,typ))
    def test_dry_off_leaves_only_the_harmonic(self):
        x=guitar(110.,2.);y=self.run_(x,[65.,0.,2.,1.],64)
        # no dry: within the first 2 ms (before any swell) the output is silent
        self.assertLess(max(map(abs,y[:88])),1e-3)
        # the 110 Hz fundamental is far below the 220 Hz harmonic
        s,df=spectrum(y[FS//2:FS+FS//2]);a110=s[round(110/df)];a220=s[round(220/df)]
        self.assertLess(a110,.1*a220)
        z=self.run_(x,[65.,0.,2.,0.],64)
        self.assertGreater(max(abs(a-b) for a,b in zip(z,x)),.05)   # DRY ON: guitar plus harmonic
    def test_onset_sets_the_swell(self):
        x=guitar(147.,3.,tau=4.)
        def wet_rms(on,a,b):
            y=self.run_(x,[65.,on,2.,1.],64);s=y[int(a*FS):int(b*FS)];return math.sqrt(sum(v*v for v in s)/len(s))
        fast,slow=wet_rms(0.,.1,.25),wet_rms(100.,.1,.25)
        print('first 100-250 ms: ONSET 0 %.4f, ONSET 100 %.4f'%(fast,slow))
        self.assertGreater(fast,5*slow)
        self.assertGreater(wet_rms(100.,2.5,3.),.5*wet_rms(0.,2.5,3.))   # both bloom fully
    def test_dry_on_transients_stay_in_headroom(self):
        """DRY on: an in-range transient during the swell (the envelope still lags it) must not push the sum past 0.98."""
        base=guitar(110.,2.,a=.3,tau=4.);worst=0.
        for typ in (0,2,6):
            for at in (.15,.3,.6,1.2):
                for shape in ('spike','burst'):
                    x=list(base);i0=int(at*FS)
                    if shape=='spike':x[i0]=.95;x[i0+40]=-.95
                    else:
                        for k in range(88):x[i0+k]=.95*math.sin(2*math.pi*1000.*k/FS)
                    y=self.run_(x,[100.,0.,float(typ),0.],64);m=max(map(abs,y));worst=max(worst,m)
                    self.assertLessEqual(m,.98+1e-6,(typ,at,shape))
        print('DRY on, 0.95 transients: peak %.4f'%worst)
    def test_bounded(self):
        for typ in range(7):
            x=guitar(82.4,2.,a=.9);y=self.run_(x,[100.,0.,float(typ),1.],64)
            self.assertLessEqual(max(map(abs,y)),.5001)
if __name__=='__main__':unittest.main()
