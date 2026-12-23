"""effects/wah (WAH): a foot-controlled band-pass wah, through the real registry and the
settled block entry, and the expression pedal path (MIDI CC 101 -> light DSP command).
Host evidence only; the pedal DSP cost in engine/load_budget.h is an estimate until
measured on the pedal."""
import ctypes as ct,cmath,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
WAH=67
FS=48000
def sine(f,n,a=.2):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def tone(x,f):
    s=sum(v*cmath.exp(-2j*math.pi*f*i/FS) for i,v in enumerate(x));return 2*abs(s)/len(x)
class WahTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/wah_tests.dll' if os.name=='nt' else 'build/wah_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_wah_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float
    def render(self,x,params=None,expression=0,block=True):
        c=self.c;c.ne_expression(expression);c.ne_reset(WAH)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_wah_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def gain(self,f,params,expression=0):
        x=sine(f,8192);y=self.render(x,params,expression);return tone(y[4096:],f)/tone(x[4096:],f)
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(WAH),b'WAH');self.assertEqual(c.lib_parameter_count(WAH),5)
        self.assertEqual([c.lib_bound(WAH,p,2) for p in range(5)],[50.0,50.0,50.0,1.0,0.0])   # PEDAL Q LEVEL EXP(ON) INSTR(GTR)
    def test_heel_is_low_and_toe_is_high(self):
        heel={0:0.,3:0.};toe={0:100.,3:0.}
        self.assertGreater(self.gain(350,heel),4*self.gain(2200,heel))
        self.assertGreater(self.gain(2200,toe),4*self.gain(350,toe))
        # the resonance is a boost, about +6 dB at the centre (LEVEL 50 = unity)
        self.assertGreater(self.gain(350,heel),1.6);self.assertLess(self.gain(350,heel),2.6)
        self.assertGreater(self.gain(2200,toe),1.6);self.assertLess(self.gain(2200,toe),2.6)
        mid=self.gain(880,{0:50.,3:0.});self.assertGreater(mid,1.6)                       # 350 * 2^(2.65/2) ~ 880 Hz
    def test_expression_moves_the_wah_when_exp_is_on(self):
        # EXP ON (default) and no pedal yet: PEDAL decides
        self.assertAlmostEqual(self.gain(2200,{0:100.}),self.gain(2200,{0:100.,3:0.}),places=4)
        # pedal at heel (MIDI 0 -> q 1) overrides PEDAL 100; at toe (127 -> q 128) the reverse
        self.assertGreater(self.gain(350,{0:100.},expression=1),4*self.gain(2200,{0:100.},expression=1))
        self.assertGreater(self.gain(2200,{0:0.},expression=128),4*self.gain(350,{0:0.},expression=128))
        # EXP OFF ignores the pedal
        self.assertAlmostEqual(self.gain(2200,{0:100.,3:0.},expression=1),self.gain(2200,{0:100.,3:0.}),places=4)
    def test_position_glides_without_steps(self):
        """A jump of the pedal (heel to toe) ramps over up to 40 ms instead of switching
        the filter at once: the 2.2 kHz response grows over several blocks."""
        c=self.c;x=sine(2200,16384);c.ne_expression(1);c.ne_reset(WAH);c.ne_set(0,0.)
        a=(ct.c_float*8192)(*x[:8192]);b=(ct.c_float*8192)();c.ne_render_wah_block(a,b,8192)
        c.ne_expression(128)
        a2=(ct.c_float*8192)(*x[8192:]);b2=(ct.c_float*8192)();c.ne_render_wah_block(a2,b2,8192)
        y=list(b2);win=lambda i:math.sqrt(sum(v*v for v in y[64*i:64*i+64])/64)
        first,later,final=win(0),win(4),win(100)
        self.assertLess(first,0.5*final);self.assertGreater(later,first);self.assertGreater(win(40),0.95*final)
    def test_stepped_pedal_sweeps_without_a_staircase(self):
        """A 7-bit pedal swept toward the toe arrives as steps every 12 ms (one light
        command whenever the link is free). Between arrivals the wah keeps moving: the
        response near the toe (3 cycles per 64-sample window) rises in every window of the sweep instead of jumping
        when a value lands and standing still until the next one."""
        c=self.c;fs_block=64;x=sine(FS*3/fs_block,48000,a=.1);c.ne_reset(WAH);c.ne_set(0,0.)
        step=int(.012*FS)//fs_block*fs_block
        def run(i,m):
            a=(ct.c_float*m)(*x[i:i+m]);b=(ct.c_float*m)();c.ne_render_wah_block(a,b,m);return list(b)
        q=95;c.ne_expression(1+q);y=run(0,4096)
        for i in range(4096,4096+12*step,step):q+=2;c.ne_expression(1+q);y+=run(i,step)
        win=[math.sqrt(sum(v*v for v in y[j:j+fs_block])/fs_block) for j in range(4096+2*step,4096+11*step,fs_block)]
        rises=[w1/w0 for w0,w1 in zip(win,win[1:])]
        self.assertGreater(min(rises),1.0)           # keeps moving between arrivals
        self.assertLess(max(rises),1.5*sorted(rises)[len(rises)//2])   # no window jumps far more than the typical one
    def test_extremes_stay_finite_and_bounded(self):
        x=[.9 if (i//40)%2 else -.9 for i in range(20000)]
        for q in (0.,100.):
            for pos in (0.,100.):self.render(x,{0:pos,1:q,2:100.,3:0.})
        self.render(x,{1:100.,2:100.},expression=64);self.render(x,{1:100.},block=False)
class WahExpressionControllerTests(unittest.TestCase):
    """The controller: CC 101 goes to a WAH with EXP ON on the light expression command
    (no parameter write); with EXP OFF it drives the CC 102/103 target as before."""
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/wah_editor.dll' if os.name=='nt' else 'build/wah_editor.so'),
            ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        cls.c.ge_input_volume.restype=ct.c_float
        cls.c.ge_input_gain.restype=ct.c_float
    def setUp(self):self.c.ge_init();self.settle()
    def settle(self,n=300):   # as test_live_host.LiveHostTests: the screen draws, so the boot load completes
        for _ in range(n):self.c.ge_paint();self.c.ge_pump(1)
    def test_cc101_follows_the_wah(self):
        c=self.c
        self.assertEqual(c.ge_type_change(0,WAH),1);self.settle()
        self.assertEqual(c.ge_enable(0,1),1);self.settle()            # WAH switched on
        self.assertEqual(c.ge_value(0,3),1);self.assertEqual(c.ge_value(0,0),50)
        c.ge_midi(11,0xb0,101,100);self.settle()
        self.assertEqual(c.ge_expression(),101)                      # on the DSP: 1 + MIDI value
        self.assertEqual(c.ge_value(0,0),50)                         # PEDAL itself unchanged
        c.ge_midi(11,0xb0,101,3);c.ge_midi(11,0xb0,101,7);self.settle()
        self.assertEqual(c.ge_expression(),8)                        # the newest value wins
        for v in (60,61,60,61):c.ge_midi(11,0xb0,101,v);self.settle()  # a pedal flickering between two values
        self.assertEqual(c.ge_expression(),62)                       # stays put after the first upward step
        c.ge_midi(11,0xb0,101,59);self.settle();self.assertEqual(c.ge_expression(),60)   # a real reversal (2 steps) follows
        self.assertAlmostEqual(c.ge_input_volume(),1.0)               # a WAH is on: no volume change
        self.assertEqual(c.ge_queue(0,3,0),1);self.settle()          # EXP OFF: the pedal is the input volume
        c.ge_midi(11,0xb0,101,127);self.settle()
        self.assertEqual(c.ge_expression(),60);self.assertEqual(c.ge_value(0,0),50)
        self.assertAlmostEqual(c.ge_input_volume(),1.0)
        c.ge_midi(11,0xb0,101,0);self.settle();self.assertEqual(c.ge_input_volume(),0.0)
    def test_cc101_is_the_input_volume_while_no_wah_is_on(self):
        c=self.c;vol=c.ge_input_volume
        self.assertEqual(c.ge_type_change(0,WAH),1);self.settle()
        self.assertEqual(c.ge_enable(0,0),1);self.settle()            # WAH switched off
        c.ge_midi(11,0xb0,101,64);self.settle()
        self.assertAlmostEqual(vol(),(64/127)**2,places=5)           # square taper
        self.assertEqual(c.ge_expression(),65)                       # the WAH still tracks the foot
        self.assertEqual(c.ge_value(0,0),50)                         # no parameter write
        self.assertEqual(c.ge_enable(0,1),1);self.settle()            # WAH on: unity, without moving the pedal
        self.assertAlmostEqual(vol(),1.0)
        self.assertEqual(c.ge_enable(0,0),1);self.settle()            # off again: back to the pedal
        self.assertAlmostEqual(vol(),(64/127)**2,places=5)
        c.ge_midi(11,0xb0,102,0);c.ge_midi(11,0xb0,103,1);self.settle()   # CC 102/103 choose a target (WAH Q): it wins
        self.assertAlmostEqual(vol(),1.0)
        c.ge_midi(11,0xb0,101,127);self.settle();self.assertEqual(c.ge_value(0,1),100);self.assertAlmostEqual(vol(),1.0)
    def test_input_volume_swells_without_a_staircase(self):
        """A 7-bit pedal swell arrives as steps every 8 audio blocks (~12 ms). The input
        gain keeps rising in every block between arrivals instead of jumping when a value
        lands and standing still until the next one."""
        c=self.c;c.ge_dsp_expression_volume(40);c.ge_audio(200);gains=[]
        for v in range(44,88,4):
            c.ge_dsp_expression_volume(v)
            for _ in range(8):c.ge_audio(1);gains.append(c.ge_input_gain())
        rises=[b-a for a,b in zip(gains[24:],gains[25:])]
        self.assertGreater(min(rises),0.0)
        self.assertLess(max(rises),1.5*sorted(rises)[len(rises)//2])
        c.ge_dsp_expression_volume(127);c.ge_audio(200);self.assertAlmostEqual(c.ge_input_gain(),1.0,places=4)
    def test_cc101_without_any_wah_is_the_input_volume(self):
        c=self.c;vol=c.ge_input_volume
        self.assertAlmostEqual(vol(),1.0)                            # unity until the pedal moves
        before=c.ge_value(0,0)
        c.ge_midi(11,0xb0,101,0);self.settle();self.assertEqual(vol(),0.0)
        c.ge_midi(11,0xb0,101,127);self.settle();self.assertAlmostEqual(vol(),1.0)
        self.assertEqual(c.ge_value(0,0),before)                     # block 1 untouched
if __name__=='__main__':unittest.main()
