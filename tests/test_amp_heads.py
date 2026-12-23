"""Algorithmic amp-head behavior and integration; no hardware/model-match claims."""
import ctypes as ct
import json
import math
import os
import random
import unittest
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import frost_layout as L
import test_new_effects as ne
from test_effect_library import tone_amp, brightness

HEADS = range(45, 52)

class AmpHeadTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.h = ne.NewEffectsTests()
        cls.c = cls.h.c = ct.CDLL(str(ne.build(ne.ROOT/('build/amp_heads_tests.dll' if os.name == 'nt'
                                                     else 'build/amp_heads_tests.so'),
                                            ne.ROOT/'tests/new_effects_host.c')))
        c = cls.c
        c.ne_set.argtypes = [ct.c_uint, ct.c_float]
        c.ne_render.argtypes = [ct.POINTER(ct.c_float), ct.POINTER(ct.c_float), ct.c_uint]
        c.lib_set.argtypes = [ct.c_uint, ct.c_uint, ct.c_uint, ct.c_float]
        c.lib_bound.restype = c.lib_target.restype = ct.c_float

    def render(self, t, x, p=None):
        return self.h.render(t, x, p)

    def test_seven_amp_entries_have_no_workspace_and_keep_old_ids(self):
        c = self.c
        self.assertEqual(c.lib_effect_count(), 117)
        self.assertEqual(c.lib_state_bytes(), 160)   # SHIMMER sets the shared state size (denser tail, 2026-12-12)
        d = json.loads((ne.ROOT/'web/effects-48k.json').read_text())
        self.assertEqual(d['picker'][7], list(HEADS)+[61,85,33])   # beta.14: SL-100 after the seven heads, then BASSAMP, then NAM
        self.assertEqual(d['effects']['33']['short'], 'NAM')
        for t in HEADS:
            self.assertEqual((c.lib_parameter_count(t), c.lib_workspace(t), c.lib_category(t)), (7, 0, 7))
            self.assertEqual([p['name'] for p in d['effects'][str(t)]['params'][:4]],
                             ['GAIN', 'BASS', 'MID', 'TREBLE'])
        self.assertEqual(d['effects']['47']['params'][4]['name'], 'CUT')

    def test_voices_are_different_after_loudness_normalization(self):
        x = [sum(.15*math.sin(2*math.pi*f*i/ne.FS)/k for k,f in enumerate((110,220,440,880,1760),1))
             * math.exp(-i/15000) for i in range(8192)]
        ys = [self.render(t, x) for t in HEADS]
        normalized=[]
        for y in ys:
            level=ne.rms(y);normalized.append([v/level for v in y])
        for i,a in enumerate(normalized):
            for b in normalized[i+1:]:
                self.assertGreater(ne.rms([p-q for p,q in zip(a,b)]), .025)

    def test_gain_creates_harmonics_and_jc_is_clean_at_default(self):
        x = ne.sine(220, n=24000, a=.2)
        def distortion(y):
            y=y[12000:]
            return sum(tone_amp(y, f) for f in (440,660,880,1100))/max(tone_amp(y,220),1e-9)
        for t in HEADS:
            lo = distortion(self.render(t,x,{0:0}))
            hi = distortion(self.render(t,x,{0:100}))
            self.assertGreater(hi, lo+.002, (t,lo,hi))
        self.assertLess(distortion(self.render(48,x)), .02)
        self.assertGreater(distortion(self.render(51,x)), .15)

    def test_bass_mid_treble_controls_shape_their_bands(self):
        for t in HEADS:
            for p,f in ((1,100),(2,700),(3,5000)):
                # Quiet input isolates tone behavior from saturation.
                lo = self.h.gain(t,f,{0:0,p:0})
                hi = self.h.gain(t,f,{0:0,p:100})
                self.assertGreater(hi, lo*1.4,(t,p,lo,hi))

    def test_ac30_cut_darkens_and_other_presence_controls_brighten(self):
        x=[a+b for a,b in zip(ne.sine(300,n=8192),ne.sine(5000,n=8192))]
        for t in HEADS:
            low=brightness(self.render(t,x,{4:0}));high=brightness(self.render(t,x,{4:100}))
            if t==47:self.assertLess(high,low*.8)
            else:self.assertGreater(high,low*1.1)

    def test_master_and_level_mute_and_silence_has_no_self_noise(self):
        x=ne.sine(440,n=4096)
        for t in HEADS:
            for p in (5,6):self.assertEqual(max(map(abs,self.render(t,x,{p:0}))),0)
            self.assertEqual(max(map(abs,self.render(t,[0.0]*4096))),0)
            y=self.render(t,[.5]+[0.0]*48000)
            self.assertLess(max(map(abs,y[-4800:])),1e-6)

    def test_control_extremes_and_random_edits_remain_bounded(self):
        rng=random.Random(5150)
        for t in HEADS:
            self.render(t,[0.0])
            for i in range(30):
                x=[rng.uniform(-.7,.7) for _ in range(128)]
                p={j:float(rng.choice((0,100))) for j in range(7)}
                y=self.h.render(t,x,p,reset=False)
                self.assertTrue(all(math.isfinite(v) and abs(v)<16 for v in y),t)

    def test_presets_partitions_and_six_independent_head_instances(self):
        c=self.c;x=ne.sine(110,n=4096,a=.05);a=(ct.c_float*len(x))(*x)
        def process(fixture,chunk):
            y=(ct.c_float*len(x))();self.assertEqual(c.lib_process(fixture,a,y,len(x),chunk),0);return bytes(y)
        for t in HEADS:
            ys=[]
            for fixture,chunk in ((0,31),(1,64)):
                c.lib_init(fixture);types=(ct.c_uint*1)(t)
                self.assertEqual(c.lib_configure(fixture,types,1),1)
                self.assertEqual(c.lib_enable(fixture,0,1),1);ys.append(process(fixture,chunk))
            self.assertEqual(*ys)
            self.assertEqual(c.lib_set(0,0,6,37),1);self.assertEqual(c.lib_capture(0),1)
            c.lib_init(1);self.assertEqual(c.lib_recall(1),1);process(1,64)
            self.assertEqual(c.lib_type(1,0),t);self.assertEqual(c.lib_target(1,0,6),37)
        c.lib_init(0);types=(ct.c_uint*L.N)(*L.slots(45,46,47,48,49,51))
        self.assertEqual(c.lib_configure(0,types,6),1)
        self.assertEqual(c.lib_set(0,0,0,0),1)
        self.assertEqual(c.lib_target(0,1,0),35)
        for slot in range(6):self.assertEqual(c.lib_enable(0,slot,1),1)
        process(0,64)

    def test_cabinet_is_a_separate_linear_ir_block_after_every_head(self):
        from chain_host import Chain
        x=ne.sine(220,n=4096,a=.05)
        def render(t,cab):
            c=Chain();c.configure([t,3] if cab else [t])
            c.lib.chain_enable(0,1)
            if cab:
                c.load_ir([.5],slot=1);c.lib.chain_enable(1,1)
                c.lib.chain_set(1,0,ct.c_float(1.0)) # isolate the FIR from its VOL80 default
            c.process([0.0]*4096)
            y=c.process(x);self.assertEqual(c.lib.chain_faults(),0);return y
        for t in HEADS:
            a,b=render(t,False),render(t,True)
            # Bypass wet smoothing settles within a few float ULPs of 1.
            self.assertLess(max(abs(v*.5-w) for v,w in zip(a,b)),
                            max(map(abs,a))*1e-5+1e-8)

    def test_lead_heads_keep_neck_pickup_bass_out_of_the_clipping(self):
        # Beta feedback: a Strat neck pickup made UK-800/CALI/BROWN flubby and
        # gritty. Neck-like 4:1 low E (82 Hz) + 700 Hz at GAIN 80: the 700 Hz
        # carrier must stay well above its 82 Hz intermodulation sidebands.
        n=16384
        x=[.16*math.sin(2*math.pi*82.41*i/ne.FS)+.04*math.sin(2*math.pi*700*i/ne.FS) for i in range(n)]
        for t,limit in ((49,-22),(50,-10),(51,-14)):
            y=self.render(t,x,{0:80})[8192:]
            carrier=tone_amp(y,700)
            side=math.sqrt(sum(tone_amp(y,700+s*82.41*k)**2 for k in (1,2,3) for s in (-1,1)))
            self.assertLess(20*math.log10(side/carrier),limit,t)
            # The low end returns after the clipping: BASS still shapes 100 Hz.
            self.assertGreater(self.h.gain(t,100,{0:0,1:100}),self.h.gain(t,100,{0:0,1:0})*1.4,t)

    def test_clean_heads_retain_upper_band_for_external_cabinet_ir(self):
        for t in (45,46,47,48):
            low=self.h.gain(t,1000,{0:0,3:100,4:0})
            high=self.h.gain(t,10000,{0:0,3:100,4:0})
            self.assertGreater(high,low*.2)

    def test_chime_cut_keeps_darkening_through_the_full_range(self):
        # The former -1.5*CUT high-band mix crossed zero near 70%, then
        # brought inverted treble back. Check the measured transfer, including
        # frequencies below the cut corner, rather than only two end points.
        for f in (500,1000,2000,4000,8000,12000):
            levels=[self.h.gain(47,f,{0:0,4:cut}) for cut in range(0,101,10)]
            for before,after in zip(levels,levels[1:]):
                self.assertLessEqual(after,before*1.00001,(f,levels))
            if f>=8000:self.assertLess(levels[-1],levels[0]*.4,(f,levels))

    def test_factored_preamp_clip_matches_curve_and_preserves_weak_signals(self):
        c=self.c;c.ne_head_clip_pair.argtypes=[ct.POINTER(ct.c_float),ct.c_float]
        def curve(x):return max(-1.,min(1.,x*(27+x*x)/(27+9*x*x))) if abs(x)<=3 else math.copysign(1.,x)
        rng=random.Random(803)
        for bias in (0,.05,.08,.10,.12,.16,.18):
            bias=ct.c_float(bias).value
            for pair in [(0.,0.),(-3.-bias,3.-bias)]+[(rng.uniform(-8,8),rng.uniform(-8,8)) for _ in range(64)]:
                x=(ct.c_float*2)(*pair);original=list(x);c.ne_head_clip_pair(x,bias)
                for got,v in zip(x,original):
                    self.assertAlmostEqual(got,curve(v+bias)-curve(bias),delta=5e-7)
            # At tiny inputs, subtraction of two biased float numerators used
            # to lose the entire signal. The true curve is locally linear.
            d=27+9*bias*bias
            derivative=((27+3*bias*bias)*d-18*bias*bias*(27+bias*bias))/(d*d)
            x=(ct.c_float*2)(1e-10,-1e-10);c.ne_head_clip_pair(x,bias)
            self.assertAlmostEqual(x[0]/1e-10,derivative,delta=2e-6)
            self.assertAlmostEqual(x[1]/-1e-10,derivative,delta=2e-6)

    def test_lead_adaa_clip_is_the_curve_mean_and_keeps_silence_exact(self):
        # 2026-12-08: the lead voices' first, third and power clips play the
        # mean of clip(b+e)-clip(b) between successive inputs (ADAA).
        c=self.c;c.ne_head_adaa_pair.argtypes=[ct.POINTER(ct.c_float),ct.c_float]
        def curve(x):return x*(27+x*x)/(27+9*x*x) if abs(x)<=3 else math.copysign(1.,x)
        def mean(a,b,bias):
            if abs(b-a)<1e-9:return curve(a+bias)-curve(bias)
            k=2000;h=(b-a)/k
            return sum(curve(a+bias+h*(i+.5)) for i in range(k))/k-curve(bias)
        rng=random.Random(1208)
        for bias in (0,.10,.16,.18):
            bias=ct.c_float(bias).value
            for _ in range(60):
                e0=rng.uniform(-6,6);e1=e0+rng.choice((rng.uniform(-5,5),rng.uniform(-1e-3,1e-3)))
                e2=e1+rng.uniform(-.5,.5)
                x=(ct.c_float*3)(e0,e1,e2);c.ne_head_adaa_pair(x,bias)
                self.assertAlmostEqual(x[1],mean(e0,e1,bias),delta=5e-5)
                self.assertAlmostEqual(x[2],mean(e1,e2,bias),delta=5e-5)
                self.assertEqual(x[0],ct.c_float(e2).value)          # the next pair's previous input
            x=(ct.c_float*3)(0,0,0);c.ne_head_adaa_pair(x,bias)
            self.assertEqual((x[1],x[2]),(0.0,0.0))                  # silence stays exactly zero
            d=27+9*bias*bias
            derivative=((27+3*bias*bias)*d-18*bias*bias*(27+bias*bias))/(d*d)
            x=(ct.c_float*3)(1e-4,1e-4,1e-4);c.ne_head_adaa_pair(x,bias)
            self.assertAlmostEqual(x[1]/1e-4,derivative,delta=2e-3)   # weak signals pass

    def test_lead_alias_energy_stays_below_limits(self):
        # Coherent notes, complete periods after settling. Remove DC and all
        # legitimate harmonics using Parseval; the residual also includes
        # numerical/settling noise, so this is a conservative alias bound.
        # 2026-12-08 lead ADAA (host, GAIN 80/100): UK-800/CALI/BROWN -62.4/-58.3/
        # -54.5 dB at 1 kHz (were -59.6/-49.4/-44.6), -62.2/-56.1/-52.7 at 4 kHz GAIN 100.
        n=32768
        for bin_,gain,limits in ((743,80,(-60,-56,-52)),(1489,80,(-61,-56,-54)),(2977,100,(-60,-54,-50))):
            f=bin_*ne.FS/n;x=ne.sine(f,n=2*n,a=.2)
            for t,limit in zip((49,50,51),limits):
                y=self.render(t,x,{0:gain})[n:]
                dc=sum(y)/n;power=sum(v*v for v in y)/n
                harmonic=sum(.5*tone_amp(y,k*f)**2 for k in range(1,n//(2*bin_)+1))
                fundamental=.5*tone_amp(y,f)**2
                alias=max(1e-30,power-dc*dc-harmonic)
                self.assertLess(10*math.log10(alias/fundamental),limit,(t,f))

    def test_raw_head_block_boundaries_and_in_place(self):
        c=self.c;c.ne_render_amphead_chunked.argtypes=[ct.POINTER(ct.c_float)]*2+[ct.c_uint,ct.c_uint]
        x=ne.sine(731,n=1025,a=.2)
        for t in HEADS:
            outputs=[]
            for chunk in (1,7,31,64):
                c.ne_reset(t);a=(ct.c_float*len(x))(*x);y=(ct.c_float*len(x))()
                c.ne_render_amphead_chunked(a,y,len(x),chunk);outputs.append(bytes(y))
            self.assertTrue(all(y==outputs[0] for y in outputs),t)
            c.ne_reset(t);a=(ct.c_float*len(x))(*x)
            c.ne_render_amphead_chunked(a,a,len(x),64)
            self.assertEqual(bytes(a),outputs[0],t)


if __name__=='__main__':unittest.main()
