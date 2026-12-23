"""The NAM block's tone and cab controls (effects/nam). The model and the cab play on the controller, so a wire stands in
for them here. Host evidence only: the DSP cost of these controls is an estimate until measured on the pedal."""
import ctypes as ct,math,os,random,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
MODEL,GAIN,LEVEL,BASS,MIDDLE,TREBLE,VOL,LOW,HIGH=range(9)
class NamBlockTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/nam_block_tests.dll' if os.name=='nt' else 'build/nam_block_tests.so'),ROOT/'tests/nam_block_host.c')))
        F=ct.POINTER(ct.c_float)
        c.nb_start.argtypes=[ct.c_uint,ct.c_float];c.nb_set.argtypes=[ct.c_uint,ct.c_float];c.nb_run.argtypes=[F,ct.c_uint]
        c.nb_cut.argtypes=[F,ct.c_uint,ct.c_float,ct.c_float];c.nb_tone.argtypes=[F,ct.c_uint,F];c.nb_kept.restype=ct.c_float
        c.nb_mode.argtypes=[F];c.nb_pair.argtypes=[F,F,ct.c_uint]
    def run_block(self,x):
        a=(ct.c_float*len(x))(*x);self.assertEqual(self.c.nb_run(a,len(x)//64),len(x));return list(a)
    def settle(self):
        for _ in range(4):self.run_block([0.0]*64*400)
    def noise(self,n=64*100,a=.2):
        r=random.Random(5);return [r.uniform(-a,a) for _ in range(n)]
    def start(self,cab=1,scale=1.0,**knobs):
        self.c.nb_start(cab,scale)
        for k,v in knobs.items():self.assertEqual(self.c.nb_set(globals()[k],v),1,k)
        self.settle()
    def close(self,a,b,tol=2e-5):self.assertLess(max(abs(u-v) for u,v in zip(a,b)),tol)
    def test_flat_controls_change_nothing(self):
        x=self.noise();self.start();self.close(self.run_block(x),x,1e-6)
        self.start(LOW=19.0,HIGH=20000.0);self.close(self.run_block(x),x,1e-6)          # under 20 Hz and at 20 kHz: off
    def test_tone_is_the_eq_blocks(self):
        x=self.noise()
        for db in ((6.,0.,0.),(0.,-9.,0.),(0.,0.,12.),(-12.,5.,-3.)):
            for cab in (0,1):                                                           # with and without a cab
                self.start(cab,BASS=db[0],MIDDLE=db[1],TREBLE=db[2]);y=self.run_block(x)
                a=(ct.c_float*len(x))(*x);self.c.nb_tone(a,len(x),(ct.c_float*3)(*db));self.close(y,list(a),2e-4)
    def test_cuts_are_the_ir_blocks(self):
        x=self.noise()
        for low,high in ((100.,20000.),(0.,5000.),(80.,8000.)):
            self.start(LOW=low,HIGH=high);y=self.run_block(x)
            a=(ct.c_float*len(x))(*x);self.c.nb_cut(a,len(x)//64,low,high);self.close(y,list(a),2e-4)
    def test_cab_volume(self):
        x=self.noise();self.start(VOL=25.0);self.close(self.run_block(x),[v*.25 for v in x])
        self.start(VOL=0.0);self.assertLess(max(map(abs,self.run_block(x))),1e-6)
    def test_without_a_cab_its_controls_do_nothing(self):
        x=self.noise();self.start(0,VOL=0.0,LOW=400.0,HIGH=1000.0);self.close(self.run_block(x),x,1e-6)
        self.c.nb_cab(1);self.assertLess(max(map(abs,self.run_block(x))),1e-6)           # a cab chosen: they return
    def test_everything_up_is_limited_and_never_mutes(self):
        self.start(scale=1.0,GAIN=12.0,LEVEL=100.0,BASS=12.0,MIDDLE=12.0,TREBLE=12.0,VOL=100.0)
        y=self.run_block([math.sin(2*math.pi*200*i/48000) for i in range(6400)]);self.assertLessEqual(max(map(abs,y)),8.0)
    def test_turning_a_knob_does_not_click(self):
        """A 200 Hz tone while each control goes from one end to the other: no step larger than the louder tone's own."""
        x=[.1*math.sin(2*math.pi*200*i/48000) for i in range(64*400)];step=.1*2*math.pi*200/48000
        for knob,a,b in ((BASS,-12.,12.),(MIDDLE,12.,-12.),(TREBLE,0.,12.),(VOL,0.,100.),(LOW,0.,400.),(HIGH,20000.,1000.)):
            self.start();self.c.nb_set(knob,a);self.settle();self.run_block(x[:64*75])   # whole periods
            self.c.nb_set(knob,b);y=self.run_block(x)
            self.assertLess(max(abs(q-p) for p,q in zip(y,y[1:])),step*4.4,knob)
    def pair(self,x):
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();self.assertEqual(self.c.nb_pair(a,b,len(x)//64),1);return list(a),list(b)
    def test_an_ir_block_hears_the_cabinet_while_the_nam_is_off(self):
        """The wire's 0.5 is the cabinet; LEVEL 25 is another 0.25. On: both. Off: the chain has the input, the IR block
        after the NAM the cabinet alone."""
        self.start(0,.5,LEVEL=25.0);x=self.noise()
        chain,ir=self.pair(x);self.close(chain,[v*.125 for v in x]);self.close(ir,chain,1e-9)
        self.c.nb_on(0);self.settle();chain,ir=self.pair(x);self.close(chain,x,1e-4);self.close(ir,[v*.5 for v in x],1e-6)
        self.c.nb_on(1);self.settle();chain,ir=self.pair(x);self.close(chain,[v*.125 for v in x],1e-4);self.close(ir,chain,1e-9)
    def test_switching_the_nam_does_not_click_in_the_ir_block(self):
        x=[.1*math.sin(2*math.pi*200*i/48000) for i in range(64*75)];step=.1*2*math.pi*200/48000
        self.start(0,1.0,LEVEL=60.0,BASS=6.0);last=None
        for on in (1,0,1,0,1):
            self.c.nb_on(on);_,ir=self.pair(x);y=ir if last is None else [last]+ir;last=ir[-1]
            self.assertLess(max(abs(q-p) for p,q in zip(y,y[1:])),step*3.2)
    def test_flat_again_leaves_nothing_behind(self):
        self.start(BASS=6.0,LOW=100.0,HIGH=4000.0);self.run_block(self.noise())
        for k,v in ((BASS,0.0),(LOW,0.0),(HIGH,20000.0)):self.c.nb_set(k,v)
        self.settle();self.assertEqual(self.c.nb_kept(),0.0);x=self.noise();self.close(self.run_block(x),x,1e-6)
    def test_the_load_counts_the_controls_in_use(self):
        flat=[0.,0.,50.,0.,0.,0.,50.,0.,20000.,0.];mode=lambda **k:self.c.nb_mode((ct.c_float*10)(*[k.get('p%d'%i,v) for i,v in enumerate(flat)]))
        self.assertEqual(mode(),0);self.assertEqual(mode(p0=5.,p1=6.,p2=80.,p6=10.),0)
        for k in (dict(p3=1.),dict(p4=-1.),dict(p5=.5),dict(p7=20.),dict(p8=19750.)):self.assertEqual(mode(**k),1,k)
        self.assertGreater(self.c.nb_cost(1),self.c.nb_cost(0));self.assertEqual(self.c.nb_cost(0),self.c.nb_cost(255))
if __name__=='__main__':unittest.main()
