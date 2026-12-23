"""Files on the pedal's controller flash over USB: presets and global settings (docs/Build%20Firmware.md).

OpenGP5 0.5 files (GP5F header) in run A (0x13F000..0x15FFFF, 33 sectors). USB commands (same wire as OpenGP5 0.5):
7E 05 read <=64 B, 7E 07 erase a sector, 7E 08 program <=56 B, 7E 0D who, 7E 0E files changed.
Writing never touches the app, the DSP or Valeton data. Regular Frost's amp models (firmware id 'FFCM') are only
copied: a backup holds them and restoring it puts them back.

  python pedal_files.py list
  python pedal_files.py presets
  python pedal_files.py rename 5 "Clean Lead"    (preset number 1..60)
  python pedal_files.py backup all.frostbackup / restore all.frostbackup

Writing files is a device write: run it only with the user's approval.
"""
import argparse,struct,sys,zlib
from pathlib import Path
MAGIC=0x46355047;AMP_FIRM=0x4d434646;PRESET_FIRM=0x54535046;HEADER=64;SECTOR=0x1000
BASE=0x13f000;SECTORS=33;END=BASE+SECTORS*SECTOR
# ---- GP5F files -------------------------------------------------------------
def header(seq,firm,name,data):
    raw=name.encode('ascii');assert len(raw)<32
    sectors=(HEADER+len(data)+SECTOR-1)//SECTOR
    h=struct.pack('<5IHH32s',MAGIC,seq,firm,len(data),zlib.crc32(data)&0xffffffff,sectors,0,raw)
    return h+struct.pack('<I',zlib.crc32(h)&0xffffffff)+b'\xff'*4
def parse_header(h,sector):
    """A valid header at `sector` (64 bytes) as a dict, else None (as the pedal reads it)."""
    if len(h)<HEADER:return None
    magic,seq,firm,length,crc,sectors,flags,name=struct.unpack_from('<5IHH32s',h)
    if magic!=MAGIC or zlib.crc32(h[:56])&0xffffffff!=struct.unpack_from('<I',h,56)[0]:return None
    if not sectors or sector+sectors>SECTORS or HEADER+length>sectors*SECTOR:return None
    return dict(sector=sector,seq=seq,firm=firm,length=length,crc=crc,sectors=sectors,name=name.split(b'\0')[0].decode('ascii','replace'))
def newest(files):
    """{(firm,name): header} keeping the highest sequence, as the pedal does."""
    out={}
    for f in files:
        k=(f['firm'],f['name'])
        if k not in out or f['seq']>out[k]['seq']:out[k]=f
    return out

def record_label(data):   # an amp model's or a cabinet's name
    return data[:16].split(b'\0')[0].decode('ascii','replace')

# ---- device ----------------------------------------------------------------
class Pedal:
    """7E 05/07/08/0D/0E through an `ask(payload)->reply payload` callable."""
    def __init__(self,ask,tries=3):
        # Every command here is safe to repeat (reads; erasing a sector; programming the
        # same bytes again clears no further bits), so a lost reply is simply asked again.
        def again(payload):
            for _ in range(tries):
                r=ask(payload)
                if r is not None:return r
            return None
        self.ask=again
    def who(self):
        r=self.ask([0x7e,0x0d])
        if not r or len(r)<7 or r[2]!=1:raise RuntimeError('the pedal does not answer 7E 0D (not a Frost build with stored files)')
        return tuple(r[3:6]),bytes(r[6:]).split(b'\0')[0].decode('ascii','replace')
    def storage(self):
        """Frost storage version: 2 = packed group files + presets (stage 2), 1 = single amp-NN files."""
        r=self.ask([0x7e,0x0d])
        if not r or len(r)<7:return 1
        e=r.index(0,6) if 0 in r[6:] else len(r)
        return r[e+1] if e+1<len(r) else 1
    def read(self,addr,n):
        out=bytearray()
        while len(out)<n:
            k=min(64,n-len(out));a=addr+len(out)
            r=self.ask([0x7e,0x05,*struct.pack('<I',a),k])
            if not r or len(r)!=3+k or r[2]!=1:raise RuntimeError('flash read failed at 0x%x'%a)
            out+=bytes(r[3:])
        return bytes(out)
    def erase(self,addr):
        r=self.ask([0x7e,0x07,*struct.pack('<I',addr)])
        if not r or len(r)<3 or r[2]!=1:raise RuntimeError('erase failed at 0x%x'%addr)
    def program(self,addr,data):
        assert len(data)%4==0
        for o in range(0,len(data),56):
            piece=data[o:o+56]
            if piece==b'\xff'*len(piece):continue
            r=self.ask([0x7e,0x08,*struct.pack('<I',addr+o),*piece])
            if not r or len(r)<3 or r[2]!=1:raise RuntimeError('program failed at 0x%x'%(addr+o))
    def changed(self):self.ask([0x7e,0x0e,*struct.pack('<I',PRESET_FIRM)])
    def files(self):
        out=[]
        for s in range(SECTORS):
            h=parse_header(self.read(BASE+s*SECTOR,HEADER),s)
            if h:out.append(h)
        return out

def open_pedal(stage=None):
    root=Path(__file__).resolve().parents[1]
    sys.path.insert(0,str(Path(stage)/'tools' if stage else root/'build/tools'))
    import gp5_link
    link=gp5_link.open_link()
    return Pedal(lambda payload:gp5_link.ask(link,list(payload),timeout=3.0))

def main():
    p=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--stage',help='staged build whose tools/ hold gp5_link.py');sub=p.add_subparsers(dest='cmd',required=True)
    sub.add_parser('list');sub.add_parser('presets')
    n=sub.add_parser('rename');n.add_argument('number',type=int);n.add_argument('name')
    b=sub.add_parser('backup');b.add_argument('file');b=sub.add_parser('restore');b.add_argument('file')
    args=p.parse_args();pedal=open_pedal(args.stage);version,who=pedal.who()
    if who!='frost':raise SystemExit('the pedal runs %r, not Frost'%who)
    if pedal.storage()<2:raise SystemExit('this firmware has no presets yet (needs Frost 31u or later)')
    import frost_store
    st=frost_store.Store(pedal)
    if args.cmd=='list':
        files=pedal.files()
        for f in sorted(files,key=lambda f:f['name']):print('%-8s sector %2d  %d bytes'%(f['name'],f['sector'],f['length']))
        print('%d of %d sectors used'%(sum(f['sectors'] for f in files),SECTORS))
    elif args.cmd=='presets':
        ps=st.presets()
        for i in sorted(ps):print('%02d  %s'%(i+1,ps[i]))
        print('%d of %d presets used'%(len(ps),frost_store.PRESETS))
    elif args.cmd=='rename':st.preset_rename(args.number-1,args.name);print('renamed')
    elif args.cmd=='backup':Path(args.file).write_text(st.backup());print('wrote',args.file)
    elif args.cmd=='restore':st.restore(Path(args.file).read_text(),print);print('restored')

if __name__=='__main__':main()
