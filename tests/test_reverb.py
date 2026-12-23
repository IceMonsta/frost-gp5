import ctypes as ct
import math
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import wave
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
sys.path.insert(0,str(Path(__file__).resolve().parent))
import frost_layout as L
from chain_wav import run
f32=lambda x:ct.c_float(x).value
LENGTHS=(1009,1153,1289,1423,149,211)

class ReverbTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lib=ct.CDLL(str(build(ROOT/('build/reverb.dll' if os.name=='nt' else 'build/reverb.so'),ROOT/'tests/reverb_host.c')))
        c=cls.lib;c.rv_sample.argtypes=[ct.c_uint]+[ct.c_float]*4;c.rv_sampleq.argtypes=[ct.c_uint]+[ct.c_float]*5
        for n in ('rv_sample','rv_sampleq','rv_damped','rv_bound','fx_target'):getattr(c,n).restype=ct.c_float
        c.fx_set.argtypes=[ct.c_uint,ct.c_uint,ct.c_uint,ct.c_float]
        c.fx_configure.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint),ct.c_uint]
        c.fx_request.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint),ct.POINTER(ct.c_uint),ct.c_uint]
        c.fx_process.argtypes=[ct.c_uint,ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.fx_inplace.argtypes=[ct.c_uint,ct.POINTER(ct.c_float),ct.c_uint]
    def setUp(self):
        for c in (0,1):self.lib.fx_init(c);self.lib.rv_poison(c);self.lib.rv_reset(c)
    def array(self,v):return (ct.c_uint*len(v))(*v)
    def configure(self,c,types):return self.lib.fx_configure(c,self.array(types),len(types))
    def route(self,c,types,order=None):
        order=list(order or range(6));types=L.slots(*types) if len(types)==6 else types;order=L.ext_order(order) if len(order)==6 else order
        return self.lib.fx_request(c,self.array(types),self.array(order),3)
    def process(self,c,x,inplace=False):
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        if inplace:self.lib.fx_inplace(c,a,len(x));return list(a)
        self.lib.fx_process(c,a,b,len(x));return list(b)
    def direct(self,x,decay=.75,damp=.5,mix=1.,c=0,quality=1.):return [self.lib.rv_sampleq(c,v,decay,damp,mix,quality) for v in x]
    def reference(self,x,decay,damp,mix):
        # Double-precision mirror of the voicing FDN in reverb.c: send HP,
        # input diffusers (+0.6/-0.6), modulated taps on lines 0/2, damping
        # and bass shelf per line, Hadamard mix, alternating output taps.
        gains=[decay**(length/1326.258) if decay>0 else 0. for length in LENGTHS[:4]]
        history=[[] for _ in LENGTHS];filtered=[0.]*4;bass=[0.]*4;send_z=[0.,0.]
        ah=2*math.pi*180/48000;ah/=1+ah
        ab=2*math.pi*300/48000;ab/=1+ab
        ad=1-.95*damp;ad-=.09*ad*(1-ad)
        lfo=0.;direction=1.
        def read(line,delay):
            h=history[line];return h[-delay] if len(h)>=delay else 0.
        def read_frac(line,delay):
            d=int(delay);frac=delay-d;a=read(line,d);b=read(line,d+1);return a+frac*(b-a)
        expected=[]
        for v0 in x:
            dry=f32(v0);v=dry
            for i in range(2):send_z[i]+=ah*(v-send_z[i]);v-=send_z[i]
            for ap,gain in ((4,.6),(5,-.6)):
                o=read(ap,LENGTHS[ap])-gain*v;history[ap].append(v+gain*o);v=o
            mod=lfo*(1.5-.5*lfo*lfo)*10.
            lfo+=direction*5e-05
            if lfo>1:lfo=2-lfo;direction=-1.
            elif lfo<-1:lfo=-2-lfo;direction=1.
            fb=[];f=[]
            for i,length in enumerate(LENGTHS[:4]):
                if i==0:d=read_frac(0,length-12+mod)
                elif i==2:d=read_frac(2,length-12-mod)
                else:d=read(i,length)
                filtered[i]+=ad*(d-filtered[i])
                bass[i]+=ab*(filtered[i]-bass[i])
                fb.append(filtered[i]-(1-gains[i])*bass[i]);f.append(gains[i]*fb[-1])
            a=f[0]+f[1];b=f[0]-f[1];c=f[2]+f[3];dd=f[2]-f[3];s=.25*v
            for i,line_in in enumerate((s+.5*(a+c),s+.5*(b+dd),s+.5*(a-c),s+.5*(b-dd))):history[i].append(line_in)
            wet=.25*(fb[0]-fb[1]+fb[2]-fb[3])
            expected.append(dry+mix*(wet-dry))
        return expected
    def test_analytic_first_arrival_and_fdn_reference(self):
        # Earliest possible wet sample: the input diffusers pass their direct
        # term immediately, so the bound is the shortest comb tap alone --
        # line 0 modulated at delay >= 1009-12 while the LFO rises from 0 --
        # giving silence below 997 and a first arrival exactly there. At
        # decay 0 the network is feedforward only and the double reference
        # must match it sample for sample.
        x=[1.]+[0.]*50000;y=self.direct(x,decay=0.,damp=0.)
        self.assertEqual(y[:997],[0.]*997)
        self.assertNotEqual(y[997],0.)
        expected=self.reference(x,0.,0.,1.)
        self.assertLess(max(abs(a-b) for a,b in zip(y,expected)),3e-6) # float-vs-double bound, as in the feedback reference below
    def test_block_equals_sample_bitwise_through_warmup_and_steady_wraps(self):
        self.lib.rv_block_matches_sample.restype=ct.c_int
        for seed in (1,7,2501):self.assertEqual(self.lib.rv_block_matches_sample(12000,seed),-1)
    def test_independent_unbounded_double_reference_and_wraps(self):
        x=[math.sin(i*.071)*.3 for i in range(45000)]
        expected=self.reference(x,.85,.6,.4)
        y=self.direct(x,.85,.6,.4)
        self.assertLess(max(abs(a-b) for a,b in zip(y,expected)),3e-6)
        self.assertEqual([self.lib.rv_valid(0,i) for i in range(6)],list(LENGTHS))
        self.assertTrue(self.lib.rv_guard(0))
    def test_decay_damping_and_feedback_extreme_are_observable(self):
        impulse=[1.]+[0.]*70000
        self.lib.rv_reset(0);short=self.direct(impulse,.2,0.)
        self.lib.rv_reset(0);long=self.direct(impulse,.9,0.)
        self.assertGreater(sum(v*v for v in long[20000:]),1000*sum(v*v for v in short[20000:]))
        self.lib.rv_reset(0);dark=self.direct(impulse,.9,1.)
        def brightness(y):
            y=y[10000:];return sum((a-b)**2 for a,b in zip(y[1:],y))/sum(v*v for v in y)
        self.assertLess(brightness(dark),.3*brightness(long))
        self.lib.rv_reset(0);tail=self.direct([1.]+[0.]*160000,.95,1.)
        self.assertLess(max(abs(v) for v in tail[-5000:]),.001)
        self.lib.rv_reset(0);driven=self.direct([16.]*30000,.95,0.)
        self.assertTrue(all(math.isfinite(v) and abs(v)<=16. for v in driven))
        self.assertTrue(self.lib.rv_guard(0))
    def test_logical_reset_poison_and_old_tail_never_return(self):
        c=self.lib;self.assertEqual(c.rv_word(0,5000),0x7fc00000)
        self.assertEqual(self.direct([0.]*12000),[0.]*12000)
        self.direct([.5]*20000,.95,1.);old=c.rv_word(0,5000);c.rv_reset(0)
        self.assertEqual(c.rv_word(0,5000),old)
        self.assertEqual([c.rv_valid(0,i) for i in range(6)],[0]*6)
        self.assertEqual([c.rv_damped(0,i) for i in range(4)],[0.]*4)
        self.assertEqual(self.direct([0.]*30000,.95,1.),[0.]*30000)
        self.assertTrue(c.rv_guard(0))
    def test_cold_resource_admission_metadata_and_rejections(self):
        c=self.lib;self.assertEqual(c.rv_bytes(),21232) # 21000 + appended RV-6/spring network state;self.assertEqual(self.configure(0,[8]),0)
        self.assertEqual(c.rv_bind(0),1);self.assertEqual(self.configure(0,[8]),1)
        self.assertEqual(c.rv_unbind(0),0);self.assertEqual(self.configure(0,[8,8]),0)
        self.assertEqual([c.fx_type(0,i) for i in range(6)],[8,255,255,255,255,255])
        for p,default in enumerate((.75,.5,.25,0.)):
            self.assertAlmostEqual(c.fx_target(0,0,p),default)
            # Native decay/damping/mix floats remain preset-compatible; the
            # human knobs are normalized and TONE reverses damping direction.
            # QUALITY (index 3) defaults to STD, so presets written before it
            # existed load STD untouched.
            bounds=((0.,.95,.75),(0.,1.,.5),(0.,1.,.25),(0.,1.,0.))[p]
            for field in range(3):self.assertEqual(c.rv_bound(p,field),f32(bounds[field]))
            self.assertEqual((c.rv_meta(p,0),c.rv_meta(p,1),c.rv_meta(p,3)),((0,1,1) if p==3 else (0,100,1)))
        for p,v in ((0,-.01),(0,.951),(1,1.01),(2,-.1),(0,float('nan')),(3,-1.),(3,.5),(3,2.)):self.assertEqual(c.fx_set(0,0,p,v),0)
        self.assertEqual(c.fx_set(0,0,3,1.),1);self.assertAlmostEqual(c.fx_target(0,0,3),1.)
        self.process(0,[0.]);self.assertEqual(c.rv_bind(0),0)
        self.assertEqual(self.route(0,[8,8,255,255,255,255]),0);self.assertEqual(c.fx_phase(0),0)
        c.fx_init(0);self.assertEqual(self.configure(0,[8]),0) # init detaches memory
    def test_independent_chains_six_effects_chunk_inplace_and_faults(self):
        c=self.lib
        for chain in (0,1):
            c.rv_bind(chain);c.rv_bind_others(chain);self.assertEqual(self.configure(chain,[6,7,5,8,4,3]),1)
            for slot in range(6):c.fx_enable(chain,slot,1)
            c.fx_set(chain,2,0,20.);c.fx_set(chain,3,0,.9)
        x=[math.sin(i*.1)*.2 for i in range(40000)];x[14000]=float('nan');x[21000]=17.
        expected=self.process(0,x);other=[]
        for i in range(0,len(x),37):other+=self.process(1,x[i:i+37],True)
        self.assertEqual(other,expected);self.assertEqual(c.fx_faults(0),2)
        self.assertTrue(all(math.isfinite(v) for v in other))
        c.fx_set(0,3,0,.1);self.process(0,[.1]*3000)
        self.assertAlmostEqual(c.fx_target(1,3,0),.9,places=6)
        self.assertTrue(c.rv_guard(0) and c.rv_guard(1))
    def test_cut_and_keep_tail_contracts_and_reenable(self):
        c=self.lib
        for chain in (0,1):
            c.rv_bind(chain);self.assertEqual(self.configure(chain,[8]),1)
            if chain==0:self.assertEqual(c.rv_policy(chain,0,1),1)
            c.fx_set(chain,0,0,.9);c.fx_enable(chain,0,1);self.process(chain,[0.]*5000)
            self.process(chain,[1.]);c.fx_enable(chain,0,0);self.process(chain,[0.]*4000)
        self.assertEqual([c.rv_valid(0,i) for i in range(6)],[0]*6)
        self.assertEqual(self.process(0,[.1]*3000),[f32(.1)]*3000)
        self.assertEqual([c.rv_valid(0,i) for i in range(6)],[0]*6)
        c.fx_enable(0,0,1);self.assertEqual(self.process(0,[0.]*15000),[0.]*15000)
        c.fx_enable(1,0,1);retained=self.process(1,[0.]*15000)
        self.assertGreater(max(abs(v) for v in retained[3000:]),1e-4)
    def test_live_route_retention_type_defaults_and_tail_reset(self):
        c=self.lib;c.rv_bind(0);self.assertEqual(self.configure(0,[8]),1)
        c.fx_set(0,0,0,.9);c.fx_enable(0,0,1);self.process(0,[.2]*5000)
        self.assertEqual(self.route(0,[8,255,255,255,255,255],[5,4,3,2,1,0]),1)
        self.process(0,[0.]*256)
        self.assertAlmostEqual(c.fx_target(0,0,0),.9,places=6)
        self.assertEqual(self.process(0,[0.]*10000),[0.]*10000)
        self.assertEqual(self.route(0,[255,255,255,255,8,255]),1);self.process(0,[0.]*256)
        self.assertEqual(c.fx_enabled(0,4),0);self.assertEqual(c.fx_target(0,4,0),.75)
        c.fx_enable(0,4,1);self.assertEqual(self.process(0,[0.]*10000),[0.]*10000)
    def test_std_quality_block_matches_sample_and_tracks_hq_tail(self):
        # STD is chunking-independent (sample form delegates to the half
        # block form); check bitwise via the chain process path with chunked
        # feeds, and check the STD tail level tracks HQ within 4.5 dB after
        # a noise burst (same decay time in seconds), like rv6 half modes.
        import random
        r=random.Random(5);x=[0.0]*144000;l1=l2=0.
        for i in range(24000):
            v=r.uniform(-1,1);l1+=.35*(v-l1);l2+=.35*(l1-l2);x[i]=.3*l2
        for damp in (0.,.5,1.):
            self.lib.rv_reset(0);hq=self.direct(x,.9,damp,1.,quality=1.)
            self.lib.rv_reset(0);std=self.direct(x,.9,damp,1.,quality=0.)
            self.assertTrue(all(math.isfinite(v) and abs(v)<=16. for v in std))
            for s in range(24000,144000-12000,12000):
                ea=sum((a-b)**2 for a,b in zip(hq[s:s+12000],x[s:s+12000]));eb=sum((a-b)**2 for a,b in zip(std[s:s+12000],x[s:s+12000]))
                if ea<1e-9:continue
                self.assertLess(abs(10*math.log10(eb/ea)),4.5,(damp,s/48000))
        # settled DC stays rejected in STD (both backends share the send HP);
        # 3 s, like the int16 DC test, so the initial edge transient has decayed
        self.lib.rv_reset(0);y=self.direct([.25]*144000,.9,.5,1.,quality=0.)
        self.assertLess(max(abs(v) for v in y[-48000:]),2e-6)
    def test_wav_reverb_tail_and_resource_parameter_validation(self):
        with tempfile.TemporaryDirectory(dir=ROOT/'build') as folder:
            source=Path(folder)/'in.wav';out=Path(folder)/'out.wav'
            samples=[0]*6000+[12000]+[0]*99
            with wave.open(str(source),'wb') as w:w.setparams((1,2,48000,0,'NONE',''));w.writeframes(struct.pack('<'+'h'*len(samples),*samples))
            run(source,out,effects=['reverb'],reverb=(.9,.5,1.),tail_seconds=.5)
            with wave.open(str(out),'rb') as w:
                self.assertEqual(w.getnframes(),len(samples)+24000);raw=w.readframes(w.getnframes());y=struct.unpack('<'+'h'*(len(raw)//2),raw)
            self.assertTrue(any(abs(v)>1 for v in y[len(samples):]))
            run(source,out,effects=['chorus','delay','reverb','ir'],tail_seconds=.1)
            for kwargs in ({'effects':['reverb','reverb']},{'effects':['reverb'],'reverb':(1.,.5,.25)},
                           {'effects':['reverb'],'reverb':(.7,float('inf'),.25)}):
                with self.assertRaises(ValueError):run(source,out,**kwargs)

if __name__=='__main__':unittest.main()
