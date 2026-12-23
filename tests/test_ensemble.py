"""effects/ensemble (ENSEMBLE): the Airwindows ChorusEnsemble port, through the bare kernel
host (tests/ensemble_host.c, with its own 2,048-word ring). Block entry equals the
per-sample entry bit for bit in every chunk size; the float kernel follows a double model
of the original (air stage, four 3-point voices at one to four times the base delay, each
swept a radian apart, the 0.125 sum, sweep depth following MIX); MIX 0 is the dry signal;
a held note beats as the voices drift; the deepest setting stays inside the ring; silence
stays silence. Host evidence only."""
import math,unittest
from aw_kernel import Kernel,sine,bits,rms,f32,FS
SPEED,DEPTH,MIX=range(3)
def params(speed=50,depth=67,mix=80):return [float(speed),float(depth),float(mix)]
def pcm(v):
    v=max(-3.9998,min(3.9998,v))*8192.0;return (int(v+.5) if v>=0 else int(v-.5))/8192.0
def reference(x,p):   # the original's 44.1 kHz times and rates, at 48 kHz
    A=max(0,min(1,p[0]/100));B=max(0,min(1,p[1]/100));wet=max(0,min(1,p[2]/100))
    speed=A**3*.00091875;rng=min(408,B**3*435.37415);mod=rng*wet
    d=[0.0]*2048;wr=0;sweep=math.pi/2;ap=ae=ao=0.0;out=[]
    for n,xi in enumerate(x):
        af=ap-xi
        if n%2==0:ae+=af;ao-=af;af=ae
        else:ao+=af;ae-=af;af=ao
        ao=(ao-(ao-ae)*.00358943751)*.999908134;ae=(ae-(ae-ao)*.00358943751)*.999908134;ap=xi
        d[wr]=pcm(xi+af*wet);t=0.0
        for k in range(4):
            off=min(2040,max(1,rng*(k+1)+mod*math.sin(sweep+k)));n0=int(off);f=off-n0
            a=d[(wr-n0+1)%2048];b=d[(wr-n0)%2048];c=d[(wr-n0-1)%2048]
            t+=a*(1-f)+b+c*f-((a-b)-(b-c))/50
        out.append(wet*t*.125+(1-wet)*xi)
        sweep+=speed;wr=(wr+1)%2048
    return out
class EnsembleTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.k=Kernel('ensemble','en',3)
    def test_block_matches_sample(self):
        x=sine(9000,196,.5)
        for p in (params(),params(100,100,100),params(20,30,50)):
            ref=bits(self.k.run(x,p))
            for ch in (1,7,32,64):self.assertEqual(bits(self.k.run(x,p,ch)),ref,(p,ch))
    def test_matches_double_model(self):
        x=[a+b for a,b in zip(sine(FS//2,110,.4),sine(FS//2,1320,.1))]
        for p in (params(),params(100,100,100),params(30,40,60),params(80,85,30)):
            y=self.k.run(x,p);r=reference(x,p)
            err=max(abs(a-b) for a,b in zip(y,r))
            self.assertLess(err,2e-3,(p,err))
    def test_mix_zero_is_dry(self):
        x=sine(6000,110,.6);self.assertEqual(bits(self.k.run(x,params(mix=0))),bits(x))
    def test_held_note_beats(self):
        x=sine(FS*2,330,.3);y=self.k.run(x,params(60,67,50))
        win=FS//40;env=[rms(y[i:i+win]) for i in range(FS//2,len(y)-win,win)]
        self.assertGreater(max(env)/min(env),1.2)
    def test_deepest_setting_stays_in_ring(self):
        y=self.k.run(sine(FS,82.4,.9),params(100,100,100))
        self.assertTrue(all(math.isfinite(v) and abs(v)<2 for v in y))
    def test_silence_stays_silence(self):
        y=self.k.run(sine(4000,110,.6)+[0.0]*FS*3,params(100,100,100))
        self.assertTrue(all(v==0.0 for v in y[-FS//2:]))
if __name__=='__main__':unittest.main()
