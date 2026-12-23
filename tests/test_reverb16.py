"""Host results only: compact history precision, reset, stability and dispatch."""
import ctypes as ct
import json
import math
import os
from pathlib import Path
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build

class Reverb16Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lib=ct.CDLL(str(build(ROOT/('build/reverb16'+('.dll' if os.name=='nt' else '.so')),ROOT/'tests/reverb16_host.c')))
        cls.lib.rv16_render.argtypes=[ct.c_uint]*3+[ct.POINTER(ct.c_float)]*2+[ct.c_uint]+[ct.c_float]*3
        cls.lib.rv16_chain.argtypes=[ct.c_uint]+[ct.POINTER(ct.c_float)]*2+[ct.c_uint]
        cls.lib.rv16_store.argtypes=[ct.c_float,ct.c_float]
        cls.lib.rv16_load.argtypes=[ct.c_int,ct.c_float];cls.lib.rv16_load.restype=ct.c_float
    def render(self,compact,kind,mode,x,p):
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        self.assertEqual(self.lib.rv16_render(compact,kind,mode,a,b,len(x),*p),0)
        return list(b)
    def test_storage_halves_samples_without_changing_float_state(self):
        self.assertEqual(self.lib.rv16_bytes(0)-self.lib.rv16_bytes(1),5234*2-48-480)
        self.assertEqual(self.lib.rv16_bytes(1),11292)
    def test_codec_saturates_before_conversion_and_truncates_toward_zero(self):
        c=self.lib
        for v,want in [(float('nan'),0),(float('inf'),32767),(-float('inf'),-32768),(16.,32767),(-16.,-32768),(.25,512),(-.25,-512)]:
            self.assertEqual(c.rv16_store(v,2048),want)
        for v in [-.003,-.0002,0,.0002,.003]:
            got=c.rv16_load(c.rv16_store(v,2048),1/2048)
            self.assertLessEqual(abs(got),abs(v)+1e-10);self.assertLess(abs(got-v),1/2048)
    def test_plain_block_matches_sample_warmup_and_wraps(self):
        self.assertEqual(self.lib.rv16_block_sample(0,0,20000),-1)
    def test_fast_quantizer_matches_original_at_every_integer_boundary(self):
        self.assertEqual(self.lib.rv16_quantizer_sweep(),0)
    def test_fast_quantizer_matches_original_for_arbitrary_float_bit_patterns(self):
        self.assertEqual(self.lib.rv16_quantizer_random(2000000),0)
    def test_integer_rail_test_matches_original_float_clamp(self):
        self.assertEqual(self.lib.rv16_limit_random(2000000),0)
    def test_all_rv6_modes_block_match_reference_and_wraps(self):
        for mode in range(4):
            with self.subTest(mode=mode):self.assertEqual(self.lib.rv16_block_sample(1,mode,20000),-1)
    def test_poisoned_reset_is_silent_for_every_network(self):
        for kind,mode,p in [(0,0,(.95,.5,1)),(0,1,(.95,.5,1)),*[(1,m,(100,50,100)) for m in range(4)],(2,0,(100,100,50))]:
            with self.subTest(kind=kind,mode=mode):self.assertEqual(self.render(1,kind,mode,[0.]*14000,p),[0.]*14000)
    def test_error_and_tail_energy_against_float_network(self):
        # Full-rate float implementation independently checks storage error.
        x=[.35*math.exp(-i/18000)*sum(math.sin(i*.0157*j)/j for j in range(1,6)) if i<48000 else 0. for i in range(144000)]
        rows=[]
        for kind,mode,p in [(0,1,(.9,.5,1)),*[(1,m,(100,50,85)) for m in range(4)],(2,0,(50,100,50))]:
            a=self.render(0,kind,mode,x,p);b=self.render(1,kind,mode,x,p)
            if kind==2 or kind==1 and mode<4:
                # ROOM..MOD (2026-12-01) and SPRING (2026-12-12) run their wet network at half rate: no sample
                # match with the full-rate float network; the test_half_rate_* tests check them.
                self.assertTrue(all(math.isfinite(v) and abs(v)<=16 for v in b));continue
            err=math.sqrt(sum((v-w)**2 for v,w in zip(a,b))/len(a))
            peak=max(abs(v-w) for v,w in zip(a,b))
            tail_a=sum(v*v for v in a[48000:]);tail_b=sum(v*v for v in b[48000:])
            rows.append(dict(kind=kind,mode=mode,rms_error_dbfs=20*math.log10(max(err,1e-30)),peak_error=peak,tail_energy_ratio=tail_b/max(tail_a,1e-30)))
            self.assertTrue(all(math.isfinite(v) and abs(v)<=16 for v in b))
            self.assertLess(20*math.log10(max(err,1e-30)),-68)
            self.assertLess(peak,.002)
            # The bass-filtered generic tail has lower energy at the same
            # fixed storage LSB; allow 4% loss there, retaining the absolute
            # noise/peak limits above and 3% for the model networks.
            self.assertGreater(tail_b/max(tail_a,1e-30),.96 if kind==0 else .97)
            self.assertLess(tail_b/max(tail_a,1e-30),1.03)
        (ROOT/'build/reverb31j').mkdir(exist_ok=True)
        (ROOT/'build/reverb31j/quality.json').write_text(json.dumps(dict(kind='host numerical comparison, not listening or pedal measurement',scenarios=rows),indent=2)+'\n')
    def test_spring_block_is_bitwise_the_per_sample_reference(self):
        for seed in (1,2,3):
            with self.subTest(seed=seed):self.assertEqual(self.lib.rv16_spring_block_matches(150000,seed),-1)
    def test_high_input_stays_bounded_for_every_network(self):
        x=[16. if i%2 else -16. for i in range(20000)]
        for kind,mode,p in [(0,0,(.95,0,1)),(0,1,(.95,0,1)),*[(1,m,(100,100,100)) for m in range(4)],(2,0,(100,100,100))]:
            with self.subTest(kind=kind,mode=mode):self.assertTrue(all(math.isfinite(v) and abs(v)<=16 for v in self.render(1,kind,mode,x,p)))
    def test_tail_codec_is_ieee_half_round_to_nearest_even(self):
        """The host C model must equal the DSP's VCVTB: IEEE binary16, ties to
        even, subnormals kept (Python struct 'e' is the reference)."""
        import random,struct
        c=self.lib;c.rv16_half.argtypes=[ct.c_float];c.rv16_half_value.restype=ct.c_float
        rng=random.Random(1611);values=[0.,-0.,6.1035156e-05,5.9604645e-08,2.9802322e-08,65504.,-65504.]
        for e in range(-27,16):
            for _ in range(300):values.append(rng.choice((1,-1))*rng.uniform(1,2)*2.**e)
        for h in range(0,0x7c00,7):                     # exact ties between neighbouring halves
            a=struct.unpack('<e',struct.pack('<H',h))[0];b=struct.unpack('<e',struct.pack('<H',h+1))[0];values.append((a+b)/2)
        for v in values:
            v=struct.unpack('<f',struct.pack('<f',v))[0]
            want=struct.unpack('<H',struct.pack('<e',v))[0]
            self.assertEqual(c.rv16_half(v),want,v)
            self.assertEqual(struct.pack('<f',c.rv16_half_value(want)),struct.pack('<f',struct.unpack('<e',struct.pack('<H',want))[0]),hex(want))
    def test_fading_tail_keeps_its_resolution_down_to_minus_100_dbfs(self):
        """beta.11 (tester report: comb-filter / noise-gate sound as reverbs
        fade). The 16-bit tail must track the float network as it decays, not
        grain up and cut to zero near -66 dBFS as linear Q11/Q12 storage did."""
        n=48000*6;x=[0.]*n
        for f in (82.41,123.47,164.81,207.65):
            for i in range(72000):x[i]+=.06*math.exp(-2.5*i/48000)*sum(math.sin(2*math.pi*f*h*i/48000)/h for h in range(1,6))
        for kind,mode,p in [(0,1,(.9,.5,1)),(1,0,(100,50,70)),(1,1,(100,50,70)),(1,2,(100,50,70)),(1,3,(100,50,70)),(2,0,(100,50,70))]:
            with self.subTest(kind=kind,mode=mode):
                a=self.render(0,kind,mode,x,p);b=self.render(1,kind,mode,x,p)
                a=[v-d for v,d in zip(a,x)];b=[v-d for v,d in zip(b,x)]
                checked=0;first=None
                for s in range(72000,n,12000):
                    sig=sum(v*v for v in a[s:s+12000])/12000
                    if not 1e-10<sig<1e-4:continue          # -100..-40 dBFS windows
                    if kind==2 or kind==1 and mode<4:
                        # half-rate modes: the tail level tracks the float network down to -100 dBFS, from its level in the first window
                        # (this low chord sits on different comb peaks when the lines change length: up to 7.5 dB, but
                        # steady; a graining or cut-off tail moves away by far more)
                        got=sum(v*v for v in b[s:s+12000])/12000
                        level=10*math.log10(max(got,1e-30)/sig);first=level if first is None else first
                        self.assertLess(abs(first),9);self.assertLess(abs(level-first),3,(s/48000,10*math.log10(sig)))
                        checked+=1;continue
                    err=sum((v-w)**2 for v,w in zip(a[s:s+12000],b[s:s+12000]))/12000
                    self.assertGreater(10*math.log10(sig/max(err,1e-30)),55,(s/48000,10*math.log10(sig)))
                    checked+=1
                self.assertGreaterEqual(checked,2)
    def test_half_rate_modes_track_the_full_rate_tail(self):
        """2026-12-01, nine slots: ROOM, HALL, PLATE and MOD run their wet network at 22,050 Hz.
        After a guitar-band noise burst their tail stays within about 2.5 dB of the full-rate
        float network for 2.5 s at every TONE (same decay time), and interpolation images above
        11 kHz stay at the full-rate level (PLATE a little brighter: 5-11 kHz content ~50 dB
        under its tail)."""
        import cmath,random
        r=random.Random(5);n=48000*3;x=[0.]*n;l1=l2=0.
        for i in range(24000):v=r.uniform(-1,1);l1+=.35*(v-l1);l2+=.35*(l1-l2);x[i]=.3*l2
        def fft(a):
            if len(a)==1:return a
            e=fft(a[0::2]);o=fft(a[1::2]);h=len(a)//2;t=[cmath.exp(-2j*math.pi*k/len(a))*o[k] for k in range(h)]
            return [e[k]+t[k] for k in range(h)]+[e[k]-t[k] for k in range(h)]
        def above(y,hz):
            N=len(y);Y=fft([y[i]*(.5-.5*math.cos(2*math.pi*i/N)) for i in range(N)]);P=[abs(v)**2 for v in Y[:N//2]]
            return 10*math.log10(sum(P[int(hz*N/48000):])/sum(P[1:]))
        for mode in range(4):
            for tone in (20,50,100):
                with self.subTest(mode=mode,tone=tone):
                    a=[v-d for v,d in zip(self.render(0,1,mode,x,(100,tone,70)),x)]
                    b=[v-d for v,d in zip(self.render(1,1,mode,x,(100,tone,70)),x)]
                    for s in range(24000,n-12000,12000):
                        ea=sum(v*v for v in a[s:s+12000]);eb=sum(v*v for v in b[s:s+12000])
                        if ea<1e-9:continue
                        self.assertLess(abs(10*math.log10(eb/ea)),2.5,(s/48000))
                    if tone==50:self.assertLess(above(b[24000:24000+4096],12000),above(a[24000:24000+4096],12000)+(10 if mode==2 else 3))
    def test_half_rate_spring_keeps_the_drip_the_decay_and_the_knobs(self):
        """2026-12-12: the SPRING tank at 22,050 Hz against the full-rate float tank: the same tail level for
        2.5 s at every DWELL and TONE, and the same chirp as the original 44.1 kHz tank: in the first echo of
        a click, each band arrives at the same time (the dispersion that makes the drip)."""
        import cmath,random
        r=random.Random(5);n=48000*3;x=[0.]*n;l1=l2=0.
        for i in range(24000):v=r.uniform(-1,1);l1+=.35*(v-l1);l2+=.35*(l1-l2);x[i]=.3*l2
        for p in ((20,100,50),(60,100,0),(60,100,100),(100,100,50)):
            a=[v-d for v,d in zip(self.render(0,2,0,x,p),x)];b=[v-d for v,d in zip(self.render(1,2,0,x,p),x)]
            for s in range(12000,n-12000,12000):
                ea=sum(v*v for v in a[s:s+12000]);eb=sum(v*v for v in b[s:s+12000])
                if ea<1e-9:continue
                with self.subTest(p=p,t=s/48000):self.assertLess(abs(10*math.log10(eb/ea)),2.)
        click=[0.]*8000;click[100]=.2
        def arrival(y,hz):   # energy centroid of the band in the first echo, samples
            z=0j;w=cmath.exp(2j*math.pi*hz/48000);e=t=0.
            for i,v in enumerate(y[100:3200]):z=z*w*.985+v;g=abs(z)**2;e+=g;t+=g*i
            return t/e
        b=[v-d for v,d in zip(self.render(1,2,0,click,(40,100,100)),click)]
        for hz,ms in ((300,39.49),(800,39.39),(1500,39.39),(2200,39.47),(3000,40.05),(3800,41.95)):   # measured on the float tank at 44.1 kHz
            with self.subTest(hz=hz):self.assertLess(abs(arrival(b,hz)/48-ms),.1)   # ms; the chirp spans ~6 ms
        y=self.render(1,2,0,[.5]*144000,(100,100,100));self.assertLess(max(abs(v-.5) for v in y[-24000:]),1e-5)   # DC
    def test_std_quality_tracks_hq_tail_and_stays_clean(self):
        # STD (mode 0 for kind 0) runs the FDN at half rate: after a noise
        # burst its tail level tracks the full-rate HQ float network within
        # 4.5 dB (same decay time; at 48 kHz HQ keeps its line lengths and STD has longer ones) in both backends, chunking-independent
        # (sample form delegates to the half block form), and a settled DC
        # excites no wet signal. Interpolation images above 11 kHz stay at
        # the HQ level, like the rv6 half modes.
        import cmath,random
        r=random.Random(5);n=48000*3;x=[0.]*n;l1=l2=0.
        for i in range(24000):
            v=r.uniform(-1,1);l1+=.35*(v-l1);l2+=.35*(l1-l2);x[i]=.3*l2
        def fft(a):
            if len(a)==1:return a
            e=fft(a[0::2]);o=fft(a[1::2]);h=len(a)//2
            t=[cmath.exp(-2j*math.pi*k/len(a))*o[k] for k in range(h)]
            return [e[k]+t[k] for k in range(h)]+[e[k]-t[k] for k in range(h)]
        def above(y,hz):
            N=len(y);Y=fft([y[i]*(.5-.5*math.cos(2*math.pi*i/N)) for i in range(N)]);P=[abs(v)**2 for v in Y[:N//2]]
            return 10*math.log10(sum(P[int(hz*N/48000):])/sum(P[1:]))
        for compact in (0,1):
            for damp in (0.,.5,1.):
                with self.subTest(compact=compact,damp=damp):
                    a=[v-d for v,d in zip(self.render(compact,0,1,x,(.9,damp,1.)),x)]
                    b=[v-d for v,d in zip(self.render(compact,0,0,x,(.9,damp,1.)),x)]
                    for s in range(24000,n-12000,12000):
                        ea=sum(v*v for v in a[s:s+12000]);eb=sum(v*v for v in b[s:s+12000])
                        if ea<1e-9:continue
                        self.assertLess(abs(10*math.log10(eb/ea)),4.5,(s/48000))
                    if damp==.5:self.assertLess(above(b[24000:24000+4096],12000),above(a[24000:24000+4096],12000)+3)
        for compact in (0,1):
            y=self.render(compact,0,0,[.25]*144000,(.9,.5,1.))
            self.assertLess(max(map(abs,y[-48000:])),2e-6)
    def test_quiet_tail_does_not_leave_persistent_quantizer_noise(self):
        x=[1.]+[0.]*440999
        for kind,mode,p in [(0,0,(.95,.5,1)),(1,1,(100,50,100)),(2,0,(50,100,50))]:
            with self.subTest(kind=kind,mode=mode):
                y=self.render(1,kind,mode,x,p)
                self.assertLess(max(abs(v) for v in y[-48000:]),1e-7)
    def test_active_chain_dispatch_uses_compact_workspace(self):
        for t in (8,19,20):
            a=(ct.c_float*5000)(*[.1*math.sin(i*.1) for i in range(5000)]);b=(ct.c_float*5000)()
            self.assertEqual(self.lib.rv16_chain(t,a,b,5000),1)
            self.assertTrue(all(math.isfinite(v) for v in b))

    def test_zero_wet_preserves_dry_for_every_mode_and_backend(self):
        x=[.3*math.sin(i*.13)+.2*math.sin(i*.017) for i in range(6000)]
        expected=[ct.c_float(v).value for v in x]
        for compact in (0,1):
            for kind,mode,p in [(0,0,(.9,.8,0)),*[(1,m,(0,50,90)) for m in range(4)],(2,0,(80,0,50))]:
                with self.subTest(compact=compact,kind=kind,mode=mode):
                    self.assertEqual(self.render(compact,kind,mode,x,p),expected)

    def test_wet_excitation_rejects_sustained_dc(self):
        # Bass protection must act before the tanks, rather than just hiding
        # their buildup with an output filter. A settled DC input excites no
        # wet signal apart from float roundoff; check the complete generic comb network in both backends and both qualities.
        for compact in (0,1):
            for mode in (0,1):
                y=self.render(compact,0,mode,[.25]*144000,(.9,.5,1))
                self.assertLess(max(map(abs,y[-48000:])),2e-6)

if __name__=='__main__':unittest.main()
