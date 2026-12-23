"""Effect code sizes for the website: what each effect takes of the pedal's effect memory (firmware.h FROST_OVL_POOL;
a chain over it is refused with CHAIN TOO BIG). They are known only after an ARM build, so this reads the module table
in a finished image and writes tools/overlay_bytes_48k.json; tools/export_effects.py copies it into web/effects-48k.json.
    python tools/overlay_bytes.py build/GP5_Frost_line_test.bin
"""
import json,re,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'firmware/dsp/firmware.h').read_text(encoding='utf-8')
block=re.search(r'#define FROST_OVL_MODULES\(M\)(?:[^\n]*\\\n)+[^\n]*',source).group(0)
names=re.findall(r'M\(\w+,(FROST_\w+),',block)
# 2026-12-20: the tail delays' ring parts follow every other module (firmware.h FROST_OVL_RING_MODULES)
ring_names=re.findall(r'M\(\w+,(FROST_\w+),',re.search(r'#define FROST_OVL_RING_MODULES\(M\)[^\n]*',source).group(0))
ids={}
for header in ('engine/metadata.h','engine/library.h'):
    for body in re.findall(r'enum[^{;]*\{([^}]*)\}',(ROOT/header).read_text(encoding='utf-8')):
        value=-1
        for item in re.sub(r'/\*.*?\*/','',body,flags=re.S).split(','):
            name,_,given=(x.strip() for x in item.partition('='))
            if not name:continue
            value=value+1 if not given else int(given.rstrip('u'),0) if re.fullmatch(r'\w*\d+u?',given) and given[0].isdigit() else ids.get(given)
            if value is None:break
            ids.setdefault(name,value)
types=[ids[n] for n in names];ring_types=[ids[n] for n in ring_names];image=Path(sys.argv[1]).read_bytes();row=struct.Struct('<IIII')
def rows(at):
    table={};ring={}
    for i,t in enumerate(types+ring_types):
        kind,start,end,_=row.unpack_from(image,at+i*row.size)
        if kind!=t or not 0<end-start<0x4000:return None
        (table if i<len(types) else ring)[t]=(end-start+7)&~7
    return table,ring
found=[]
for at in range(0,len(image)-row.size*(len(types)+len(ring_types)),4):
    if image[at]==types[0]&255:
        table=rows(at)
        if table:found.append(table)
if len(found)!=1:raise SystemExit(f'module table not found ({len(found)} matches): is this image built from this source?')
out=ROOT/'tools/overlay_bytes_48k.json'
pools={key:int(size.group(1)) for key,name in (('pool','POOL'),('pool2','POOL2')) if (size:=re.search(rf'#define FROST_OVL_{name} (\d+)u',source))}
out.write_text(json.dumps({**pools,'bytes':found[0][0],'ring':found[0][1]})+'\n',encoding='utf-8')   # ring: a tail delay's code beside an owner
print('wrote',out,len(types),'modules')
