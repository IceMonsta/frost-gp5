"""effects/drives2 (YELLOW, MEGA, SAW, BLAST: SD-1, MT-2, HM-2 and FZ-2
inspired): registry, controls and the defining tone behaviour through the
real registry/sample path. Host evidence only; the pedal DSP cost in
engine/load_budget.h is an estimate until measured on the pedal."""
import ctypes as ct,cmath,json,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
SD1,MT2,HM2,FZ2=62,63,64,65
TS,OCD,DISTPLUS,MUFF,CRUSH=9,13,16,56,54
FS=48000
def sine(f,n,a=.05):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def rms(x):return math.sqrt(sum(v*v for v in x)/len(x))
def tone(x,f):
    s=sum(v*cmath.exp(-2j*math.pi*f*i/FS) for i,v in enumerate(x));return 2*abs(s)/len(x)
def guitar(n,a=.3):
    return [a*math.exp(-(i%24000)/9000.)*(math.sin(2*math.pi*110*i/FS)+.5*math.sin(2*math.pi*165*i/FS)+.3*math.sin(2*math.pi*220.5*i/FS))/1.8 for i in range(n)]
class Drives2Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/drives2_tests.dll' if os.name=='nt' else 'build/drives2_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float];c.ne_render.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.lib_bound.restype=ct.c_float;c.lib_name.restype=ct.c_char_p
    def render(self,t,x,params=None):
        self.c.ne_reset(t)
        for i,v in (params or {}).items():self.assertEqual(self.c.ne_set(i,v),1,(t,i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();self.c.ne_render(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) for v in y),t);return y
    def gain_db(self,t,params=None):
        x=guitar(FS);y=self.render(t,x,params);return 20*math.log10(rms(y[FS//2:])/rms(x[FS//2:]))
    def band(self,t,f,params=None):
        """Level of a quiet-ish sine at f (dB), after settling."""
        y=self.render(t,sine(f,8192,.02),params)[4096:];return 20*math.log10(tone(y,f)+1e-12)
    def test_registry_controls_categories_and_picker(self):
        c=self.c
        self.assertEqual([c.lib_name(t) for t in (SD1,MT2,HM2,FZ2)],[b'YELLOW',b'MEGA',b'SAW',b'BLAST'])
        self.assertEqual([c.lib_category(t) for t in (SD1,MT2,HM2,FZ2)],[0,1,1,1])
        self.assertEqual([c.lib_workspace(t) for t in (SD1,MT2,HM2,FZ2)],[0]*4)
        self.assertEqual([c.lib_parameter_count(t) for t in (SD1,MT2,HM2,FZ2)],[4,7,5,6])   # +INSTR (BASS mode)
        self.assertEqual(c.lib_state_bytes(),160)              # SHIMMER sets the size (denser tail, 2026-12-12); nothing else grew
        self.assertEqual([c.lib_bound(MT2,3,i) for i in range(3)],[200.,5000.,1000.])
        for p in (1,2,4):self.assertEqual([c.lib_bound(MT2,p,i) for i in range(3)],[-15.,15.,0.])
        self.assertEqual([c.lib_bound(FZ2,4,i) for i in range(4)],[0.,2.,1.,1.])   # MODE stepped, I by default
        d=json.loads((ROOT/'web/effects-48k.json').read_text())
        self.assertEqual([p['name'] for p in d['effects'][str(MT2)]['params']],['DIST','LOW','MIDDLE','MID FREQ','HIGH','LEVEL','INSTR'])
        self.assertEqual([p['name'] for p in d['effects'][str(FZ2)]['params']],['GAIN','BASS','TREBLE','LEVEL','MODE','INSTR'])
        od,dist=d['picker'][0],d['picker'][1]
        self.assertEqual(od.count(SD1),1);self.assertEqual(od.index(SD1),od.index(OCD)+1)
        self.assertEqual(dist[dist.index(DISTPLUS)+1:dist.index(DISTPLUS)+3],[MT2,HM2])
        self.assertEqual(dist.index(FZ2),dist.index(MUFF)+1);self.assertEqual(dist[-4:],[CRUSH,76,81,94])   # CLIPPER, OCTAVIA and FRACTURE follow BIT CRUSHER
    def test_defaults_stay_near_the_other_drives_and_inside_the_rail(self):
        for t in (SD1,MT2,HM2,FZ2):
            db=self.gain_db(t);self.assertGreater(db,6.,t);self.assertLess(db,24.,t)
        for t,p in ((SD1,{0:100.,2:100.}),(MT2,{0:100.,1:15.,2:15.,4:15.}),(HM2,{0:100.,1:100.,2:100.,3:100.}),(FZ2,{0:100.,3:100.,4:2.})):
            y=self.render(t,guitar(FS,.9),p);self.assertLess(max(abs(v) for v in y),8.0,t)
        self.assertEqual(max(abs(v) for v in self.render(SD1,guitar(FS),{2:0.})),0.)   # LEVEL 0 mutes
    def test_sd1_clips_asymmetrically_and_drive_adds_gain(self):
        h2=lambda t:(lambda y:tone(y,800)/tone(y,400))(self.render(t,sine(400,16384,.1),{0:30.})[8192:])
        self.assertGreater(h2(SD1),.005);self.assertGreater(h2(SD1),10*h2(TS))   # even harmonic: asymmetric diodes (TS: symmetric)
        self.assertGreater(self.band(SD1,1000,{0:100.}),self.band(SD1,1000,{0:0.})+6.)
        self.assertGreater(self.band(SD1,3000,{1:100.}),self.band(SD1,3000,{1:0.})+6.)   # TONE brightens
    def test_mt2_active_eq_and_sweepable_middle(self):
        quiet={0:0.}
        for p,f in ((1,80),(4,8000)):
            up=self.band(MT2,f,{**quiet,p:15.});down=self.band(MT2,f,{**quiet,p:-15.})
            self.assertGreater(up-down,12.,(p,f))
        for fc in (300.,1000.,3000.):
            boost=self.band(MT2,fc,{**quiet,2:15.,3:fc});cut=self.band(MT2,fc,{**quiet,2:-15.,3:fc})
            self.assertGreater(boost-cut,20.,fc)
        # The peak follows MID FREQ: a 3 kHz tone gains more with MID FREQ 3000 than 300.
        self.assertGreater(self.band(MT2,3000,{**quiet,2:15.,3:3000.}),self.band(MT2,3000,{**quiet,2:15.,3:300.})+8.)
        self.assertGreater(self.gain_db(MT2,{0:100.}),self.gain_db(MT2,{0:0.})+6.)
    def test_hm2_color_mix_boosts_low_and_upper_mid_peaks(self):
        quiet={0:0.}
        self.assertGreater(self.band(HM2,100,{**quiet,1:100.})-self.band(HM2,100,{**quiet,1:0.}),15.)
        self.assertGreater(self.band(HM2,1500,{**quiet,2:100.})-self.band(HM2,1500,{**quiet,2:0.}),15.)
        self.assertLess(abs(self.band(HM2,6000,{**quiet,2:100.})-self.band(HM2,6000,{**quiet,2:50.})),6.)   # peaks, not a shelf
    def test_fz2_modes_boost_fuzz_and_scooped_fuzz(self):
        x=sine(220,16384,.1)
        boost=self.render(FZ2,x,{4:0.,0:30.})[8192:];fuzz=self.render(FZ2,x,{4:1.})[8192:]
        thd=lambda y:math.sqrt(sum(tone(y,220*k)**2 for k in range(2,6)))/tone(y,220)
        self.assertLess(thd(boost),.1);self.assertGreater(thd(fuzz),.3)
        quiet={0:0.}
        self.assertLess(self.band(FZ2,700,{**quiet,4:2.})-self.band(FZ2,3000,{**quiet,4:2.}),
                        self.band(FZ2,700,{**quiet,4:1.})-self.band(FZ2,3000,{**quiet,4:1.})-4.)   # II scoops the mids
        self.assertGreater(self.band(FZ2,80,{4:0.,1:100.}),self.band(FZ2,80,{4:0.,1:0.})+12.)
        self.assertGreater(self.band(FZ2,6000,{4:0.,2:100.}),self.band(FZ2,6000,{4:0.,2:0.})+12.)
    def test_instances_are_independent_and_reset_is_clean(self):
        x=guitar(8192);a=self.render(HM2,x,{1:100.});self.render(MT2,x,{0:100.});b=self.render(HM2,x,{1:100.})
        self.assertEqual(a,b)
        for t in (SD1,MT2,HM2,FZ2):self.assertEqual(max(abs(v) for v in self.render(t,[0.]*2048)),0.,t)
if __name__=='__main__':unittest.main()
