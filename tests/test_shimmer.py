"""effects/shimmer (SHIMMER): a shimmer reverb on the delay ring at half rate like TAPE, through
the real registry and the settled block entry. Host evidence only; its pedal DSP cost in
engine/load_budget.h is TAPE's until measured on the pedal (tools/shimmer_arm_bench.py compares
the two in the ARM emulator)."""
import ctypes as ct,cmath,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
SHIMMER=68;TAPE=42;RV6=19
FS=48000
CLEAR=16*64            # the ring is cleared over the first 16 blocks (no wet meanwhile)
def tone(x,f):
    s=sum(v*cmath.exp(-2j*math.pi*f*i/FS) for i,v in enumerate(x));return 2*abs(s)/len(x)
def band(x,f):           # energy around f (+/- 6%), robust to the grains' spreading
    return sum(tone(x,f*r) for r in (.94,.97,1.,1.03,1.06))
HANN=[.5-.5*math.cos(2*math.pi*i/4096) for i in range(4096)]
def late_bands(y,f0=330):  # 330, 660 and 1320 Hz over four Hann windows (4,096 samples) from 1.0 s:
    out=[0.,0.,0.]         # one window alone swings by several dB in a dense tail, and without
    for k in range(4):     # the taper the plain 330 Hz tail leaks into the octave's bands
        seg=[v*w for v,w in zip(y[int(1.0*FS)+k*4096:int(1.0*FS)+(k+1)*4096],HANN)]
        for j,m in enumerate((1,2,4)):out[j]+=band(seg,m*f0)
    return tuple(out)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
class ShimmerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/shimmer_tests.dll' if os.name=='nt' else 'build/shimmer_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_shimmer_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.ne_render_stereo.argtypes=[ct.POINTER(ct.c_float)]*3+[ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_reset(SHIMMER)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_shimmer_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(SHIMMER),b'SHIMMER');self.assertEqual(c.lib_parameter_count(SHIMMER),8)
        self.assertEqual([c.lib_parameter_name(SHIMMER,p) for p in range(8)],[b'DECAY',b'SHIMMER',b'MIX',b'TONE',b'SIZE',b'TAIL',b'QUALITY',b'CLOUD'])
        self.assertEqual([c.lib_bound(SHIMMER,p,2) for p in range(8)],[60.,50.,35.,50.,80.,0.,0.,0.])   # QUALITY starts at STD, CLOUD off
        self.assertEqual(c.lib_bound(SHIMMER,6,1),1.);self.assertEqual(c.lib_bound(SHIMMER,7,1),1.)
        self.assertEqual(c.lib_workspace(SHIMMER),c.lib_workspace(TAPE))      # the delay ring, one delay per chain
        self.assertEqual(c.lib_category(SHIMMER),c.lib_category(RV6))         # REVERB
    def test_dry_while_the_ring_clears_then_reverb(self):
        x=[.3*math.sin(2*math.pi*220*i/FS) for i in range(FS)]
        y=self.render(x,{2:100.})
        for i in range(CLEAR):self.assertAlmostEqual(y[i],0.,places=6)            # MIX 100 is all wet
        self.assertGreater(rms(y[FS//2:]),.02)   # the reverb is there afterwards
    def test_tail_climbs_an_octave(self):
        """A 330 Hz burst into the reverb: with SHIMMER 0 the tail stays at 330 Hz; with SHIMMER
        100 the octaves (660, 1320 Hz) grow over it, the plain tail still underneath."""
        n=int(.3*FS);x=[0.]*CLEAR+[.3*math.sin(2*math.pi*330*i/FS) for i in range(n)]+[0.]*int(2.5*FS)
        def late(sh):
            y=self.render(x,{0:85.,1:sh,2:100.,3:100.,4:80.})
            return late_bands(y)
        a0,b0,c0=late(0.);a1,b1,c1=late(100.)
        self.assertGreater(a0,4*max(b0,c0))
        self.assertGreater(b1+c1,10*(b0+c0))
        self.assertGreater(b1+c1,.3*a1)
    def test_decay_sets_the_tail_length(self):
        x=[0.]*CLEAR+[.3*math.sin(2*math.pi*196*i/FS) for i in range(int(.2*FS))]+[0.]*int(3*FS)
        short=self.render(x,{0:10.,1:0.,2:100.});long=self.render(x,{0:90.,1:0.,2:100.})
        seg=slice(int(1.5*FS),int(2*FS))
        self.assertGreater(rms(long[seg]),10*rms(short[seg]))
    def test_block_entry_matches_the_sample_entry(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(30000)]
        p={0:80.,1:60.,3:30.,4:50.}
        a,b=self.render(x,p,True),self.render(x,p,False)   # same arithmetic; the host compiler may fuse differently
        self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-4)
    def test_extremes_stay_bounded_and_die_away(self):
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*int(14*FS)
        for decay,sh in ((60.,100.),(100.,100.),(100.,0.)):
            y=self.render(x,{0:decay,1:sh,2:100.,3:100.,4:100.})
            self.assertLess(max(abs(v) for v in y),5.0)   # full-scale square, octave at full on top of the tank
            self.assertLess(rms(y[-FS:]),.25*rms(y[20000:20000+FS]),(decay,sh))
        y=self.render(x,{0:60.,1:100.,2:100.,3:100.,4:100.})
        self.assertLess(rms(y[-FS:]),1e-3)
    def test_hq_climbs_stays_bounded_and_dies_away(self):
        """QUALITY HQ: the same octave climb, bounded at the extremes, and silent at the end."""
        n=int(.3*FS);x=[0.]*CLEAR+[.3*math.sin(2*math.pi*330*i/FS) for i in range(n)]+[0.]*int(2.5*FS)
        def late(sh):
            y=self.render(x,{0:85.,1:sh,2:100.,3:100.,4:80.,6:1.})
            return late_bands(y)
        a0,b0,c0=late(0.);a1,b1,c1=late(100.)
        self.assertGreater(a0,4*max(b0,c0))
        self.assertGreater(b1+c1,10*(b0+c0))
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*int(14*FS)
        for decay in (60.,100.):
            y=self.render(x,{0:decay,1:100.,2:100.,3:100.,4:100.,6:1.})
            self.assertLess(max(abs(v) for v in y),5.0)
            self.assertLess(rms(y[-FS:]),.25*rms(y[20000:20000+FS]),decay)
    def test_hq_differs_and_block_matches_sample(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(30000)]
        p={0:80.,1:60.,3:30.,4:50.}
        std=self.render(x,p,True);hq=self.render(x,{**p,6:1.},True);hs=self.render(x,{**p,6:1.},False)
        self.assertLess(max(abs(u-v) for u,v in zip(hq,hs)),1e-4)
        self.assertGreater(rms([u-v for u,v in zip(std[CLEAR:],hq[CLEAR:])]),.02*rms(std[CLEAR:]))
    def test_quality_change_clears_the_ring(self):
        """Switching QUALITY mid-tail: about 23 ms with no wet (the ring is cleared again), then
        the reverb comes back."""
        c=self.c;c.ne_reset(SHIMMER)
        for i,v in {0:80.,2:100.}.items():c.ne_set(i,v)
        x=[.3*math.sin(2*math.pi*220*i/FS) for i in range(FS)]
        a=(ct.c_float*FS)(*x);b=(ct.c_float*FS)()
        c.ne_render_shimmer_block(a,b,FS//2)
        self.assertGreater(rms(list(b)[FS//4:FS//2]),.02)
        c.ne_set(6,1.)
        a2=(ct.c_float*(FS//2))(*x[FS//2:]);b2=(ct.c_float*(FS//2))()
        c.ne_render_shimmer_block(a2,b2,FS//2);y=list(b2)
        for i in range(CLEAR):self.assertAlmostEqual(y[i],0.,places=6)
        self.assertGreater(rms(y[FS//4:]),.02)
    def test_hq_stereo_sums_to_the_mono_output(self):
        c=self.c;x=[0.]*CLEAR+[.3*math.sin(2*math.pi*196*i/FS) for i in range(int(.3*FS))]+[0.]*FS
        p={0:80.,1:70.,2:60.,3:60.,4:80.,6:1.}
        mono=self.render(x,p,False)
        c.ne_stereo(1,1);c.ne_reset(SHIMMER)
        for i,v in p.items():c.ne_set(i,v)
        a=(ct.c_float*len(x))(*x);l=(ct.c_float*len(x))();r=(ct.c_float*len(x))()
        c.ne_render_stereo(a,l,r,len(x));L,R=list(l),list(r)
        self.assertLess(max(abs(u+v-2*m) for u,v,m in zip(L,R,mono)),1e-5)
        tail=slice(int(.6*FS),int(1.2*FS))
        self.assertGreater(rms([u-v for u,v in zip(L[tail],R[tail])]),.3*rms([u+v for u,v in zip(L[tail],R[tail])]))
    def tearDown(self):self.c.ne_stereo(0,1)
    def test_stereo_is_wide_and_sums_to_the_mono_output(self):
        """OUTPUT MODE STEREO: left and right differ (the two tank branches) but their sum is
        twice the mono output, sample for sample, so a mono amp loses nothing."""
        c=self.c;x=[0.]*CLEAR+[.3*math.sin(2*math.pi*196*i/FS) for i in range(int(.3*FS))]+[0.]*FS
        p={0:80.,1:70.,2:60.,3:60.,4:80.}
        mono=self.render(x,p,False)
        c.ne_stereo(1,1);c.ne_reset(SHIMMER)
        for i,v in p.items():c.ne_set(i,v)
        a=(ct.c_float*len(x))(*x);l=(ct.c_float*len(x))();r=(ct.c_float*len(x))()
        c.ne_render_stereo(a,l,r,len(x));L,R=list(l),list(r)
        self.assertLess(max(abs(u+v-2*m) for u,v,m in zip(L,R,mono)),1e-5)
        tail=slice(int(.6*FS),int(1.2*FS))
        side=rms([u-v for u,v in zip(L[tail],R[tail])]);mid=rms([u+v for u,v in zip(L[tail],R[tail])])
        self.assertGreater(side,.3*mid)                       # wide, not a mono copy
        self.assertEqual(L[:CLEAR],R[:CLEAR])                  # nothing on the side while the ring clears
    def test_dry_at_mix_zero(self):
        x=[.2*math.sin(2*math.pi*440*i/FS) for i in range(8192)]
        f32=[struct.unpack('f',struct.pack('f',v))[0] for v in x]
        self.assertEqual(self.render(x,{2:0.}),f32)
    # CLOUD (parameter 7): the octave off, the tank's movement deeper and its output diffused again.
    # Off by default: a preset saved before it had no parameter 7 (0, OFF) and sounds as before
    # (checked bit for bit against the previous build when CLOUD was added).
    def test_cloud_has_no_octave(self):
        """SHIMMER 100 with CLOUD on: the tail stays at 330 Hz like SHIMMER 0 (no octaves)."""
        n=int(.3*FS);x=[0.]*CLEAR+[.3*math.sin(2*math.pi*330*i/FS) for i in range(n)]+[0.]*int(2.5*FS)
        for q in (0.,1.):
            a,b,cc=late_bands(self.render(x,{0:85.,1:100.,2:100.,3:100.,4:80.,6:q,7:1.}))
            a1,b1,c1=late_bands(self.render(x,{0:85.,1:100.,2:100.,3:100.,4:80.,6:q}))
            self.assertGreater(a,4*max(b,cc),q)
            self.assertGreater(b1+c1,5*(b+cc),q)   # the same knobs without CLOUD: the octaves are there
    def test_cloud_is_its_own_sound(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(30000)]
        p={0:80.,1:0.,2:100.,3:30.,4:50.}
        plain=self.render(x,p);cloud=self.render(x,{**p,7:1.})
        self.assertGreater(rms([u-v for u,v in zip(plain[CLEAR:],cloud[CLEAR:])]),.1*rms(plain[CLEAR:]))
        self.assertGreater(rms(cloud[FS//2:]),.3*rms(plain[FS//2:]))   # about as loud: allpasses only
        self.assertLess(rms(cloud[FS//2:]),3*rms(plain[FS//2:]))
        deep=self.render(x,{**p,1:100.,7:1.})   # SHIMMER sets how far the cloud drifts
        self.assertGreater(rms([u-v for u,v in zip(deep[CLEAR:],cloud[CLEAR:])]),.05*rms(cloud[CLEAR:]))
    def test_cloud_block_matches_sample(self):
        x=[.4*math.sin(2*math.pi*196*i/FS)*(1 if (i//9000)%2==0 else 0) for i in range(30000)]
        for p in ({0:80.,1:60.,3:30.,4:50.,7:1.},{0:80.,1:60.,3:30.,4:50.,6:1.,7:1.}):
            a,b=self.render(x,p,True),self.render(x,p,False)
            self.assertLess(max(abs(u-v) for u,v in zip(a,b)),1e-4)
    def test_cloud_extremes_stay_bounded_and_die_away(self):
        x=[.9 if (i//60)%2 else -.9 for i in range(20000)]+[0.]*int(14*FS)
        for decay,sh in ((60.,0.),(100.,100.),(100.,0.)):
            y=self.render(x,{0:decay,1:sh,2:100.,3:100.,4:100.,7:1.})
            self.assertLess(max(abs(v) for v in y),5.0)
            self.assertLess(rms(y[-FS:]),.25*rms(y[20000:20000+FS]),(decay,sh))
        y=self.render(x,{0:60.,1:100.,2:100.,3:100.,4:100.,7:1.})
        self.assertLess(rms(y[-FS:]),1e-3)
    def test_cloud_change_clears_the_ring(self):
        c=self.c;c.ne_reset(SHIMMER)
        for i,v in {0:80.,2:100.}.items():c.ne_set(i,v)
        x=[.3*math.sin(2*math.pi*220*i/FS) for i in range(FS)]
        a=(ct.c_float*FS)(*x);b=(ct.c_float*FS)()
        c.ne_render_shimmer_block(a,b,FS//2)
        c.ne_set(7,1.)
        a2=(ct.c_float*(FS//2))(*x[FS//2:]);b2=(ct.c_float*(FS//2))()
        c.ne_render_shimmer_block(a2,b2,FS//2);y=list(b2)
        for i in range(CLEAR):self.assertAlmostEqual(y[i],0.,places=6)
        self.assertGreater(rms(y[FS//4:]),.02)
    def test_cloud_stereo_is_wide_and_sums_to_the_mono_output(self):
        c=self.c;x=[0.]*CLEAR+[.3*math.sin(2*math.pi*196*i/FS) for i in range(int(.3*FS))]+[0.]*FS
        p={0:80.,1:70.,2:60.,3:60.,4:80.,7:1.}
        mono=self.render(x,p,False)
        c.ne_stereo(1,1);c.ne_reset(SHIMMER)
        for i,v in p.items():c.ne_set(i,v)
        a=(ct.c_float*len(x))(*x);l=(ct.c_float*len(x))();r=(ct.c_float*len(x))()
        c.ne_render_stereo(a,l,r,len(x));L,R=list(l),list(r)
        self.assertLess(max(abs(u+v-2*m) for u,v,m in zip(L,R,mono)),1e-5)
        tail=slice(int(.6*FS),int(1.2*FS))
        self.assertGreater(rms([u-v for u,v in zip(L[tail],R[tail])]),.3*rms([u+v for u,v in zip(L[tail],R[tail])]))
if __name__=='__main__':unittest.main()
