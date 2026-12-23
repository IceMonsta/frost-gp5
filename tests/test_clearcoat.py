"""effects/clearcoat (CLEARCOAT, Airwindows ClearCoat port): a dense short studio room on the delay ring
(sixteen lines at 44,100 Hz), through the real registry and the settled block entry. Host evidence only;
its pedal DSP cost in engine/load_budget.h comes from the ARM emulator (tools/shimmer_arm_bench.py)."""
import ctypes as ct,json,math,os,re,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
CLEARCOAT=75;TAPE=42;RV6=19
SELECT,MIX,TAIL,QUALITY=0,1,2,3   # QUALITY 0 STD (22,050 Hz core, default), 1 HQ (44,100 Hz)
FS=48000
CLEAR=16*64            # the ring is cleared over the first 16 blocks (no wet meanwhile)
SRC=(ROOT/'effects/clearcoat/clearcoat.c').read_text()
def tables():
    ln=[[int(v) for v in row.split(',')] for row in re.findall(r'^\s*\{([\d, ]+)\}[,}]',SRC.split('cc_len[')[1].split('cc_base')[0],re.M)]
    base=[int(v) for v in re.search(r'cc_base\[[^\]]*\][^=]*=\{([\d,\s]+)\}',SRC).group(1).split(',')]
    return ln,base
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def chord(n,amp=.9):   # a loud chord burst
    return [amp*(math.sin(2*math.pi*110*i/FS)+.7*math.sin(2*math.pi*165*i/FS)+.5*math.sin(2*math.pi*220*i/FS))/2.2*(1 if i<FS//4 else 0) for i in range(n)]
def reference(x,sel,mix):
    """float64 model of the same network (no int16 ring), the pass/fail for clipping and port errors."""
    ln,base=tables();L=[v+1 for v in ln[sel]];buf=[[0.]*l for l in L];pos=[0]*16
    fb=[0.]*4;pm=0.;st=[0.]*4;out=[]
    def line(j,v):
        p=pos[j];buf[j][p]=v;p=0 if p+1>=L[j] else p+1;pos[j]=p;return buf[j][p]
    def h4(a):
        h=.5*sum(a);return [v-h for v in a]
    for xi in x:
        a=[line(j,xi+fb[j]) for j in range(4)];c=h4(a)
        a=[line(4+j,c[j]) for j in range(4)];c=h4(a)
        a=[line(8+j,c[j]) for j in range(4)];c=h4(a)
        a=[line(12+j,c[j]) for j in range(4)]
        mm=.75*a[0]+.25*pm;pm=a[0];a[0]=mm
        h=.5*sum(a);fb=[2/3*(v-h) for v in a];wet=2*h
        wet=max(-1.,min(1.,wet))
        st[0]=.767737114*st[0]+.000745005088*wet;st[1]=.767737114*st[1]+st[0];st[2]=.767737114*st[2]+st[1];st[3]=.767737114*st[3]+st[2]
        wet-=st[3];out.append(xi+mix*(wet-xi))
    return out
class ClearcoatTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/clearcoat_tests.dll' if os.name=='nt' else 'build/clearcoat_tests.so'),ROOT/'tests/new_effects_host.c')))
        c.ne_set.argtypes=[ct.c_uint,ct.c_float]
        for f in (c.ne_render,c.ne_render_clearcoat_block):f.argtypes=[ct.POINTER(ct.c_float),ct.POINTER(ct.c_float),ct.c_uint]
        c.ne_render_stereo.argtypes=[ct.POINTER(ct.c_float)]*3+[ct.c_uint];c.ne_stereo.argtypes=[ct.c_uint,ct.c_uint]
        c.lib_name.restype=ct.c_char_p;c.lib_bound.restype=ct.c_float;c.lib_parameter_name.restype=ct.c_char_p
    def tearDown(self):self.c.ne_stereo(0,1)
    def render(self,x,params=None,block=True):
        c=self.c;c.ne_reset(CLEARCOAT)
        for i,v in (params or {}).items():self.assertEqual(c.ne_set(i,v),1,(i,v))
        a=(ct.c_float*len(x))(*x);b=(ct.c_float*len(x))()
        (c.ne_render_clearcoat_block if block else c.ne_render)(a,b,len(x))
        y=list(b);self.assertTrue(all(math.isfinite(v) and abs(v)<=8.0 for v in y));return y
    def test_registry(self):
        c=self.c;self.assertEqual(c.lib_name(CLEARCOAT),b'CLEARCOAT');self.assertEqual(c.lib_parameter_count(CLEARCOAT),4)
        self.assertEqual([c.lib_parameter_name(CLEARCOAT,p) for p in range(4)],[b'SELECT',b'MIX',b'TAIL',b'QUALITY'])
        self.assertEqual([c.lib_bound(CLEARCOAT,p,2) for p in range(4)],[8.,35.,0.,0.])
        self.assertEqual([c.lib_bound(CLEARCOAT,p,1) for p in range(4)],[16.,100.,1.,1.])
        self.assertEqual(c.lib_workspace(CLEARCOAT),c.lib_workspace(TAPE))      # the delay ring, one delay per chain
        self.assertEqual(c.lib_category(CLEARCOAT),c.lib_category(RV6))         # REVERB
        self.assertEqual(c.lib_effect_count(),117)
    def test_catalog(self):
        d=json.loads((ROOT/'web/effects-48k.json').read_text());e=d['effects'][str(CLEARCOAT)]
        self.assertEqual(e['short'],'CLEARCOAT');self.assertEqual(e['name'],'CLEARCOAT ROOM')
        self.assertEqual([p['name'] for p in e['params']],['SELECT','MIX','TAIL','QUALITY'])
        self.assertEqual(len(e['params'][0]['labels']),17);self.assertEqual(e['params'][2]['labels'],['OFF','ON']);self.assertEqual(e['params'][3]['labels'],['STD','HQ'])
        self.assertIn(CLEARCOAT,d['picker'][3])
    def test_partition_fits_every_select(self):
        ln,base=tables();self.assertEqual(len(ln),17);self.assertEqual(len(base),17)
        for s,row in enumerate(ln):
            self.assertEqual(len(row),16)
            for j in range(16):self.assertLess(base[j]+row[j],base[j+1],(s,j))   # delay + 1 words per line, inside its slot
        self.assertLessEqual(base[16],22088)                                     # FROST_DELAY_WORDS
        self.assertEqual([max(r[j] for r in ln)+1 for j in range(16)],[base[j+1]-base[j] for j in range(16)])   # no slack, no overlap
    def test_std_partition_fits_every_select(self):
        ln,_=tables();bs=[int(v) for v in re.search(r'cc_bstd\[[^\]]*\][^=]*=\{([\d,\s]+)\}',SRC).group(1).split(',')]
        self.assertEqual(len(bs),17);self.assertLessEqual(bs[16],16384)           # one 0x3FFF-masked window, inside the ring
        for s,row in enumerate(ln):
            for j in range(16):
                d=max(2,(row[j]+1)>>1);self.assertLess(bs[j]+d,bs[j+1],(s,j))
        self.assertEqual([max(max(2,(r[j]+1)>>1) for r in ln)+1 for j in range(16)],[bs[j+1]-bs[j] for j in range(16)])
    def test_dry_while_the_ring_clears_then_reverb(self):
        x=[.3*math.sin(2*math.pi*220*i/FS) for i in range(FS)]
        y=self.render(x,{MIX:100.,QUALITY:1.})
        for i in range(CLEAR):self.assertAlmostEqual(y[i],0.,places=6)         # MIX 100 is all wet, and the ring is still clearing
        self.assertGreater(rms(y[FS//2:]),.01)
    def test_dry_at_mix_zero(self):
        x=[.2*math.sin(2*math.pi*440*i/FS) for i in range(8192)]
        f32=[struct.unpack('f',struct.pack('f',v))[0] for v in x]
        self.assertEqual(self.render(x,{MIX:0.}),f32)
    def test_block_entry_matches_the_sample_entry_exactly(self):
        x=[0.]*CLEAR+chord(30000)
        for q in (0,1):
            for sel in (0,8,16):
                p={SELECT:float(sel),MIX:70.,QUALITY:float(q)}
                self.assertEqual(self.render(x,p,True),self.render(x,p,False),(q,sel))
    def test_every_select_is_stable_on_loud_input_and_matches_the_float_model(self):
        """Impulse and loud chord into every room: finite, bounded, no int16 clipping (the float model has none),
        and the int16 ring only differs by its 1/8192 truncation."""
        imp=[0.]*CLEAR+[1.0]+[0.]*(FS//3)
        chd=[0.]*CLEAR+chord(FS//2,1.0)+[0.]*(FS//4)
        for q in (0,1):
          for sel in range(17):
            for x in (imp,chd):
                y=self.render(x,{SELECT:float(sel),MIX:100.,QUALITY:float(q)})
                self.assertLess(max(abs(v) for v in y),1.01,(q,sel))                  # the wet is clamped at 1.0
                self.assertGreater(rms(y[CLEAR:]),.001,(q,sel))
        for sel in (0,10,16):
            ref=reference(chd[CLEAR:],sel,1.0);y=self.render(chd,{SELECT:float(sel),MIX:100.,QUALITY:1.})[CLEAR:]
            self.assertLess(max(abs(u-v) for u,v in zip(y,ref)),.01,sel)
    def test_tail_dies_to_exact_zero_in_every_select(self):
        for q in (0,1):
          for sel in range(17):
            x=[0.]*CLEAR+chord(FS//4)+[0.]*(14*FS)
            y=self.render(x,{SELECT:float(sel),MIX:100.,QUALITY:float(q)})
            self.assertEqual(y[-FS:],[0.]*FS,(q,sel))
            self.assertGreater(rms(y[CLEAR+FS//4:CLEAR+FS//2]),1e-3,(q,sel))
    def test_no_dc(self):
        x=[0.]*CLEAR+[.5]*(FS//10)+[0.]*(14*FS)                                 # a DC step, then silence
        for q in (0.,1.):
            y=self.render(x,{SELECT:12.,MIX:100.,QUALITY:q})
            self.assertEqual(y[-FS:],[0.]*FS)                                       # nothing is left in the ring or the filters
    def test_longer_rooms_ring_longer(self):
        x=[0.]*CLEAR+chord(FS//4)+[0.]*(2*FS);seg=slice(CLEAR+FS//2,CLEAR+FS)
        for q in (0.,1.):
            small=rms(self.render(x,{SELECT:0.,MIX:100.,QUALITY:q})[seg]);big=rms(self.render(x,{SELECT:16.,MIX:100.,QUALITY:q})[seg])
            self.assertGreater(big,2*small,q)
    def test_std_is_the_same_room_at_half_the_rate(self):
        x=[0.]*CLEAR+chord(FS//4)+[0.]*FS;seg=slice(CLEAR,CLEAR+FS)
        for sel in (0,8,16):
            a=self.render(x,{SELECT:float(sel),MIX:100.,QUALITY:0.})[seg];b=self.render(x,{SELECT:float(sel),MIX:100.,QUALITY:1.})[seg]
            self.assertLess(abs(rms(a)/rms(b)-1.),.6,sel)                        # about the same level and length
            self.assertNotEqual(a,b)
    def test_select_change_fades_clears_and_comes_back(self):
      for change,newv in ((SELECT,15.),(QUALITY,1.)):
        c=self.c;c.ne_reset(CLEARCOAT);c.ne_set(SELECT,3.);c.ne_set(MIX,100.);c.ne_set(QUALITY,0.)
        n=4*FS;ch=44096                                                          # a block boundary near 1 s
        x=[0.]*n;x[CLEAR:CLEAR+FS//4]=chord(FS//4);x[ch+2000:ch+2000+FS//4]=chord(FS//4);out=[]
        for i in range(0,n,64):
            if i==ch:c.ne_set(change,newv)
            a=(ct.c_float*64)(*x[i:i+64]);b=(ct.c_float*64)();c.ne_render_clearcoat_block(a,b,64);out+=list(b)
        self.assertTrue(all(math.isfinite(v) and abs(v)<=1.01 for v in out))
        self.assertGreater(max(abs(v) for v in out[CLEAR:ch]),.01)              # room 3 sounded before
        self.assertEqual(max(abs(v) for v in out[ch+64:ch+64+1024]),0.)         # fade (64), then the clear (1,024): nothing
        self.assertGreater(rms(out[ch+2000+FS//4:ch+2000+FS//2]),.001)          # and the new room sounds
    def test_stereo_is_wide_and_sums_to_the_mono_output(self):
      for q in (0.,1.):
        c=self.c;x=[0.]*CLEAR+chord(FS//2,.5)+[0.]*FS
        p={SELECT:9.,MIX:60.,QUALITY:q}
        mono=self.render(x,p,False)
        c.ne_stereo(1,1);c.ne_reset(CLEARCOAT)
        for i,v in p.items():c.ne_set(i,v)
        a=(ct.c_float*len(x))(*x);l=(ct.c_float*len(x))();r=(ct.c_float*len(x))()
        c.ne_render_stereo(a,l,r,len(x));L,R=list(l),list(r)
        self.assertLess(max(abs(u+v-2*m) for u,v,m in zip(L,R,mono)),1e-6)       # L + R is the mono output, exactly
        tail=slice(int(.6*FS),int(1.2*FS))
        side=rms([u-v for u,v in zip(L[tail],R[tail])]);mid=rms([u+v for u,v in zip(L[tail],R[tail])])
        self.assertGreater(side,.2*mid)                       # wide, not a mono copy
        self.assertEqual(L[:CLEAR],R[:CLEAR])                  # nothing on the side while the ring clears
if __name__=='__main__':unittest.main()
