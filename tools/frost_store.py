"""Stage 2 storage on the pedal (docs/Build%20Firmware.md), Python twin of web/store.js.

One-sector GROUP files in controller flash area A, rewritten copy-on-write
like the firmware (firmware/controller/preset_store.h): new copy into a free
sector, data, read back, header last, then EVERY older copy erased.
  AMP models: firmware FFCM, amp-0..amp-6, 10 x 400-byte records (MODEL 0..63), regular Frost only:
              kept in a backup and put back by a restore
  presets:    firmware FPST, six-slot pedals (storage 2): pst-0..pst-3, 15 x 264-byte records (1..60);
              nine-slot pedals: storage 3 psn-* (8 parameters), storage 4 psx-* (10); 42 IR slots
Legacy single amp-NN files (Frost 31s/31t3) are migrated into the groups.
Every write is a device write: run it only with the user's approval.
"""
import base64,datetime,json,struct,zlib
import pedal_files as F
GROUPS={'amp':dict(firm=0x4d434646,prefix='amp-',files=7,slots=10,size=400),
        'pst':dict(firm=0x54535046,prefix='pst-',files=4,slots=15,size=264)}
PRESETS=60
def layout(storage):
    """File layout for the pedal's storage version: 2 six slots / 63 IR slots, 3 nine slots / 42."""
    nine=storage>=3
    return dict(storage=storage,slots=9 if nine else 6,ir_slots=42 if nine else 63,
                groups={'amp':GROUPS['amp'],'pst':dict(firm=GROUPS['pst']['firm'],prefix='psx-',files=7,slots=9,size=436) if storage>=4 else dict(firm=GROUPS['pst']['firm'],prefix='psn-',files=6,slots=11,size=364) if nine else GROUPS['pst']})
def _ok(b,size):return len(b)==size and zlib.crc32(b[:size-4])&0xffffffff==struct.unpack_from('<I',b,size-4)[0]
# Records (firmware/controller/preset_store.h): v1 six slots, 264 B, CTL @27, IR refs @248;
# v2 N (7..9) slots, 40+36N B, CTL u16 @30, IR refs @32+36N.
def _stride(r):return 44 if r[2]>=3 else 36
def record_slots(r):return r[3] if r[2]>=2 else 6
def _size(r):return 40+_stride(r)*r[3] if r[2]>=2 else 264
def _refs(r):return 32+_stride(r)*r[3] if r[2]>=2 else 248
def _ctl(r):return r[30]|r[31]<<8 if r[2]>=2 else r[27]
def _seal(r):struct.pack_into('<I',r,len(r)-4,zlib.crc32(bytes(r[:-4]))&0xffffffff);return bytes(r)
def is_preset(r):return len(r)>=4 and r[:2]==b'FP' and (r[2]==1 or (r[2] in (2,3,4) and 6<r[3]<=9)) and len(r)==_size(r) and _ok(r,len(r))
def preset_name(r):return r[4:20].split(b'\0')[0].decode('ascii','replace')
def rename_preset(r,name):
    if not is_preset(r):raise ValueError('not a Frost preset')
    n=name.encode('ascii','replace')[:16];r=bytearray(r);r[4:20]=n+b'\0'*(16-len(n))
    return _seal(r)
def convert_preset(r,slots,parameters=8,storage=4):
    """r as a record for a pedal with `slots` (6 or 9) slots; blocks 7..9 must be empty to go to six."""
    if not is_preset(r):raise ValueError('not a Frost preset')
    src=record_slots(r)
    if r[2]==4:                                    # native NAM (storage 5): its captures and cabs are not regular Frost's
        if storage<5:raise ValueError('this preset was saved by the version with native NAM; the pedal runs regular Frost')
        return bytes(r)
    stride=44 if parameters>8 else 36;src_stride=_stride(r)
    if src==slots and stride==src_stride:return bytes(r)
    if any(r[32+src_stride*s]!=255 for s in range(6,src)) and slots<src:raise ValueError('this preset uses blocks 7 to 9; the pedal has six blocks')
    out=bytearray(264 if slots==6 else 40+stride*slots);ir=42 if slots>6 else 63
    out[0:4]=bytes([0x46,0x50,(3 if parameters>8 else 2) if slots>6 else 1,slots if slots>6 else 0]);out[4:20]=r[4:20];out[20]=min(r[20],slots)
    order=[s for s in r[21:21+src] if s<slots]+list(range(src,slots));out[21:21+slots]=bytes(order[:slots])
    for s in range(slots):
        dst=32+stride*s;at=32+src_stride*s
        if s<src:
            if r[at+3]>(stride-4)//4:raise ValueError('this preset needs ten parameters; update the pedal firmware')
            n=min(stride,src_stride);out[dst:dst+n]=r[at:at+n]
        else:out[dst]=255
    at=32+stride*slots if slots>6 else 248
    for b in range(2):
        ref=struct.unpack_from('<H',r,_refs(r)+2*b)[0];struct.pack_into('<H',out,at+2*b,ref if ref<ir else 0xffff)
    ctl=_ctl(r)&((1<<slots)-1)
    if slots>6:struct.pack_into('<H',out,30,ctl)
    else:out[27]=ctl&63
    return _seal(out)
class Store:
    def __init__(self,pedal,storage=None):   # a pedal_files.Pedal; storage: its who() storage version
        self.p=pedal;self.layout=layout(storage if storage is not None else pedal.storage());self.slots=self.layout['slots']
    def group(self,kind):return self.layout['groups'][kind]
    def newest(self,files,firm,name):
        best=None
        for h in files:
            if h['firm']==firm and h['name']==name and (best is None or h['seq']>best['seq']):best=h
        return best
    def read_group(self,kind,g,files=None):
        G=self.group(kind);h=self.newest(files if files is not None else self.p.files(),G['firm'],G['prefix']+str(g));n=G['slots']*G['size']
        if not h or h['length']!=n:return None
        d=self.p.read(F.BASE+h['sector']*F.SECTOR+F.HEADER,n)
        return d if zlib.crc32(d)&0xffffffff==h['crc'] else None
    def write_group(self,kind,g,data,say=lambda *_:None):
        G=self.group(kind);name=G['prefix']+str(g);files=self.p.files();others=[h for h in files if h['firm']==G['firm'] and h['name']==name]
        if data and any(data):
            covered={s for h in files for s in range(h['sector'],h['sector']+h['sectors'])}
            free=next((s for s in range(F.SECTORS) if s not in covered),None)
            if free is None:raise RuntimeError('storage full: all 33 places are used')
            seq=max([h['seq'] for h in files]+[0])+1;addr=F.BASE+free*F.SECTOR;say('writing '+name)
            self.p.erase(addr);self.p.program(addr+F.HEADER,bytes(data))
            if self.p.read(addr+F.HEADER,len(data))!=bytes(data):raise RuntimeError('read-back failed; the old copy is untouched')
            self.p.program(addr,F.header(seq,G['firm'],name,bytes(data))[:60])
            if F.parse_header(self.p.read(addr,64),free) is None:raise RuntimeError('header read-back failed')
        for h in others:self.p.erase(F.BASE+h['sector']*F.SECTOR)
        self.p.changed()
    def slot(self,kind,i,files=None):
        G=self.group(kind);d=self.read_group(kind,i//G['slots'],files)
        if d is None:return None
        r=d[(i%G['slots'])*G['size']:(i%G['slots']+1)*G['size']];return r if _ok(r,G['size']) else None
    def put_slot(self,kind,i,rec,say=lambda *_:None):
        G=self.group(kind);g=i//G['slots'];o=(i%G['slots'])*G['size']
        d=bytearray(self.read_group(kind,g) or bytes(G['slots']*G['size']))
        d[o:o+G['size']]=rec if rec else bytes(G['size']);self.write_group(kind,g,bytes(d),say)
    def _legacy_amps(self,files):
        """Legacy amp-NN files folded into their packed amp-G groups, in memory only: (groups, legacy, count)."""
        legacy=[h for h in files if h['firm']==F.AMP_FIRM and len(h['name'])==6 and h['name'][:4]=='amp-' and h['name'][4:].isdigit()]
        best={};groups={}
        for h in legacy:
            if h['name'] not in best or h['seq']>best[h['name']]['seq']:best[h['name']]=h
        for h in best.values():
            i=int(h['name'][4:]);g=i//10;rec=self.p.read(F.BASE+h['sector']*F.SECTOR+F.HEADER,400)
            if h['length']!=400 or not _ok(rec,400):continue
            if g not in groups:groups[g]=bytearray(self.read_group('amp',g,files) or bytes(4000))
            if not _ok(bytes(groups[g][(i%10)*400:(i%10+1)*400]),400):groups[g][(i%10)*400:(i%10+1)*400]=rec
        return groups,legacy,len(best)
    def migrate(self,say=lambda *_:None):
        files=self.p.files();groups,legacy,n=self._legacy_amps(files)
        if not legacy:return 0
        for g,d in groups.items():say('moving AMP models into amp-%d'%g);self.write_group('amp',g,bytes(d))
        for h in legacy:self.p.erase(F.BASE+h['sector']*F.SECTOR)
        self.p.changed();return n
    def amps(self):
        files=self.p.files();out={}
        for g in range(GROUPS['amp']['files']):
            d=self.read_group('amp',g,files)
            if d is None:continue
            for s in range(10):
                r=d[s*400:s*400+400]
                if _ok(r,400):out[g*10+s]=F.record_label(r)
        return out
    def presets(self):
        files=self.p.files();out={};G=self.group('pst')
        for g in range(G['files']):
            d=self.read_group('pst',g,files)
            if d is None:continue
            for s in range(G['slots']):
                r=d[s*G['size']:(s+1)*G['size']]
                if is_preset(r) and g*G['slots']+s<PRESETS:out[g*G['slots']+s]=preset_name(r)
        return out
    def preset_rename(self,i,name):
        r=self.slot('pst',i)
        if r is None:raise ValueError('empty preset')
        self.put_slot('pst',i,convert_preset(rename_preset(r,name),self.slots,10 if self.layout['storage']>=4 else 8,self.layout['storage']))
    def preset_delete(self,i):self.put_slot('pst',i,None)
    def backup(self):
        files=self.p.files();out=[];amps,_,_=self._legacy_amps(files)   # read-only: legacy AMP files are folded in memory, never moved
        for kind in GROUPS:
            for g in range(self.group(kind)['files']):
                d=bytes(amps[g]) if kind=='amp' and g in amps else self.read_group(kind,g,files)
                if d is not None:out.append(dict(kind=kind,g=g,data=base64.b64encode(d).decode()))
        return json.dumps(dict(format='frost-backup',version=1,storage=self.layout['storage'],created=datetime.datetime.now(datetime.timezone.utc).isoformat(),files=out),indent=1)
    def restore(self,text,say=lambda *_:None):
        j=json.loads(text)
        if j.get('format')!='frost-backup' or j.get('version')!=1:raise ValueError('not a Frost backup file')
        want={};source=layout(j.get('storage',2));presets={}
        for f in j['files']:
            G=source['groups'][f['kind']];d=base64.b64decode(f['data'])
            if not 0<=f['g']<G['files'] or len(d)!=G['slots']*G['size']:raise ValueError('bad backup entry')
            if f['kind']=='pst':
                for s in range(G['slots']):
                    r=d[s*G['size']:(s+1)*G['size']]
                    if is_preset(r):presets[f['g']*G['slots']+s]=r
            else:want[(f['kind'],f['g'])]=d
        P=self.group('pst')
        for i,r in presets.items():                  # into this pedal's layout (six-slot backup onto nine slots)
            if i>=PRESETS:continue
            g=i//P['slots'];buf=want.setdefault(('pst',g),bytearray(P['slots']*P['size']))
            if not isinstance(buf,bytearray):buf=want[('pst',g)]=bytearray(buf)
            buf[(i%P['slots'])*P['size']:(i%P['slots']+1)*P['size']]=convert_preset(r,self.slots,10 if self.layout['storage']>=4 else 8,self.layout['storage'])
        self.migrate()
        for kind in GROUPS:
            G=self.group(kind)
            for g in range(G['files']):
                d=want.get((kind,g));say('restoring %s%d'%(G['prefix'],g));self.write_group(kind,g,bytes(d) if d is not None else None)
