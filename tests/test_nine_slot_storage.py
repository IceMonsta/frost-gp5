"""Preset storage across chain lengths (docs/Build%20Firmware.md): the real controller and DSP code built
for six slots and for nine. The nine-slot build leaves presets of an older storage alone and refuses to save
until regular Frost has converted them. A record of the six-slot firmware converts to today's record alike in
the firmware, tools/frost_store.py and web/store.js, with slots 7..9 EMPTY."""
import ctypes as ct,json,os,shutil,struct,subprocess,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
import frost_store as S
SCREAM,UK800,IR,DIGI,SPACE,GATE,HLPF=9,49,3,17,19,1,37
EMPTY=255
def load(name,flags=()):
    c=ct.CDLL(str(build(ROOT/('build/%s%s'%(name,'.dll' if os.name=='nt' else '.so')),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=flags)))
    c.ge_host.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint,ct.POINTER(ct.c_uint8)];c.ge_store_name.restype=ct.c_char_p
    c.ge_files_get.argtypes=[ct.POINTER(ct.c_uint8)];c.ge_files_set.argtypes=[ct.POINTER(ct.c_uint8)]
    c.ge_preset_record.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint8)];c.ge_actual_value.restype=ct.c_float
    return c
class NineSlotStorageTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.six=load('storage6',flags=['-DFROST_SLOT_COUNT=6u']);cls.nine=load('storage9',flags=['-DFROST_SLOT_COUNT=9u'])
    def settle(self,c,n=400):
        for _ in range(n):
            c.ge_pump(1);c.ge_tick_draw()
            if c.ge_ready():return
        self.fail('controller did not settle')
    def pump(self,c,n=400):
        for _ in range(n):c.ge_pump(1);c.ge_tick_draw()   # the main loop (fw_draw) runs the storage upgrade
    def host(self,c,q):
        a=(ct.c_uint8*len(q))(*q);o=(ct.c_uint8*100)();n=c.ge_host(a,len(q),o);return bytes(o[:n]) if n else None
    def chain(self,c,slots):
        return [c.ge_actual_type(i) for i in range(slots)],[c.ge_order(i) for i in range(slots)]
    def six_slot_flash(self):
        """Six-slot firmware: three named presets, one with CTL, and IR groups 0, 13, 14 and 20."""
        c=self.six;c.ge_init();self.settle(c);self.assertEqual(c.ge_slot_count(),6)
        for s,t in enumerate((GATE,SCREAM,UK800,IR,DIGI,SPACE)):self.assertEqual(c.ge_type_change(s,t),1);self.settle(c)
        c.ge_set_ctl_mask(0b100010)
        for i,name in ((0,b'FIRST'),(14,b'LAST OF FILE 0'),(59,b'NUMBER 60')):
            self.assertEqual(self.host(c,[0x7e,0x20,i,*name])[2],1);self.settle(c);self.pump(c,50)
            self.assertEqual(c.ge_store_name(i),name)
        for g in (0,13,14,20):self.assertEqual(c.ge_make_ir_group(g),1)
        for g in range(4):self.assertEqual(c.ge_file_exists(0,g),g==0 or g==3,g)   # pst-0 (0, 14) and pst-3 (59)
        size=c.ge_files_size();image=(ct.c_uint8*size)();c.ge_files_get(image);return image,self.chain(c,6)
    def test_older_storage_is_left_alone_and_saving_refused(self):
        image,chain6=self.six_slot_flash()
        c=self.nine;c.ge_init();c.ge_files_set(image);c.ge_reboot();self.pump(c,2000);self.settle(c)
        self.assertEqual((c.ge_slot_count(),c.ge_ir_slots()),(9,42))
        self.host(c,[0x7e,0x20,30,*b'NINE']);self.settle(c);self.pump(c,200)
        self.assertEqual((c.ge_store_name(30),c.ge_store_preset(30)),(b'',0))              # refused
        self.assertEqual([c.ge_file_exists(0,g) for g in range(4)],[1,0,0,1])
        self.assertFalse(any(c.ge_file_exists(0,200+g) for g in range(7)))
        self.assertEqual([c.ge_file_exists(1,g) for g in (0,13,14,20)],[1,1,1,1])
        c.ge_files_get(image);six=self.six;six.ge_init();six.ge_files_set(image);six.ge_reboot();self.settle(six)
        for i,name in ((0,b'FIRST'),(14,b'LAST OF FILE 0'),(59,b'NUMBER 60')):self.assertEqual(six.ge_store_name(i),name)
        self.assertEqual(six.ge_flash_load(14),1);self.pump(six,600);self.settle(six)
        self.assertEqual(self.chain(six,6),chain6)
    def test_firmware_python_and_website_convert_presets_alike(self):
        """The firmware's own conversion, tools/frost_store.py and web/store.js turn the same
        six-slot record into the same nine-slot record, and back again."""
        image,_=self.six_slot_flash();six=self.six;old=[]
        for i in (0,14,59):b=(ct.c_uint8*512)();n=six.ge_preset_record(i,b);old.append(bytes(b[:n]))
        c=self.nine;new=[]
        for a in old:b=(ct.c_uint8*512)();self.assertEqual(c.ge_convert_record((ct.c_uint8*len(a))(*a),b),1);new.append(bytes(b[:436]))
        for a,b in zip(old,new):
            self.assertEqual((len(a),len(b)),(264,436))
            v3=S.convert_preset(a,9,10);self.assertEqual(S.convert_preset(v3,6),a)          # the tools write version 3
            v4=bytearray(v3);v4[2]=4;self.assertEqual(S._seal(v4),b)                       # the pedal saves the same as version 4
            r=(ct.c_uint8*512)();self.assertEqual(c.ge_convert_record((ct.c_uint8*436)(*v3),r),1);self.assertEqual(bytes(r[:436]),b)
        new=[S.convert_preset(a,9,10) for a in old]
        busy=bytearray(new[0]);busy[32+44*7]=GATE;busy=S._seal(busy)                   # block 8 in use
        with self.assertRaises(ValueError):S.convert_preset(busy,6)
        node=shutil.which('node')
        if not node:self.skipTest('Node.js not installed: website half not checked')
        jobs=[[a.hex(),9,10] for a in old]+[[b.hex(),6] for b in new]+[[busy.hex(),6]]
        out=json.loads(subprocess.run([node,str(ROOT/'tests/js/preset_convert.mjs'),json.dumps(jobs)],capture_output=True,text=True,check=True).stdout)
        self.assertEqual(out[:3],[b.hex() for b in new]);self.assertEqual(out[3:6],[a.hex() for a in old])
        self.assertTrue(out[6].startswith('error: '))
    def test_merged_blocks_keep_their_sound(self):
        """Presets saved before GAIN+BOOST and HPF+LPF were merged: the stored float32 values carry over
        (a linear GAIN as dB), and today's records load unchanged."""
        c=self.nine;c.ge_init();c.ge_record_words.argtypes=[ct.POINTER(ct.c_uint8),ct.POINTER(ct.c_uint32)]
        def load_block(kind,values,version=3):
            stride=44 if version==3 else 36;rec=bytearray(40+stride*9);rec[:4]=bytes((0x46,0x50,version,9));rec[20]=9
            for i in range(9):rec[21+i]=i;rec[32+stride*i]=EMPTY
            rec[32:36]=bytes((kind,1,0,len(values)));struct.pack_into('<%df'%len(values),rec,36,*values)
            w=(ct.c_uint32*400)();self.assertEqual(c.ge_record_words((ct.c_uint8*len(rec))(*rec),w),1)
            f=lambda k:struct.unpack('<f',struct.pack('<I',w[k]))[0]
            return w[3],[f(3+9*4+j) for j in range(3)]+[f(5+9*4+27+j) for j in range(3)]
        for version in (2,3):
            for kind,old,want,new in (
                    (0,[1.],0,[0.,0.]),(0,[2.],0,[6.0206,0.]),(0,[.5],0,[-6.0206,0.]),(0,[4.],0,[12.0412,0.]),(0,[0.],0,[-24.,0.]),
                    (0,[-3.5,1.],0,[-3.5,1.]),(57,[9.5,1.],0,[9.5,1.]),
                    (37,[120.,.9,1.],37,[120.,.9,18000.,.71,1.,1.]),(38,[5000.,1.2,1.],37,[20.,.71,5000.,1.2,0.,1.]),
                    (37,[90.,.8,7000.,1.1,1.,0.],37,[90.,.8,7000.,1.1,1.,0.])):
                got,values=load_block(kind,old,version);self.assertEqual(got,want,(version,kind,old))
                for a,b in zip(values,new):self.assertAlmostEqual(a,b,places=2,msg=str((version,kind,old,values)))
    def test_fresh_nine_slot_pedal_has_no_legacy_files(self):
        c=self.nine;c.ge_init();self.pump(c,600);self.settle(c)
        self.assertEqual([c.ge_file_exists(0,g) for g in range(4)],[0,0,0,0])
        self.assertEqual(self.host(c,[0x7e,0x20,5,*b'FIVE'])[2],1);self.settle(c);self.pump(c,50)
        self.assertEqual(c.ge_store_name(5),b'FIVE');self.assertTrue(c.ge_file_exists(0,200))
        # a save that uses a slot past six survives a restart
        self.assertEqual(c.ge_type_change(8,HLPF),1);self.settle(c)
        self.assertEqual(self.host(c,[0x7e,0x20,30,*b'NINE'])[2],1);self.settle(c);self.pump(c,50)
        c.ge_reboot();self.pump(c,600);self.settle(c)
        self.assertEqual((c.ge_store_name(30),c.ge_store_name(5)),(b'NINE',b'FIVE'))
        self.assertEqual(c.ge_flash_load(5),1);self.pump(c,600);self.settle(c);self.assertNotEqual(c.ge_actual_type(8),HLPF)
        self.assertEqual(c.ge_flash_load(30),1);self.pump(c,600);self.settle(c);self.assertEqual(c.ge_actual_type(8),HLPF)
if __name__=='__main__':unittest.main()
