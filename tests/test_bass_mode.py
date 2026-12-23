"""INSTR (GTR / BASS): the trailing stepped parameter that voices guitar models for bass (effects/common/frost_bass.h).

GTR must stay bit for bit what the models were before INSTR existed: tests/fixtures/bass_mode_gtr.json holds the
sha256 of renders made with this file's harness (tests/bass_mode_host.c) on the tree before the change
(fx/bass-trio, 7f921d5), at the initial knobs and at 80 % of every range, through the sample entry and the block
entry in chunks of 64 and 7. BASS is checked for what a bass needs: for the drives a split with no notch at the
crossover, the low notes kept, less intermodulation and no jump in loudness; for the modulation a low E that the
sweep leaves steady in level and phase; for the compressors a detector that leaves the low notes out; for the
wahs and filters a sweep that starts lower with the low E kept; for all of them finite output with no offset and the same samples from
the block entry as from the sample entry."""
import ctypes as ct,hashlib,json,math,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
FS=48000;F=ct.POINTER(ct.c_float)
# type: (crossover Hz, output low-pass Hz or 0), as in each model's BASS constants
DRIVES={9:(160,0),10:(160,0),11:(160,0),12:(160,0),13:(170,0),15:(180,5000),16:(180,5000),43:(200,5000),
        56:(200,5000),62:(160,0),63:(200,5000),64:(200,5000),65:(200,5000),76:(200,5000),81:(200,5000),88:(160,0)}
# modulation: type -> crossover Hz (the models run on the highs above it; the lows pass clean)
MOD={6:120,21:100,22:120,23:150,24:150,25:130,26:150,41:120,52:120,106:150,107:150}
# compressors (SQUASH, OPTO) and filters (ENVWAH, CALIEQ, WAH, FILTRAMP); BLEND (30) has its bass voicing on PICKUP BASS
COMP=(29,83);FILT=(39,59,67,98);BLEND=30
INSTR_TYPES=sorted({**DRIVES,**MOD,**dict.fromkeys(COMP+FILT)})
EMPTY=255

def db(v):return 20*math.log10(max(v,1e-12))
def rms(x):return math.sqrt(sum(v*v for v in x)/max(1,len(x)))
def tone(y,f):
    """Amplitude of one frequency (Hann window)."""
    n=len(y);w=2*math.pi*f/FS;a=b=0.
    for i,v in enumerate(y):h=v*(1-math.cos(2*math.pi*i/n));a+=h*math.cos(w*i);b+=h*math.sin(w*i)
    return 2*math.hypot(a,b)/n
def sine(f,n,a):return [a*math.sin(2*math.pi*f*i/FS) for i in range(n)]
def composite(n,a=.1):
    """A bass chord's worth of partials: low E (41 Hz) and its octave, a mid and a high partial."""
    return [a*sum(math.sin(2*math.pi*f*i/FS) for f in (41,82,400,1500)) for i in range(n)]
def demod(y,f,win):
    """Complex amplitude of one frequency in consecutive windows of win seconds."""
    k=int(win*FS);w=2*math.pi*f/FS;out=[]
    for s0 in range(0,len(y)-k+1,k):
        a=b=0.
        for i in range(s0,s0+k):a+=y[i]*math.cos(w*i);b-=y[i]*math.sin(w*i)
        out.append(complex(2*a/k,2*b/k))
    return out
def gtr_signal(n):
    """The signal the golden hashes were made with (decaying bass and guitar partials, a quiet sweep)."""
    x=[]
    for i in range(n):
        t=i/FS;e=math.exp(-3*(t%0.375))
        x.append(0.25*e*(math.sin(2*math.pi*41.2*t)+0.5*math.sin(2*math.pi*82.4*t)+0.3*math.sin(2*math.pi*196*t)+0.2*math.sin(2*math.pi*659.3*t))
                 +0.02*math.sin(i*i*1e-7))
    return x

class BassModeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.c=ct.CDLL(str(build(ROOT/('build/bass_mode.dll' if os.name=='nt' else 'build/bass_mode.so'),ROOT/'tests/bass_mode_host.c',flags=['-DFROST_NO_TAILS'])))
        c.bm_render.argtypes=[ct.c_uint,F,ct.c_uint,F,F,ct.c_uint,ct.c_uint];c.bm_render.restype=ct.c_int
        c.bm_has_block.restype=ct.c_int;c.lib_bound.restype=ct.c_float
        c.lib_name.restype=c.lib_parameter_name.restype=ct.c_char_p
        c.bm_set_engage.argtypes=[ct.c_float];c.bm_continue.argtypes=c.bm_render.argtypes
    def params(self,t,instr=0.):
        n=self.c.lib_parameter_count(t);p=[self.c.lib_bound(t,j,2) for j in range(n)]
        if t in INSTR_TYPES:p[-1]=instr
        return p
    def render(self,t,x,p,chunk=None):
        if chunk is None:chunk=64 if self.c.bm_has_block(t) else 0
        n=len(x);a=(ct.c_float*n)(*x);y=(ct.c_float*n)();pp=(ct.c_float*10)(*p)
        self.assertEqual(self.c.bm_render(t,pp,len(p),a,y,n,chunk),1,(t,chunk));return y

    def test_instr_is_the_last_parameter_and_defaults_to_gtr(self):
        c=self.c;cat=json.loads((ROOT/'web/effects-48k.json').read_text())['effects']
        for t in INSTR_TYPES:
            n=c.lib_parameter_count(t);self.assertLessEqual(n,10,t)
            self.assertEqual(c.lib_parameter_name(t,n-1),b'INSTR',t)
            self.assertEqual([c.lib_bound(t,n-1,k) for k in range(3)],[0.,1.,0.],t)
            q=cat[str(t)]['params'][-1];self.assertEqual((q['name'],q['labels'],q['initial'],q['step']),('INSTR',['GTR','BASS'],0,1),t)

    def test_gtr_is_bit_identical_to_before(self):
        gold=json.loads((ROOT/'tests/fixtures/bass_mode_gtr.json').read_text())['types']
        n=FS*3//4;x=gtr_signal(n);a=(ct.c_float*n)(*x)
        for t,rows in gold.items():
            t=int(t);count=self.c.lib_parameter_count(t)
            for row in rows:
                p=row['params']+[0.]*(count-len(row['params']));pp=(ct.c_float*10)(*p)
                for key,want in row.items():
                    if key=='params':continue
                    y=(ct.c_float*n)();self.assertEqual(self.c.bm_render(t,pp,len(p),a,y,n,int(key[1:])),1)
                    self.assertEqual(hashlib.sha256(bytes(y)).hexdigest()[:24],want,(t,key,row['params']))

    def test_block_entry_matches_sample_entry_in_both_modes(self):
        n=FS//4;x=[v*(1+.5*math.sin(i*.0007)) for i,v in enumerate(gtr_signal(n))];c=self.c
        for t in INSTR_TYPES:
            for instr in (0.,1.):
                for p in (self.params(t,instr),[min(c.lib_bound(t,j,1),c.lib_bound(t,j,0)+.8*(c.lib_bound(t,j,1)-c.lib_bound(t,j,0))) for j in range(c.lib_parameter_count(t)-1)]+[instr]):
                    want=list(self.render(t,x,p,0))
                    if c.bm_has_block(t):
                        for chunk in (64,7,1):self.assertEqual(list(self.render(t,x,p,chunk)),want,(t,instr,chunk))

    def test_drives_split_without_a_notch(self):
        """A small sine swept across the crossover: in BASS no frequency between half and twice the crossover
        comes out more than 3 dB below the lower of the two ends of the sweep (the polarity of the sum is right)."""
        n=FS//2
        for t,(xo,_) in DRIVES.items():
            p=self.params(t,1.)
            def gain(f):return db(tone(list(self.render(t,sine(f,n,.05),p))[n//2:],f)/.05)
            ends=min(gain(45),gain(600))
            for f in (xo/2,xo/1.41,xo,xo*1.41,xo*2):self.assertGreater(gain(f),ends-3.,(t,f))

    def test_drives_keep_the_low_notes_and_cut_intermodulation(self):
        """Low E (41 Hz) with its octave and two higher partials: BASS keeps 41 Hz at least at the input level
        (LEVEL 50), cuts the 41 + 82 Hz difference product at 123 Hz by at least 8 dB against GTR, and changes
        the loudness by less than 3 dB."""
        n=FS//2;x=composite(n)
        for t in DRIVES:
            g=list(self.render(t,x,self.params(t,0.)))[n//2:];b=list(self.render(t,x,self.params(t,1.)))[n//2:]
            self.assertGreater(db(tone(b,41)/.1),-1.5,t)
            self.assertLess(db(tone(b,123)),db(tone(g,123))-8.,t)
            self.assertLess(abs(db(rms(b))-db(rms(g))),3.,t)

    def test_bass_output_is_finite_without_offset(self):
        """The composite repeats every second, so through a drive its mean over one second after the start is the
        offset alone ("hot": every 0..100 knob at its top). A modulation model sweeps slowly and does not repeat every second: a resonant flanger moves
        its one-second mean by about 1e-3 in GTR as in BASS without any offset, so its bound is 5e-3."""
        n=FS*3//2;x=composite(n,.25)
        for t in INSTR_TYPES:
            c=self.c;hot=[c.lib_bound(t,j,1) if j<c.lib_parameter_count(t)-1 and c.lib_bound(t,j,0)==0 and c.lib_bound(t,j,1)<=100 else self.params(t,1.)[j] for j in range(c.lib_parameter_count(t))];hot[-1]=1.
            for p in (self.params(t,1.),hot):
                y=list(self.render(t,x,p))
                self.assertTrue(all(map(math.isfinite,y)),t);self.assertLess(abs(sum(y[FS//2:FS//2+FS])/FS),5e-3 if t in MOD else 1e-3,(t,p))

    def test_modulation_keeps_low_e_steady(self):
        """Low E (41 Hz) alone through each modulation model over several LFO cycles (engaged, default knobs): in BASS
        its level moves by less than 2.5 dB and its phase by less than 25 degrees, where in GTR the phasers and the
        vibe notch it by up to 30 dB."""
        n=FS*6;x=sine(41.2,n,.2);self.c.bm_set_engage(1.)
        try:
            for t in MOD:
                z=demod(list(self.render(t,x,self.params(t,1.))),41.2,4/41.2)[6:]
                a=[abs(v) for v in z];self.assertLess(db(max(a)/min(a)),2.5,t)
                ph=[math.atan2(v.imag,v.real) for v in z];un=[ph[0]]
                for v in ph[1:]:un.append(v+2*math.pi*round((un[-1]-v)/(2*math.pi)))
                m=len(un);mi=(m-1)/2;mu=sum(un)/m   # least-squares line through the phases: the frequency offset of the windows
                slope=sum((i-mi)*(u-mu) for i,u in enumerate(un))/sum((i-mi)**2 for i in range(m));d=[u-slope*i for i,u in enumerate(un)]
                self.assertLess(math.degrees(max(d)-min(d)),25.,t)
        finally:self.c.bm_set_engage(0.)

    def test_modulation_keeps_the_dry_loudness(self):
        """The bass composite in BASS stays within 3 dB of the dry signal (the lows are no longer combed)."""
        n=FS;x=composite(n);dry=db(rms(x[n//2:]));self.c.bm_set_engage(1.)
        try:
            for t in MOD:self.assertLess(abs(db(rms(list(self.render(t,x,self.params(t,1.)))[n//2:]))-dry),3.,t)
        finally:self.c.bm_set_engage(0.)

    def gain(self,t,p,f,a=.05,n=FS):
        return db(tone(list(self.render(t,sine(f,n,a),p))[n//2:],f)/a)

    def test_compressors_leave_the_low_notes_out_of_the_detector(self):
        """Gain reduction (a loud sine against a quiet one): in GTR the same at 50 and 400 Hz; in BASS (and BLEND's
        PICKUP BASS) at least 1.5 dB less at 50 Hz than at 400 Hz, so a low note does not pump the rest."""
        def gr(t,p,f):return self.gain(t,p,f,.3)-self.gain(t,p,f,.01)
        for t in COMP+(BLEND,):
            for bass in (0,1):
                p=self.params(t,float(bass))
                if t==BLEND:p[4]=2. if bass else 0.
                d=gr(t,p,50)-gr(t,p,400)
                if bass:self.assertGreater(d,1.5,t)
                else:self.assertLess(abs(d),.5,t)

    def test_wahs_sweep_lower_and_keep_the_low_e(self):
        """WAH at the heel peaks under 120 Hz in BASS (350 Hz in GTR); WAH, ENVWAH at its floor and a held FILTRAMP
        WAH keep low E (41 Hz) no more than 14 dB down, where GTR loses 20 dB or more on the wahs."""
        p=self.params(67,1.);p[0]=0.
        self.assertGreater(max(self.gain(67,p,80),self.gain(67,p,100)),self.gain(67,p,350)+6.)
        self.assertGreater(self.gain(67,p,41),-14.)
        p[-1]=0.;self.assertLess(self.gain(67,p,41),-20.)
        p=self.params(39,1.);p[0]=0.;self.assertGreater(self.gain(39,p,41),-14.)
        p[-1]=0.;self.assertLess(self.gain(39,p,41),-20.)
        p=self.params(98,1.);p[0]=0.;p[3]=0.;n=FS;x=sine(41,n,.05)
        q=list(p);q[4]=0.;self.render(98,[0.]*2205,q)   # HOLD acts on its change: off first, then held
        q[4]=1.;a=(ct.c_float*n)(*x);y=(ct.c_float*n)();pp=(ct.c_float*10)(*q)
        self.assertEqual(self.c.bm_continue(98,pp,len(q),a,y,n,64),1)
        self.assertGreater(db(tone(list(y)[n//2:],41)/.05),-6.)

    def test_cali_eq_bass_bands(self):
        """CALIEQ in BASS: each slider at +12 dB, the others flat, gives +12 dB at its bass centre (50, 125, 400,
        1000, 4000 Hz)."""
        for i,f in enumerate((50,125,400,1000,4000)):
            p=self.params(59,1.);p[i]=12.
            self.assertAlmostEqual(self.gain(59,p,f,.05,FS//2),12.,delta=.5,msg=f)

    def test_old_presets_load_instr_as_gtr(self):
        """firmware/controller/preset_store.h: a SCREAM saved with its four values plays with INSTR 0 (GTR)."""
        s=ct.CDLL(str(build(ROOT/('build/bass_mode_store.dll' if os.name=='nt' else 'build/bass_mode_store.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_SLOT_COUNT=9u'])))
        s.ge_record_words.argtypes=[ct.POINTER(ct.c_uint8),ct.POINTER(ct.c_uint32)]
        values=[37.,62.,71.,1.];rec=bytearray(40+44*9);rec[:4]=bytes((0x46,0x50,3,9));rec[20]=9
        for i in range(9):rec[21+i]=i;rec[32+44*i]=EMPTY
        rec[32:36]=bytes((9,1,0,len(values)));struct.pack_into('<4f',rec,36,*values)
        w=(ct.c_uint32*400)();self.assertEqual(s.ge_record_words((ct.c_uint8*len(rec))(*rec),w),1)
        f=lambda k:struct.unpack('<f',struct.pack('<I',w[k]))[0]
        self.assertEqual(w[3],9);self.assertEqual([f(3+36+j) for j in range(3)]+[f(68+j) for j in range(3)],[37.,62.,71.,1.,0.,0.])

if __name__=='__main__':unittest.main()
