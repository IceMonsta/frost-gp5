"""effects/point (POINT): the Airwindows Point port, through the bare kernel host
(tests/point_host.c). Block entry equals the per-sample entry bit for bit in every chunk
size; the float kernel follows a double model of the original's followers (two banks
taking turns, gain nib / nob held to 8); a steady note comes out at LEVEL; POINT above 0
brings the attack up (SPEED 30) and below 0 takes it down; POINT 0 is close to transparent; the gain
never passes 8; silence stays silence. Host evidence only."""
import math,unittest
from aw_kernel import Kernel,sine,bits,rms,FS
POINT,SPEED,LEVEL=range(3)
def params(point=40,speed=30,level=50):return [float(point),float(speed),float(level)]
def reference(x,p):
    pt=max(-1,min(1,p[0]/100));C=max(0,min(1,p[1]/100));lev=(p[2]*.02)**2
    nibdiv=1/(.91875*(C+.2)**7);nobdiv=nibdiv/(1.001-pt) if pt>0 else nibdiv*(1.001-(pt*.75)**2)
    nib=[0.0,0.0];nob=[0.0,0.0];out=[]
    for i,v in enumerate(x):
        b=i&1;a=abs(v)
        nib[b]=(nib[b]+a/nibdiv)/(1+1/nibdiv);nob[b]=(nob[b]+a/nobdiv)/(1+1/nobdiv)
        g=nib[b]/max(nob[b],1e-12);out.append(lev*min(g,8.0)*v)
    return out
def pluck(n=8000,f=196,silence=2000,a=.5,decay=.0004):
    return [0.0]*silence+[a*math.exp(-decay*i)*math.sin(2*math.pi*f*i/FS) for i in range(n)]
class PointTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.k=Kernel('point','pt',3)
    def test_block_matches_sample(self):
        x=pluck()
        for p in (params(),params(100,90),params(-100,10,70)):
            ref=bits(self.k.run(x,p))
            for ch in (1,7,32,64):self.assertEqual(bits(self.k.run(x,p,ch)),ref,(p,ch))
    def test_matches_double_model(self):
        x=pluck()
        for p in (params(),params(100,80),params(-80,20),params(0,50,80)):
            y=self.k.run(x,p);r=reference(x,p)
            err=max(abs(a-b) for a,b in zip(y,r));peak=max(abs(v) for v in r)
            self.assertLess(err,2e-3*peak,(p,err,peak))
    def test_steady_note_at_level(self):
        x=sine(FS,220,.3)
        for p in (params(60),params(-100),params(30,30,70)):   # past SPEED ~40 the fast follower ripples with the wave (the original's grit)
            y=self.k.run(x,p);tail=slice(FS//2,FS)
            want=(p[2]*.02)**2
            self.assertAlmostEqual(rms(y[tail])/rms(x[tail]),want,delta=.03*want,msg=p)
    def test_point_shapes_the_attack(self):
        x=pluck();att=slice(2000,2000+441)   # the first 10 ms of the note
        up,flat,down=(rms(self.k.run(x,params(v))[att]) for v in (60,0,-100))
        self.assertGreater(up,1.25*flat);self.assertLess(down,.8*flat)
    def test_point_zero_is_near_transparent(self):
        x=pluck();y=self.k.run(x,params(0))
        self.assertLess(max(abs(a-b) for a,b in zip(x,y)),.02*max(abs(v) for v in x))
    def test_gain_held_to_eight(self):
        x=pluck(a=.9);y=self.k.run(x,params(100,100,50))
        self.assertTrue(all(abs(b)<=8*abs(a)*1.0001+1e-12 for a,b in zip(x,y)))
    def test_silence_stays_silence(self):
        y=self.k.run(pluck(n=4000)+[0.0]*FS,params(100,0))
        self.assertTrue(all(v==0.0 for v in y[-FS//2:]))
if __name__=='__main__':unittest.main()
