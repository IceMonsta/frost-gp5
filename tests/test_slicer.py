"""effects/slicer (SLICER, ID 82): the rhythmic tremolo through the real registry and its block entry.
Host evidence only; the DSP cost in engine/load_budget.h comes from the ARM emulator."""
import unittest
from new_effect_probe import FS,Probe,rms,sine
PATTERN,RATE,DEPTH,SHAPE,WIDTH=range(5)
STEPS=['########........','##..##..##..##..','#.#.#.#.#.#.#.#.','#.#.#.#.#.#.#.#.','#.###.###.###.##','###.###.###.###.',
       '..##..##..##..##','#..#..#.#..#..#.','#..#..#...#.#...','#.##.##.#.##.##.','#.##.#.##.#.##.#','#########.#.#.#.']
class SlicerTests(Probe,unittest.TestCase):
    TYPE=82;NAME='slicer'
    def test_registry(self):self.check_registry(b'SLICER',['PATTERN','RATE','DEPTH','SHAPE','WIDTH'],'MODULATION',workspace=False,stereo=True)
    def test_every_pattern_is_the_one_drawn(self):
        """RATE 2.00 HZ = 120 BPM: a sixteenth is 125 ms, a bar two seconds (16THS plays it in one)."""
        for k,steps in enumerate(STEPS):
            y=self.render([.5]*(4*FS),{PATTERN:float(k),RATE:2.,SHAPE:0.});step=FS/8/(2 if k==3 else 1)
            got=''.join('#' if y[int((i+.85)*step)]>.25 else '.' for i in range(32));self.assertEqual(got,steps*2,k)
            self.assertLess(min(y[int(step*8):int(step*16)]),.001)
    def test_tempo_does_not_drift(self):
        """A quarter note at RATE 1.25 HZ (75 BPM) is 35,280 samples: the 41st pulse is on time to a sample."""
        y=self.render([.5]*(34*FS),{PATTERN:1.,RATE:1.25,SHAPE:0.});n=38400*40
        self.assertLess(max(y[n-200:n-1]),.001);self.assertGreater(y[n+250],.45)
    def test_depth_zero_is_dry(self):
        x=sine(220,FS);self.assertEqual(self.render(x,{DEPTH:0.}),self.floats(x))
        y=self.render([.5]*FS,{DEPTH:50.,SHAPE:0.});self.assertAlmostEqual(min(y),.25,places=3)
    def test_edges_have_no_clicks(self):
        """The gate never jumps: about 2 ms edges at SHAPE 0, 35 ms at 100, in every pattern."""
        for k in range(12):
            for shape,most in ((0.,.023),(100.,.0015)):
                y=self.render([1.]*(2*FS),{PATTERN:float(k),RATE:5.,SHAPE:shape});self.assertLess(max(abs(b-a) for a,b in zip(y,y[1:])),most,(k,shape))
                self.assertTrue(0<=min(y) and max(y)<=1.)
    def test_stereo_sums_to_the_mono_output_and_pulses_swap_sides(self):
        x=sine(330,2*FS);p={WIDTH:100.,SHAPE:0.};m=self.render(x,p);l,r=self.stereo(x,p)
        self.assertLess(max(abs(a+b-2*c) for a,b,c in zip(l,r,m)),1e-6)
        for pulse in range(8):   # EIGHTH at 120 BPM: a pulse every 250 ms
            a=int((pulse*.25+.03)*FS);L,R=rms(l[a:a+3000]),rms(r[a:a+3000])
            self.assertGreater(min(L,R)*-1+max(L,R),.9*max(L,R));self.assertEqual(L>R,pulse%2==0,pulse)
        l,r=self.stereo(x,{WIDTH:0.});self.assertEqual(l,r)
    def test_silence(self):self.assertEqual(max(map(abs,self.render([0.]*FS))),0.)
    def test_block_entry_matches_the_sample_entry(self):self.check_parity({PATTERN:7.,RATE:5.,WIDTH:70.})
if __name__=='__main__':unittest.main()
