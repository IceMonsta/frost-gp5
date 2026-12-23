"""effects/flutter (FLUTTER): the Airwindows Flutter2 port, through the bare kernel host
(tests/flutter_host.c, with its own 2,048-word ring). Block entry equals the per-sample
entry bit for bit in every chunk size; the float kernel follows a model of the original
(sine-swept delay up to 196 samples, a new random share of SPEED each cycle); FLUTTER 0
passes the note through the ring unchanged; MIX 0 is the dry signal; a held note wobbles
in pitch; silence stays silence. Host evidence only."""
import math,unittest
from aw_kernel import Kernel,sine,bits,rms,f32,FS
FLUTTER,SPEED,MIX=range(3)
def params(flutter=50,speed=50,mix=100):return [float(flutter),float(speed),float(mix)]
def pcm(v):
    v=max(-3.9998,min(3.9998,v))*8192.0;return (int(v+.5) if v>=0 else int(v-.5))/8192.0
def reference(x,p):
    A=max(0,min(1,p[0]/100));B=f32(max(0,min(1,f32(p[1])*f32(.01))));wet=max(0,min(1,p[2]/100))
    depth=A**4*97.9591837;freq=f32(f32(f32(B*B)*B)*f32(.018375/6.28318531))
    d=[0.0]*2048;wr=0;ph=f32(.5);nm=f32(.5);r=0x9E3779B9;out=[]
    for xi in x:
        d[wr]=pcm(xi);off=depth+depth*math.sin(2*math.pi*ph)
        ph=f32(ph+f32(nm*freq))
        if ph>=1:
            ph=f32(ph-1)
            r^=(r<<13)&0xffffffff;r^=r>>17;r^=(r<<5)&0xffffffff
            nm=f32(.24+f32((r>>8)*f32(.74/16777216)))
        n0=int(off);f=off-n0;a=d[(wr-n0)%2048];b=d[(wr-n0-1)%2048]
        out.append(wet*(a+(b-a)*f)+(1-wet)*xi);wr=(wr+1)%2048
    return out
def periods(y):
    z=[i-a/(b-a) for i,(a,b) in enumerate(zip(y,y[1:]),1) if a<0<=b]
    return [b-a for a,b in zip(z,z[1:])]
class FlutterTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.k=Kernel('flutter','fl',3)
    def test_block_matches_sample(self):
        x=sine(9000,196,.5)
        for p in (params(),params(100,100,60),params(20,10)):
            ref=bits(self.k.run(x,p))
            for ch in (1,7,32,64):self.assertEqual(bits(self.k.run(x,p,ch)),ref,(p,ch))
    def test_matches_model(self):
        x=[a+b for a,b in zip(sine(FS//2,110,.4),sine(FS//2,880,.1))]
        for p in (params(),params(100,100,100),params(70,30,60),params(40,90,80)):
            y=self.k.run(x,p);r=reference(x,p)
            err=max(abs(a-b) for a,b in zip(y,r))
            self.assertLess(err,2e-3,(p,err))
    def test_zero_flutter_passes_through(self):
        x=sine(6000,220,.6);y=self.k.run(x,params(0))
        self.assertLess(max(abs(a-b) for a,b in zip(x,y)),.51/8192)
    def test_mix_zero_is_dry(self):
        x=sine(6000,110,.6);self.assertEqual(bits(self.k.run(x,params(mix=0))),bits(x))
    def test_note_wobbles_irregularly(self):
        x=sine(FS*2,440,.3)
        still=periods(self.k.run(x,params(0)))
        wob=periods(self.k.run(x,params(70,40)))
        sd=lambda v:math.sqrt(sum((a-sum(v)/len(v))**2 for a in v)/len(v))
        self.assertLess(sd(still),.01);self.assertGreater(sd(wob),.5)
    def test_silence_stays_silence(self):
        y=self.k.run(sine(4000,110,.6)+[0.0]*FS,params(100,100))
        self.assertTrue(all(v==0.0 for v in y[-FS//2:]))
if __name__=='__main__':unittest.main()
