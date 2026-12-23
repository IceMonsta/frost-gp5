"""effects/antdly (ANT DELAY, type 109): a slapback echo in the tail of the delay-class ring, beside
SHIMMER and the other partners that leave the tail unused, through the kernel and the real registry and
chain. Host evidence only: no firmware image was built and nothing ran on the pedal; its DSP cost in
engine/load_budget.h comes from the ARM emulator (tools/antdly_arm_bench.py)."""
import ctypes as ct,math,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
FS=48000
PARTNERS=6        # sl_type(0..5) share the ring with ANT DELAY; sl_type(6..15) fill it
def music(n,seed=1):
    """Plucked chords: decaying partials with fresh attacks every 0.4 s (fills reverb rings)."""
    out=[];s=seed
    for i in range(n):
        t=(i%(FS*2//5))/FS;s=(s*1103515245+12345)&0x7fffffff
        v=sum(math.sin(2*math.pi*f*i/FS)/(k+1) for k,f in enumerate((196.,247.,294.,392.)))
        out.append(.25*v*math.exp(-6*t)+1e-3*((s>>16)/32768.-.5))
    return out
class AntDelayTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/antdly_tests.dll' if os.name=='nt' else 'build/antdly_tests.so'),ROOT/'tests/antdly_host.c')))
        c.sl_render.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.c_uint]
        c.sl_set.argtypes=[ct.c_uint,ct.c_float];c.sl_partner_set.argtypes=[ct.c_uint,ct.c_float]
        c.sl_fill.argtypes=[ct.c_int16,ct.c_uint,ct.c_uint];c.sl_count.argtypes=[ct.c_int16,ct.c_uint,ct.c_uint]
        c.lib_bound.restype=ct.c_float;c.lib_name.restype=ct.c_char_p;c.lib_parameter_name.restype=ct.c_char_p
        c.lib_configure.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint),ct.c_uint];c.lib_route.argtypes=[ct.c_uint]+[ct.POINTER(ct.c_uint)]*2+[ct.c_uint]
        c.lib_process.argtypes=[ct.c_uint,ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint,ct.c_uint];c.lib_set.argtypes=[ct.c_uint,ct.c_uint,ct.c_uint,ct.c_float]
        cls.ANT=c.sl_antdly()
        cls.OFF=c.sl_off();cls.WORDS=c.sl_words();cls.RING=cls.OFF+cls.WORDS;cls.EMPTY=c.sl_empty()
    def run_(self,x,mode,partner=None,slap=(110.,45.,0.,50.),pp=None,pre=None):
        c=self.c;self.assertEqual(c.sl_reset(self.EMPTY if partner is None else partner),1)
        for i,v in enumerate(slap):c.sl_set(i,v)
        for i,v in (pp or {}).items():self.assertEqual(c.sl_partner_set(i,v),1)
        if pre:pre()
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))();c.sl_render(a,b,len(x),mode)
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8. for v in y));return y
    def test_layout(self):
        c=self.c
        self.assertEqual((self.OFF,self.WORDS,self.RING),(18432,3656,22088))
        self.assertLessEqual(c.sl_state_bytes(),c.sl_union_bytes())   # inside the slot state union (152 B on the pedal: tools/slap_arm_size)
    def test_echo_lands_at_time(self):
        for ms in (40.,80.,110.,130.,150.):
            x=[1.]+[0.]*int(.4*FS)
            y=self.run_(x,2,slap=(ms,100.,0.,100.))
            k=max(range(1,len(y)),key=lambda i:abs(y[i]))
            self.assertLessEqual(abs(k-(ms*FS/1000.+4)),3,(ms,k))     # +4: the half-rate resampling (delay.h)
    def test_time_is_clamped_to_the_ring(self):
        x=[1.]+[0.]*int(.4*FS)
        y=self.run_(x,2,slap=(400.,100.,0.,100.))
        k=max(range(1,len(y)),key=lambda i:abs(y[i]));self.assertLessEqual(abs(k-(150.*FS/1000.+4)),3)
    def test_single_slap_or_repeats(self):
        x=[1.]+[0.]*int(.6*FS);T=int(.1*FS)
        one=self.run_(x,2,slap=(100.,100.,0.,100.))
        rep=self.run_(x,2,slap=(100.,100.,100.,100.))
        e=lambda y,a,b:sum(abs(v) for v in y[a:b])                   # area: the loop filters smear the peak
        self.assertLess(e(one,T+T//2,len(x)),1e-6)                    # REPEAT 0: one echo only
        r=e(rep,2*T-200,2*T+200)/e(rep,T-200,T+200);self.assertTrue(.5<r<.65,r)   # REPEAT 100 = 0.6 a pass
    def test_silence_returns_to_exact_zero(self):
        x=music(FS//2)+[0.]*(4*FS)        # longest loop: 150 ms, 0.6 a pass, truncating store
        y=self.run_(x,2,slap=(150.,100.,100.,100.))
        self.assertTrue(all(v==0. for v in y[-FS:]))
    def test_block_equals_sample(self):
        x=music(FS)
        self.assertEqual(self.run_(x,2,slap=(130.,60.,50.,30.)),self.run_(x,6,slap=(130.,60.,50.,30.)))
    def test_stale_tail_is_never_read(self):
        x=music(FS)
        clean=self.run_(x,2,pre=lambda:self.c.sl_fill(0,0,self.RING))
        dirty=self.run_(x,2,pre=lambda:self.c.sl_scramble_tail(7))
        self.assertEqual(clean,dirty)
    def test_slap_stays_in_the_tail(self):
        self.run_(music(FS),2,slap=(150.,100.,100.,100.),pre=lambda:self.c.sl_fill(0x5A5A,0,self.OFF))
        self.assertEqual(self.c.sl_count(0x5A5A,0,self.OFF),self.OFF)
    def test_partner_table(self):
        c=self.c
        names=[c.lib_name(c.sl_type(k)) for k in range(16)]
        self.assertEqual(names[:PARTNERS],[b'SHIMMER',b'FREEZE',b'REVERSE',b'LOFI',b'DUCKVERB',b'PITCHDLY'])
        self.assertEqual(names[9],b'TAPE')
        for k in range(16):self.assertEqual(bool(c.sl_partner_ok(c.sl_type(k))),k<PARTNERS,names[k])
    def partner_settings(self,t):
        c=self.c;n=c.lib_parameter_count(t)
        yield {}                                                   # defaults
        yield {p:c.lib_bound(t,p,1) for p in range(n)}             # every knob and switch at its maximum
        if c.lib_name(t)==b'SHIMMER':                              # CLOUD and HQ, the combination Ignacio plays
            yield {0:100.,1:100.,2:100.,3:100.,4:100.,6:1.,7:1.}
    def test_partners_leave_the_tail_alone(self):
        """Each partner, at defaults and at every maximum, neither writes the tail (a canary survives
        3 s of chords) nor reads it (its output is the same with the tail scrambled)."""
        c=self.c;x=music(3*FS)
        for k in range(PARTNERS):
            t=c.sl_type(k)
            for pp in self.partner_settings(t):
                with self.subTest(partner=c.lib_name(t),pp=pp):
                    a=self.run_(x,1,t,pp=pp,pre=lambda:c.sl_fill(0x2525,self.OFF,self.RING))
                    self.assertEqual(c.sl_count(0x2525,self.OFF,self.RING),self.WORDS)
                    b=self.run_(x,1,t,pp=pp,pre=lambda:c.sl_scramble_tail(11))
                    self.assertEqual(a,b)
    def test_shimmer_then_slap_is_independent(self):
        """SHIMMER then ANT DELAY on one ring gives exactly SHIMMER alone followed by ANT DELAY alone on a
        fresh ring: the two never see each other's words."""
        c=self.c;x=music(3*FS);t=c.sl_type(0)
        for pp in self.partner_settings(t):
            with self.subTest(pp=pp):
                both=self.run_(x,3,t,slap=(120.,50.,30.,40.),pp=pp)
                mid=self.run_(x,1,t,pp=pp)
                ref=self.run_(mid,2,slap=(120.,50.,30.,40.),pre=lambda:c.sl_scramble_tail(3))
                self.assertEqual(both,ref)
    def test_registry(self):
        c=self.c;t=self.ANT
        self.assertEqual(t,109);self.assertEqual(c.lib_name(t),b'ANTDLY');self.assertEqual(c.lib_parameter_count(t),4)
        self.assertEqual([c.lib_parameter_name(t,p) for p in range(4)],[b'TIME',b'LEVEL',b'REPEAT',b'TONE'])
        self.assertEqual([(c.lib_bound(t,p,0),c.lib_bound(t,p,1),c.lib_bound(t,p,2)) for p in range(4)],
                         [(40.,150.,110.),(0.,100.,45.),(0.,100.,0.),(0.,100.,50.)])
        self.assertEqual(c.lib_workspace(t),0)                         # no class of its own: the chain hands it the delay ring
        self.assertEqual(c.lib_category(t),c.lib_category(c.sl_type(6)))   # DELAY, like DIGI
    def configure(self,types):
        c=self.c;c.lib_init(0);a=(ct.c_uint*len(types))(*types);return c.lib_configure(0,a,len(types))
    def test_route_admission(self):
        """One ANT DELAY, beside no delay-ring block or beside a partner; never beside one that fills the
        ring, never two. The same rule in frost_chain_configure and frost_chain_request_route."""
        c=self.c;A=self.ANT;E=self.EMPTY
        self.assertEqual(self.configure([A]),1)
        for k in range(16):
            t=c.sl_type(k)
            with self.subTest(other=c.lib_name(t)):
                self.assertEqual(self.configure([t,A]),int(k<PARTNERS))
                self.assertEqual(self.configure([A,t]),int(k<PARTNERS))   # order does not matter to admission
        self.assertEqual(self.configure([A,A]),0)
        self.assertEqual(self.configure([c.sl_type(0),A,A]),0)
        self.assertEqual(self.configure([c.sl_type(0),A]),1)
        order=(ct.c_uint*9)(*range(9))
        def route(types):
            types=list(types)+[E]*(9-len(types));return c.lib_route(0,(ct.c_uint*9)(*types),order,9)
        self.configure([E]);self.assertEqual(route([c.sl_type(0),A]),1)
        self.configure([E]);self.assertEqual(route([c.sl_type(9),A]),0)            # TAPE fills the ring
        self.configure([E]);self.assertEqual(route([A,A]),0)
    def test_chain_binds_the_ring(self):
        """Through the chain: SHIMMER then ANT DELAY. A click comes back 110 ms later (MIX 0 on SHIMMER:
        only its dry), so ANT DELAY found the ring the chain handed it."""
        c=self.c;A=self.ANT;S=c.sl_type(0)
        self.assertEqual(self.configure([S,A]),1)
        self.assertEqual(c.lib_enable(0,0,1),1);self.assertEqual(c.lib_enable(0,1,1),1)
        self.assertEqual(c.lib_set(0,0,2,0.),1)                       # SHIMMER MIX 0: dry only
        self.assertEqual(c.lib_set(0,1,1,100.),1)                     # ANT DELAY LEVEL 100
        n=int(.3*FS);x=[0.]*n;x[3000]=1.;a=(ct.c_float*n)(*x);b=(ct.c_float*n)()
        self.assertEqual(c.lib_process(0,a,b,n,64),0);y=list(b)
        k=max(range(3500,n),key=lambda i:abs(y[i]))
        self.assertLessEqual(abs(k-(3000+.110*FS+4)),6,k);self.assertGreater(abs(y[k]),.1)
if __name__=='__main__':unittest.main()
