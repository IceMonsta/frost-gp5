"""effects/nasty (NASTY): the Airwindows PitchNasty port, through the bare kernel host
(tests/nasty_host.c, with its own 2,048-word ring). Block entry equals the per-sample
entry bit for bit in every chunk size; the float kernel follows a double model of the
original's loop (16-bit ring cut toward zero, whole-sample loop length); INTERVAL +12
moves a note up an octave and -12 down one; INTERVAL 0 is the input one loop late;
MIX 0 is the dry signal at LEVEL; full FEEDBACK stays bounded; silence stays silence.
Host evidence only."""
import math,unittest
from aw_kernel import Kernel,sine,bits,rms,f32,FS
INTERVAL,BEND,GRIND,FEEDBACK,MIX,LEVEL=range(6)
def params(interval=7,bend=0,grind=25,feedback=0,mix=50,level=50):
    return [float(interval),float(bend),float(grind),float(feedback),float(mix),float(level)]
def store(v):
    v=max(-3.9998,min(3.9998,v))*8192.0;return int(v)/8192.0   # cut toward zero
def reference(x,p):
    note=int(round(max(-12,min(12,p[0]))));bend=max(-100,min(100,p[1]))*.12
    speed=2**((note+bend)/12);g=max(0,min(1,p[2]/100));fbk=max(0,min(1,p[3]/100))*.98
    wet=max(0,min(1,p[4]/100));lev=(p[5]*.02)**2
    w=int(183.486239*2**(-(int(g*72)-36)/12))
    d=[0.0]*2048;i=1;o=1.0;sw=0.0;fb=0.0;tr=False;out=[]
    for xi in x:
        v=xi+fb*fbk
        if abs(fb)>1:v/=abs(fb)
        if fbk>0 and abs(v)>.5:
            u=min(3.0,2*(abs(v)-.5));v=math.copysign(.5+.5*u*(27+u*u)/(27+9*u*u),v)   # the knee (nasty.c na_knee)
        d[i]=store(v);i+=1;o+=speed
        if tr and o>i:sw=1.0;tr=False
        if i>=w:i-=w
        if o>=w:o-=w;tr=True
        c=int(o);f=o-c;c%=w;c1=(c+1)%w
        v=d[c]+(d[c1]-d[c])*f;h=d[i];dd=abs(v-h)
        if sw>dd*2:sw=sw*.5+dd
        v=h*sw+v*(1-sw);fb=v
        out.append(lev*(wet*v+(1-wet)*xi))
    return out
def crossings(x):return sum(1 for a,b in zip(x,x[1:]) if a<0<=b)/(len(x)/FS)
class NastyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.k=Kernel('nasty','na',6)
    def test_block_matches_sample(self):
        x=sine(9000,196,.5)
        for p in (params(),params(-5,40,80,70,100,60),params(12,-100,0,100,100)):
            ref=bits(self.k.run(x,p))
            for ch in (1,7,32,64):self.assertEqual(bits(self.k.run(x,p,ch)),ref,(p,ch))
    def test_matches_double_model(self):
        x=[a+b for a,b in zip(sine(FS//2,110,.4),sine(FS//2,523.3,.15))]
        for p in (params(12,mix=100),params(-12,grind=50,feedback=40),params(0,grind=0,mix=70),params(12,grind=100,feedback=90,mix=100)):
            y=self.k.run(x,p);r=reference(x,p)
            bad=sum(1 for a,b in zip(y,r) if abs(a-b)>1e-3)
            self.assertLess(bad,len(x)*.005,(p,bad))
    def test_octave_up_and_down(self):
        # the loop's seams spread the note into lines a loop rate apart, so the pitch is
        # read from the zero crossings, not from one frequency bin
        x=sine(FS//2,220,.3);tail=slice(FS//8,FS//2)
        for iv,lo,hi in ((12,400,500),(7,300,400),(0,215,225),(-12,95,140)):
            f=crossings(self.k.run(x,params(iv,mix=100))[tail])
            self.assertTrue(lo<f<hi,(iv,f))
    def test_unison_is_one_loop_late(self):
        x=sine(6000,330,.4);y=self.k.run(x,params(0,grind=25,mix=100))
        w=int(183.486239*2**(18/12))-1   # the slot at the write head was written a loop less one sample ago
        self.assertLess(max(abs(y[n]-x[n-w]) for n in range(w,len(x))),2/8192)
    def test_mix_zero_is_dry_at_level(self):
        x=sine(4000,110,.6)
        for lev in (50,70):
            y=self.k.run(x,params(mix=0,level=lev));k=f32(lev*f32(.02));g=f32(k*k)
            self.assertEqual(bits(y),bits([f32(g*f32(a)) for a in x]))
    def test_full_feedback_is_bounded(self):
        y=self.k.run(sine(FS,82.4,.9)+[0.0]*FS,params(12,bend=50,grind=0,feedback=100,mix=100,level=100))
        self.assertTrue(all(math.isfinite(v) and abs(v)<=4*4 for v in y))
    def test_silence_stays_silence(self):
        y=self.k.run(sine(4000,110,.6)+[0.0]*FS*2,params(7,grind=10,feedback=60,mix=100))
        self.assertTrue(all(v==0.0 for v in y[-FS//2:]))
if __name__=='__main__':unittest.main()
