"""The amp model records of regular Frost (400 bytes, 44.1 kHz), which the website still writes for it, and a stand-in
for such a pedal's flash and USB file commands."""
import math,struct,zlib
import pedal_files as F
NAME=16;SOS=4;AA=20
MODEL_BYTES=3*4+3*SOS*5*4+9*4+3*4+AA*4      # 380
RECORD_BYTES=NAME+MODEL_BYTES+4              # 400
def pack_model(m):
    """m: dict with pre/mid/post lists of [b0,b1,b2,a1,a2], gain, Ap/An/Kp/Kn [2], env_a, env_k[2], aa[20]."""
    out=struct.pack('<3I',len(m['pre']),len(m['mid']),len(m['post']))
    for key in ('pre','mid','post'):
        secs=list(m[key]);assert len(secs)<=SOS,(key,len(secs))
        for s in secs+[[0.0]*5]*(SOS-len(secs)):out+=struct.pack('<5f',*s)
    out+=struct.pack('<9f',m['gain'],m['Ap'][0],m['Ap'][1],m['An'][0],m['An'][1],m['Kp'][0],m['Kp'][1],m['Kn'][0],m['Kn'][1])
    out+=struct.pack('<3f',m['env_a'],m['env_k'][0],m['env_k'][1])
    aa=list(m['aa']);assert len(aa)==AA;out+=struct.pack('<%df'%AA,*aa)
    assert len(out)==MODEL_BYTES;return out
def pack_record(name,m):
    n=name.encode('ascii','replace')[:NAME-1];body=n+b'\0'*(NAME-len(n))+pack_model(m)
    return body+struct.pack('<I',zlib.crc32(body)&0xffffffff)
def sinc_aa(n=20,cut=0.45):
    """Hamming-windowed sinc, same family as scipy firwin (symmetric)."""
    m=(n-1)/2;h=[]
    for k in range(n):
        t=k-m;s=2*cut if t==0 else math.sin(2*math.pi*cut*t)/(math.pi*t)
        h.append(s*(0.54-0.46*math.cos(2*math.pi*k/(n-1))))
    g=sum(h);return [v/g for v in h]
def model(gain=1.0,drive=4.0,tilt=0.0):
    ident=[1.0,0.0,0.0,0.0,0.0];lp=[0.2+tilt,0.2,0.0,-0.6,0.0]
    return dict(pre=[ident],mid=[ident],post=[lp],gain=gain,Ap=[0.8,0.8],An=[0.7,0.7],Kp=[drive,drive],Kn=[drive,drive],
                env_a=0.01,env_k=[0.1,0.0],aa=sinc_aa())
def patched(record,*changes):
    """record with (offset, struct format, value) changes and a fresh CRC."""
    b=bytearray(record)
    for o,f,v in changes:struct.pack_into(f,b,o,v)
    b[396:]=struct.pack('<I',zlib.crc32(bytes(b[:396]))&0xffffffff);return bytes(b)
# Record offsets (fcm_iir.h FcmiModel after the 16-byte name): counts 16/20/24;
# biquads b0 b1 b2 a1 a2 at 28 + 80*cascade + 20*section; gain 268; Ap 272;
# An 280; Kp 288; Kn 296; env_a 304; env_k 308; aa 316.
def sos(cascade,section,field):return 28+80*cascade+20*section+4*field
NAN,INF=float('nan'),float('inf')
def crafted():
    """(name, record, usable) around the value rules of regular Frost's DSP."""
    good=pack_record('V',model())   # pre/mid 1 section, post 1 section
    post_a1,post_a2=sos(2,0,3),sos(2,0,4)
    return [
        ('converter-like model',good,True),
        ('pole radius 0.999',patched(good,(post_a1,'<f',0.0),(post_a2,'<f',0.998)),True),
        ('envelope rate 0 and 1',patched(good,(304,'<f',1.0)),True),
        ('zero saturation shape',patched(good,(272,'<f',0.0),(288,'<f',0.0)),True),
        ('unstable unused section',patched(good,(sos(2,3,4),'<f',1.5)),True),
        ('a2 = 1 (pole on the circle)',patched(good,(post_a2,'<f',1.0)),False),
        ('a2 = -1',patched(good,(post_a2,'<f',-1.0)),False),
        ('real pole outside (a1 = 1.6, a2 = 0.5)',patched(good,(post_a1,'<f',1.6),(post_a2,'<f',0.5)),False),
        ('real pole outside (a1 = -1.6, a2 = 0.5)',patched(good,(post_a1,'<f',-1.6),(post_a2,'<f',0.5)),False),
        ('NaN pole',patched(good,(post_a1,'<f',NAN)),False),
        ('NaN in an unused section',patched(good,(sos(0,3,0),'<f',NAN)),False),
        ('infinite gain',patched(good,(268,'<f',INF)),False),
        ('NaN anti-alias tap',patched(good,(316+4*19,'<f',NAN)),False),
        ('NaN envelope gain',patched(good,(312,'<f',NAN)),False),
        ('negative Kp',patched(good,(288,'<f',-0.5)),False),
        ('negative An',patched(good,(284,'<f',-0.1)),False),
        ('negative Kn',patched(good,(300,'<f',-1.0)),False),
        ('NaN Ap',patched(good,(276,'<f',NAN)),False),
        ('envelope rate above 1',patched(good,(304,'<f',1.5)),False),
        ('negative envelope rate',patched(good,(304,'<f',-0.01)),False),
        ('five post sections',patched(good,(24,'<I',5)),False),
        ('huge pre count',patched(good,(16,'<I',0xffffffff)),False),
    ]
def words(record):return struct.unpack('<100I',record)
def crc_of(record):return struct.unpack_from('<I',record,396)[0]

class OldPedal:
    """Regular Frost (storage 4) as the computer sees it: 7E 05 read, 07 erase, 08 program, 0D who, 0E changed."""
    def __init__(self):self.flash=bytearray(b'\xff'*(F.END-F.BASE));self.asked=[]
    def host(self,q):
        q=bytes(q);self.asked.append(q[:2]);head=q[:2]
        a=struct.unpack_from('<I',q,2)[0]-F.BASE if len(q)>=6 else 0
        if q[1]==0x0d:return head+bytes([1,0,2,1])+b'frost\0'+bytes([4])
        if q[1]==0x0e:return head+b'\1'
        n={5:q[6] if len(q)==7 else 0,7:F.SECTOR,8:len(q)-6}.get(q[1])
        if n is None:return None                       # the live editor's commands: not here
        if not n or not 0<=a<=len(self.flash)-n:return head+b'\0'
        if q[1]==5:return head+b'\1'+bytes(self.flash[a:a+n])
        if q[1]==7:
            if a%F.SECTOR:return head+b'\0'
            self.flash[a:a+n]=b'\xff'*n
        else:
            if n%4 or a%4 or n>56:return head+b'\0'
            for i in range(n):self.flash[a+i]&=q[6+i]
        return head+b'\1'
    def pedal(self):return F.Pedal(self.host)
    def put(self,sector,firm,name,data,seq=1):
        a=sector*F.SECTOR;h=F.header(seq,firm,name,bytes(data));self.flash[a:a+F.SECTOR]=b'\xff'*F.SECTOR
        self.flash[a:a+60]=h[:60];self.flash[a+F.HEADER:a+F.HEADER+len(data)]=data
    def legacy_amp(self,index,record):
        """One amp-NN file of its own, as before the packed groups."""
        self.put(self.free(),F.AMP_FIRM,'amp-%02d'%index,record)
    def free(self):
        used={s for f in self.pedal().files() for s in range(f['sector'],f['sector']+f['sectors'])}
        return next(s for s in range(F.SECTORS) if s not in used)
    def file(self,firm,name):
        """The data of the newest copy that is whole, as the pedal finds it."""
        best=None
        for f in self.pedal().files():
            d=bytes(self.flash[f['sector']*F.SECTOR+F.HEADER:][:f['length']])
            if (f['firm'],f['name'])==(firm,name) and zlib.crc32(d)&0xffffffff==f['crc'] and (not best or f['seq']>best[0]):best=(f['seq'],d)
        return best and best[1]
    def amp(self,index):
        """The name the pedal shows for MODEL index: the packed group first, then a file of its own; None: the built-in amp."""
        group=self.file(F.AMP_FIRM,'amp-%d'%(index//10));records=[group[index%10*RECORD_BYTES:][:RECORD_BYTES] if group else b'',self.file(F.AMP_FIRM,'amp-%02d'%index) or b'']
        for r in records:
            if len(r)==RECORD_BYTES and zlib.crc32(r[:-4])&0xffffffff==struct.unpack('<I',r[-4:])[0]:return F.record_label(r)
        return None
    def save(self,index,record):
        """A preset saved on the pedal: nine to a file, a new copy, then the older one goes."""
        name='psx-%d'%(index//9);old=[f for f in self.pedal().files() if f['name']==name];d=bytearray(self.file(F.PRESET_FIRM,name) or bytes(9*436))
        d[index%9*436:(index%9+1)*436]=record;self.put(self.free(),F.PRESET_FIRM,name,d,max([f['seq'] for f in old]+[0])+1)
        for f in old:self.flash[f['sector']*F.SECTOR:(f['sector']+1)*F.SECTOR]=b'\xff'*F.SECTOR

def old_preset(name,gain=1.0,slots=9):
    """A preset record of regular Frost (version 3, 436 bytes): a clean boost first, the rest empty."""
    r=bytearray(436);r[:4]=bytes([0x46,0x50,3,slots]);n=name.encode()[:16];r[4:4+len(n)]=n
    r[21:21+slots]=bytes(range(slots))
    for s in range(slots):r[32+44*s]=255
    r[32:36]=bytes([0,1,0,1]);struct.pack_into('<f',r,36,gain);r[428:432]=b'\xff'*4
    struct.pack_into('<I',r,432,zlib.crc32(bytes(r[:432]))&0xffffffff);return bytes(r)
