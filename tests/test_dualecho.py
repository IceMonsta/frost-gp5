"""effects/dualecho (DUALECHO, ID 80): two parallel echoes, A left and B right, on the two
halves of the delay ring, through the real registry, the settled block entry and the chain's
tail handling. Host evidence only; its pedal DSP cost in engine/load_budget.h comes from the
ARM emulator (tools/shimmer_arm_bench.py)."""
import ctypes as ct,json,math,os,random,struct,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools')]
from host import build
DUALECHO,TAPE,PINGPONG=80,42,60
FS=48000
TA,TB,FA,FB,TONE,MIX,TAIL,QUALITY=range(8)
STD,HQ=0.,1.
REST=1
def ms(t):return int(t*FS/1000)
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def peak(x):return max(abs(v) for v in x) if x else 0.
def bits(x):return struct.pack('<%df'%len(x),*x)
def pluck(n,f=196.0):return [.3*math.sin(2*math.pi*f*i/FS)*math.exp(-i/(.4*FS)) for i in range(n)]
def noise(n,a,seed=7):
    r=random.Random(seed);return [a*r.uniform(-1,1) for _ in range(n)]
def click(n,at=4000,size=.5):
    """A short band-limited pluck: 2 ms of a raised-cosine 1 kHz burst at `at`."""
    x=[0.]*n
    for i in range(ms(2)):x[at+i]=size*math.sin(2*math.pi*1000*i/FS)*(.5-.5*math.cos(2*math.pi*i/ms(2)))
    return x

class DualEchoTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/dualecho_tests.dll' if os.name=='nt' else 'build/dualecho_tests.so'),ROOT/'tests/new_effects_host.c')))
        F=ct.POINTER(ct.c_float)
        c.ne_set.argtypes=[ct.c_uint,ct.c_float];c.ne_stereo.argtypes=[ct.c_uint,ct.c_uint]
        for f in (c.ne_render,c.ne_render_dualecho_block):f.argtypes=[F,F,ct.c_uint]
        for f in (c.ne_render_stereo,c.ne_render_dualecho_block_stereo):f.argtypes=[F,F,F,ct.c_uint]
        c.ne_render_dualecho_chunked.argtypes=[F,F,F,ct.c_uint,ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def tearDown(self):self.c.ne_stereo(0,1)
    def start(self,params=None,stereo=False,type=DUALECHO):
        c=self.c;c.ne_stereo(1 if stereo else 0,1);c.ne_reset(type);self.set(params or {})
    def set(self,params):
        for i,v in params.items():self.assertEqual(self.c.ne_set(i,v),1,(i,v))
    def mono(self,x,block=True):
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (self.c.ne_render_dualecho_block if block else self.c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) for v in y));return y
    def stereo(self,x,block=True,chunk=None):
        a=(ct.c_float*len(x))(*x);L=(ct.c_float*len(x))();R=(ct.c_float*len(x))()
        if chunk:self.c.ne_render_dualecho_chunked(a,L,R,len(x),chunk)
        else:(self.c.ne_render_dualecho_block_stereo if block else self.c.ne_render_stereo)(a,L,R,len(x))
        L,R=list(L),list(R);self.assertTrue(all(math.isfinite(v) for v in L+R));return L,R

    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(DUALECHO),b'DUALECHO');self.assertEqual(c.lib_parameter_count(DUALECHO),8)
        self.assertEqual([c.lib_parameter_name(DUALECHO,p) for p in range(8)],
            [b'TIME A',b'TIME B',b'FBACK A',b'FBACK B',b'TONE',b'MIX',b'TAIL',b'QUALITY'])
        self.assertEqual([c.lib_bound(DUALECHO,p,2) for p in range(8)],[375.,500.,35.,35.,60.,35.,0.,0.])   # TAIL OFF, STD
        for p in (TA,TB):self.assertEqual((c.lib_bound(DUALECHO,p,0),c.lib_bound(DUALECHO,p,1)),(20.,915.))
        self.assertEqual(c.lib_workspace(DUALECHO),c.lib_workspace(TAPE))      # the delay ring
        self.assertEqual(c.lib_category(DUALECHO),c.lib_category(PINGPONG))    # DELAY
    def test_catalog(self):
        e=json.loads((ROOT/'web/effects-48k.json').read_text())['effects'][str(DUALECHO)]
        self.assertEqual(e['short'],'DUALECHO')
        self.assertEqual([p['name'] for p in e['params']],['TIME A','TIME B','FBACK A','FBACK B','TONE','MIX','TAIL','QUALITY'])

    def test_mix_zero_is_exactly_dry(self):
        x=pluck(FS//2)
        for q in (STD,HQ):
            self.start({MIX:0.,QUALITY:q});self.assertEqual(bits(self.mono(x)),bits((ct.c_float*len(x))(*x)[:]),q)

    def test_a_is_left_b_is_right_and_mono_is_their_mean(self):
        x=click(2*FS)
        for q,ta,tb in ((STD,375.,500.),(HQ,375.,450.),(STD,600.,900.),(HQ,120.,230.)):
            p={TA:ta,TB:tb,FA:0.,FB:0.,MIX:100.,QUALITY:q}
            self.start(p,stereo=True);L,R=self.stereo(x)
            for side,own,other in ((L,ta,tb),(R,tb,ta)):
                at=4000+ms(own);there=4000+ms(other)
                self.assertGreater(peak(side[at-ms(2):at+ms(6)]),.05,(q,own))
                self.assertLess(peak(side[there-ms(2):there+ms(6)]),1e-6,(q,own,other))
                k=max(range(len(side)),key=lambda i:abs(side[i]))
                self.assertLess(abs(k-at-ms(1)),ms(3),(q,own))              # on time
            self.start(p);m=self.mono(x)
            self.assertLess(max(abs(l+r-2*v) for l,r,v in zip(L,R,m)),1e-6,(q,ta))
    def test_left_plus_right_is_twice_mono_with_feedback(self):
        x=noise(FS//2,.4)+[0.]*FS
        for q in (STD,HQ):
            p={TA:130.,TB:310.,FA:70.,FB:55.,MIX:60.,QUALITY:q}
            self.start(p,stereo=True);L,R=self.stereo(x);self.start(p);m=self.mono(x)
            self.assertLess(max(abs(l+r-2*v) for l,r,v in zip(L,R,m)),1e-5,q)
    def test_a_folded_route_is_the_mono_output(self):
        """An amp or cab after it (side route not ok): both outputs are the mono sum."""
        x=pluck(FS//2);p={TA:80.,TB:120.,MIX:60.}
        self.start(p);m=self.mono(x)
        self.c.ne_stereo(1,0);self.c.ne_reset(DUALECHO);self.set(p);L,R=self.stereo(x)
        self.assertEqual((bits(L),bits(R)),(bits(m),bits(m)))
    def test_hq_stops_at_457_ms_std_reaches_915(self):
        x=click(2*FS)
        for q,want in ((HQ,457),(STD,915)):
            self.start({TA:915.,TB:915.,FA:0.,FB:0.,MIX:100.,QUALITY:q});y=self.mono(x)
            k=max(range(len(y)),key=lambda i:abs(y[i]))
            self.assertLess(abs(k-4000-ms(want+1)),ms(3),q)

    def test_block_equals_sample_bit_for_bit(self):
        x=pluck(12000)+noise(3000,.9)+[0.]*3000+pluck(12000,330.)
        for q in (STD,HQ):
            p={TA:37.,TB:211.,FA:80.,FB:100.,TONE:70.,MIX:65.,QUALITY:q}
            self.start(p);ref=self.mono(x,block=False)
            self.start(p);self.assertEqual(bits(self.mono(x)),bits(ref),(q,'mono'))
            self.start(p,stereo=True);L,R=self.stereo(x,block=False)
            for chunk in (64,63,7,1):
                self.start(p,stereo=True);a,b=self.stereo(x,chunk=chunk)
                self.assertEqual((bits(a),bits(b)),(bits(L),bits(R)),(q,chunk))
    def test_block_equals_sample_while_time_moves(self):
        x=noise(20000,.3)
        for q in (STD,HQ):
            out=[]
            for block in (False,True):
                self.start({TA:50.,TB:60.,MIX:100.,QUALITY:q},stereo=True);L,R=self.stereo(x[:6400],block)
                self.set({TA:400.,TB:25.});a,b=self.stereo(x[6400:],block);out.append((bits(L+a),bits(R+b)))
            self.assertEqual(out[0],out[1],q)

    def test_full_feedback_stays_bounded(self):
        x=[(.95 if (i//50)%2 else -.95) for i in range(FS)]+noise(2*FS,1.)+[0.]*FS
        for k in range(0,len(x),997):x[k]=4.
        for q in (STD,HQ):
            for t in (20.,23.,500.):
                self.start({TA:t,TB:t+3.,FA:100.,FB:100.,TONE:100.,MIX:100.,QUALITY:q},stereo=True);L,R=self.stereo(x)
                # the lines clip at +/- 4.0; the half-band interpolation can overshoot by a quarter
                self.assertLessEqual(max(peak(L),peak(R)),5.0,(q,t))
                self.assertLess(rms(L[-FS//4:]),rms(L[2*FS:3*FS]),(q,t))             # no runaway: it falls
    def test_the_repeats_die_to_exact_zero(self):
        x=pluck(FS//2)+[0.]*(20*FS)
        for q in (STD,HQ):
            self.start({TA:20.,TB:47.,FA:100.,FB:100.,TONE:100.,MIX:100.,QUALITY:q},stereo=True);L,R=self.stereo(x)
            for y in (L,R):
                self.assertEqual(peak(y[-FS:]),0.,q)
                self.assertLess(abs(sum(y[2*FS:3*FS])/FS),1e-3,q)                       # no DC left behind
    def test_silence_stays_silent(self):
        for q in (STD,HQ):
            self.start({MIX:100.,FA:100.,FB:100.,QUALITY:q},stereo=True);L,R=self.stereo([0.]*FS)
            self.assertEqual((peak(L),peak(R)),(0.,0.),q)

    def test_turning_time_bends_without_clicks(self):
        """A 200 Hz sine, TIME moved in one jump: the glide reads at most 3 x (HQ) / 2 x (STD)
        speed, so no step between samples is more than a few steady ones."""
        x=[.3*math.sin(2*math.pi*200*i/FS) for i in range(5*FS)]
        for q in (STD,HQ):
            for a,b in ((100.,480.),(480.,100.),(300.,301.),(20.,21.)):
                self.start({TA:a,TB:a,FA:0.,FB:0.,MIX:100.,QUALITY:q})
                y=self.mono(x[:2*FS]);self.set({TA:b,TB:b});y+=self.mono(x[2*FS:])
                d=[abs(y[i]-y[i-1]) for i in range(1,len(y))]
                steady=max(d[FS:2*FS-1])
                self.assertLess(max(d[2*FS-1:]),3.5*steady,(q,a,b))
                self.assertLess(max(d[-FS//2:]),1.1*steady,(q,a,b))                # settled again

    def dirty_ring(self):
        """TAPE records two seconds of loud noise on the same delay workspace."""
        self.start(type=TAPE);y=(ct.c_float*(2*FS))();a=(ct.c_float*(2*FS))(*noise(2*FS,.9))
        self.c.ne_render(a,y,2*FS)
    def test_another_effects_ring_is_never_heard(self):
        for q in (STD,HQ):
            for t in (20.,500.,915.):
                self.dirty_ring()
                self.start({TA:t,TB:t,FA:100.,FB:100.,MIX:100.,QUALITY:q},stereo=True)
                L,R=self.stereo([0.]*(2*FS))
                self.assertEqual((peak(L),peak(R)),(0.,0.),(q,t))
    def test_dry_only_while_the_lines_clear(self):
        self.dirty_ring()
        x=pluck(4000);self.start({TA:20.,TB:20.,MIX:40.})
        y=self.mono(x)
        for i in range(1378):self.assertAlmostEqual(y[i],.6*x[i],places=6)
    def test_quality_change_empties_the_lines(self):
        for before,after in ((STD,HQ),(HQ,STD)):
            self.start({TA:300.,TB:450.,FA:90.,FB:90.,MIX:100.,QUALITY:before},stereo=True)
            self.stereo(noise(FS,.8));self.set({QUALITY:after});L,R=self.stereo([0.]*(2*FS))
            self.assertEqual((peak(L[64:]),peak(R[64:])),(0.,0.),(before,after))

class DualEchoTailTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/dualecho_tail.dll' if os.name=='nt' else 'build/dualecho_tail.so'),ROOT/'tests/chain_host.c')))
        c.chain_set.argtypes=[ct.c_uint,ct.c_uint,ct.c_float]
    def setup_chain(self,tail):
        c=self.c;c.chain_init();a=(ct.c_uint*1)(DUALECHO);self.assertEqual(c.chain_configure(a,1),1)
        for p,v in ((TA,200.),(TB,300.),(FA,50.),(FB,50.),(TAIL,float(tail))):self.assertEqual(c.chain_set(0,p,v),1)
        self.assertEqual(c.chain_enable(0,1),1)
    def run_blocks(self,blocks,signal=0.0):
        c=self.c;x=(ct.c_float*64)();y=(ct.c_float*64)();top=0.0
        for b in range(blocks):
            for i in range(64):x[i]=signal*(1.0 if (b*64+i)%37<18 else -1.0)
            self.assertEqual(c.chain_process_block(x,y,64),1)
            top=max(top,max(abs(y[i]-x[i]) for i in range(64)))
        return top
    def test_tail_off_cuts_and_rests(self):
        c=self.c;self.setup_chain(0);self.run_blocks(600,.3)
        c.chain_enable(0,0);self.run_blocks(40);self.assertEqual(c.chain_suspended(0),REST)
        self.assertLess(self.run_blocks(600),1e-6)
        c.chain_enable(0,1);self.assertGreater(self.run_blocks(600,.3),1e-3);self.assertEqual(c.chain_faults(),0)
    def test_tail_on_rings_out_then_rests(self):
        c=self.c;self.setup_chain(1);self.run_blocks(600,.3)
        c.chain_enable(0,0);self.run_blocks(2,.3);self.assertGreater(self.run_blocks(300),1e-3)
        self.assertNotEqual(c.chain_suspended(0),REST)
        for _ in range(400):
            self.run_blocks(64)
            if c.chain_suspended(0)==REST:break
        self.assertEqual(c.chain_suspended(0),REST);self.assertLess(self.run_blocks(50),1e-6)
        self.assertEqual(c.chain_faults(),0)

class DualEchoPresetTests(unittest.TestCase):
    def test_preset_round_trip(self):
        from preset_io import validate,save,load
        from preset_wire import snapshot_words
        import preset_bank as pb
        values={'TIME A':333.,'TIME B':777.,'FBACK A':61.,'FBACK B':12.,'TONE':80.,'MIX':44.,'TAIL':1.,'QUALITY':1.}
        slots=[dict(id=i,type='dualecho' if not i else 'empty',enabled=not i) for i in range(6)];slots[0]['parameters']=values
        d=dict(format='frost-preset',version=2,name='DUAL',sample_rate=44100,slots=slots,order=list(range(6)),pre_count=6)
        with tempfile.TemporaryDirectory() as folder:
            p=validate(d,folder);save(Path(folder)/'dual.json',p);q=load(Path(folder)/'dual.json')
            self.assertEqual(q.data['slots'][0]['parameters'],values)
            self.assertEqual(snapshot_words(q),snapshot_words(p))
            capture=pb.Capture('DUAL',tuple(snapshot_words(p)))
            self.assertEqual(pb.decode_capture(pb.encode_capture(capture)),capture)
            del d['slots'][0]['parameters']
            self.assertEqual(validate(d,folder).data['slots'][0]['parameters']['QUALITY'],0.)
if __name__=='__main__':unittest.main()
