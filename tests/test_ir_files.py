"""Website -> simulated controller flash -> the cabinet the controller plays.
No USB/device access. Conversion is checked against tools/cab_ir.py."""
import ctypes as ct,json,math,os,shutil,struct,subprocess,sys,unittest,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
import cab_ir
import test_web_store as ws
import slot_layout as L
LAST=L.IR_SLOTS-1   # the last cabinet's storage index: CAB 63 (six slots) or CAB 42 (nine slots)

def wav(rate=48000,bits=24,channels=2,tag=1):
    values=[0.0]*20+[math.exp(-i/70)*math.cos(i*.24) for i in range(900)]
    def pack(v):
        if tag==3:return struct.pack('<f' if bits==32 else '<d',v)
        if bits==8:return bytes([max(0,min(255,round(v*127)+128))])
        return round(v*((1<<(bits-1))-1)).to_bytes(bits//8,'little',signed=True)
    data=b''.join(pack(v*.7) for v in values for _ in range(channels))
    fmt=struct.pack('<HHIIHH',tag,channels,rate,rate*channels*(bits//8),channels*(bits//8),bits)
    body=b'WAVEfmt '+struct.pack('<I',len(fmt))+fmt+b'data'+struct.pack('<I',len(data))+data
    return b'RIFF'+struct.pack('<I',len(body))+body

@unittest.skipUnless(shutil.which('node'),'Node.js needed')
class IrFilesTests(unittest.TestCase):
    js=ws.WebStoreTests.js;idle=ws.WebStoreTests.idle;host=ws.WebStoreTests.host;files=ws.WebStoreTests.files
    @classmethod
    def setUpClass(cls):
        cls.lib=ct.CDLL(str(build(ROOT/('build/ir_files_editor.dll' if os.name=='nt' else 'build/ir_files_editor.so'),ROOT/'tests/ir_files_host.c',includes=[ROOT/'tests/stubs'])))
        cls.lib.ge_host.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint,ct.POINTER(ct.c_uint8)]
        cls.lib.irf_scale.restype=ct.c_float;cls.lib.irf_held.restype=ct.c_uint
    def setUp(self):self.lib.ge_init();self.pump()
    def pump(self):self.lib.ge_pump(350)
    def crc(self,i):return self.js(['irs'])[0][str(i)]['crc']
    def convert(self,data=None,name='WEB CAB'):
        p=ROOT/'build/ir_test.wav';p.write_bytes(data if data is not None else wav())
        return json.loads(subprocess.check_output(['node',str(ROOT/'tests/js/ir_convert.mjs'),str(p),name],text=True))
    def put(self,i=0,name='WEB CAB'):
        r=self.convert(name=name);p=ROOT/'build/ir_test.fir';p.write_bytes(bytes.fromhex(r['record']));self.js(['irPut',i,str(p)]);return r
    def test_wav_encodings_and_rates_match_python_shape(self):
        for rate,bits,channels,tag in [(44100,16,1,1),(48000,24,2,1),(96000,32,4,1),(32000,32,2,3),(22050,64,1,3)]:
            data=wav(rate,bits,channels,tag);r=self.convert(data);h,info=cab_ir.convert(data,taps=512)
            self.assertEqual(r['info']['trimmed'],info['trimmed_leading_samples'])
            self.assertLess(max(abs(a-b) for a,b in zip(h,r['h'])),max(abs(v) for v in h)*.00004)
            rec=bytes.fromhex(r['record']);self.assertEqual(zlib.crc32(rec[:-4]),struct.unpack_from('<I',rec,1044)[0]);self.assertLessEqual(r['info']['l1'],8.0)
        self.assertEqual(self.convert(wav(11025,8,3))['info']['taps'],512)
    def test_js_storage_capacity_names_and_backup(self):
        r=self.put(LAST);listed,got=self.js(['irs'],['irGet',LAST]);self.assertEqual({k:v['label'] for k,v in listed.items()},{str(LAST):'WEB CAB'});self.assertEqual(listed[str(LAST)]['crc'],int.from_bytes(bytes.fromhex(r['record'])[-4:],'little'));self.assertEqual(got,r['record']);self.assertEqual(self.lib.irf_record(LAST),1);self.assertIn('ir-%02d'%(LAST//3),self.files())
        p=str(ROOT/'build/ir_test.frostbackup');self.js(['backup',p],['irRemove',LAST]);self.assertEqual(self.lib.irf_record(LAST),0);self.js(['restore',p]);self.assertEqual(self.lib.irf_record(LAST),1)
    def test_website_ir_is_played_and_comes_back_with_its_preset(self):
        """The controller plays the cabinet: it holds the stored file named by the block (held_crc)."""
        c=self.lib;self.put();crc=self.crc(0);self.assertEqual(c.irf_held(3),0);c.irf_cab(3,1);self.pump();self.assertEqual((c.irf_busy(),c.irf_held(3)),(0,crc))
        self.assertEqual(c.ge_flash_save(0),1);self.pump();self.assertEqual(c.irf_ref(0,0),0)
        c.irf_cab(3,0);self.pump();self.assertEqual(c.irf_held(3),0);self.assertEqual(c.ge_flash_load(0),1);self.pump();self.assertEqual((c.irf_cab_get(3),c.irf_held(3)),(1,crc))
        c.ge_reboot();self.pump();self.assertEqual(c.ge_flash_load(0),1);self.pump();self.assertEqual((c.irf_cab_get(3),c.irf_held(3)),(1,crc))
    def test_remove_selected_ir_falls_back_and_replacement_reloads(self):
        c=self.lib;self.put();c.irf_cab(3,1);self.pump();old=c.irf_held(3);self.js(['irRemove',0]);self.pump();self.assertEqual(c.irf_held(3),0)   # the built-in cabinet
        self.put(name='REPLACED');self.pump();self.assertEqual(c.irf_held(3),self.crc(0));self.assertNotEqual(c.irf_held(3),old)
    def test_preset_file_carries_its_cabinet(self):
        """A downloaded preset holds the cabinet it plays; importing stores it at the number chosen and renumbers the
        preset to match. (Captures and NAM cabs: tests/js/native_editor.mjs.)"""
        c=self.lib;self.put(0,'SRC CAB');c.irf_cab(3,1);self.pump();self.assertEqual(c.ge_flash_save(0),1);self.pump()
        p=str(ROOT/'build/bundle.frostpreset');self.assertEqual(self.js(['presetFile',0,p])[0],{'models':[],'cabs':[[1,'SRC CAB']]})
        self.js(['irRemove',0]);self.put(0,'OTHER CAB')                                        # another pedal: CAB 01 holds something else
        self.assertEqual(self.js(['parse',p])[0],{'name':'PRESET 01','used':{'models':[],'cabs':[1],'captures':[]},'models':[],'cabs':[1]})
        self.js(['presetImport',7,p,{},{'1':{'to':4,'write':True}}]);self.pump()
        assets,irs=self.js(['assets',7],['irs']);self.assertEqual(assets,{'models':[],'cabs':[4],'captures':[]})
        self.assertEqual({k:v['label'] for k,v in irs.items()},{'0':'OTHER CAB','3':'SRC CAB'})   # CAB 01 kept, CAB 04 added
        self.assertEqual(self.js(['assets',0])[0],{'models':[],'cabs':[1],'captures':[]})                      # the source preset is untouched
        self.assertEqual(c.ge_flash_load(7),1);self.pump();self.assertEqual((c.irf_cab_get(3),c.irf_held(3)),(4,self.crc(3)))   # the pedal plays it from there
        self.js(['presetImport',8,p,{},{'1':{'to':4,'write':False}}]);self.assertEqual(self.js(['assets',8])[0],{'models':[],'cabs':[4],'captures':[]})   # an identical stored file is reused
        j=json.loads(Path(p).read_text());j['cabs'][0]['record']=j['cabs'][0]['record'][:-8]+'AAAAAAA=';Path(p).write_text(json.dumps(j))   # a damaged file keeps its own number
        self.assertEqual(self.js(['parse',p])[0]['cabs'],[]);self.js(['presetImport',9,p,{},{}]);self.assertEqual(self.js(['assets',9])[0],{'models':[],'cabs':[1],'captures':[]})
    def test_a_stored_cabinet_downloads_as_wav(self):
        """A 44.1 kHz float WAV that converts back to the same 512-tap response."""
        self.put(5,'DL CAB');got=self.js(['irGet',5])[0];rec=ROOT/'build/dl_cab.fir';rec.write_bytes(bytes.fromhex(got))
        out=ROOT/'build/dl_cab.wav';r=json.loads(subprocess.check_output(['node',str(ROOT/'tests/js/ir_wav.mjs'),str(rec),str(out)],text=True))
        w=out.read_bytes();self.assertEqual((w[:4],w[8:12]),(b'RIFF',b'WAVE'))
        self.assertEqual(struct.unpack_from('<HHIIHH',w,20),(3,1,44100,176400,4,32))       # mono float, 44.1 kHz
        self.assertEqual(struct.unpack_from('<I',w,40)[0],512*4)
        self.assertEqual(r['info']['sourceRate'],44100);self.assertEqual(r['info']['trimmed'],0)
        peak=max(abs(v) for v in r['h'])
        self.assertLess(max(abs(a-b) for a,b in zip(r['h'][:480],r['again'][:480])),peak*.002)   # same response (the tail fade is applied again)
    def test_one_block_plays_a_cabinet(self):
        """The controller has one cabinet: a second IR block is refused, and the preset keeps the first one's file."""
        c=self.lib;self.put(LAST);c.irf_cab(3,LAST+1);self.pump();c.ge_type_change(4,3);self.pump();self.assertEqual([c.ge_type(i) for i in (3,4)],[3,255])
        self.assertEqual(c.ge_flash_save(4),1);self.pump();self.assertEqual([c.irf_ref(4,i) for i in range(2)],[LAST,0xffff])
        c.irf_cab(3,0);self.pump();self.assertEqual(c.ge_flash_load(4),1);self.pump();self.assertEqual((c.irf_cab_get(3),c.irf_held(3)),(LAST+1,self.crc(LAST)))
    def test_cab_press_edit_and_selected_only_bypass(self):
        c=self.lib;self.put();c.irf_value_view();c.ge_press();c.ge_turn(1);c.ge_press();self.pump();self.assertEqual(c.irf_cab_get(3),1);before=[c.ge_enabled(i) for i in range(6)];c.ge_foot();self.assertEqual(c.ge_view(),0);c.ge_foot();self.pump();after=[c.ge_enabled(i) for i in range(6)];self.assertEqual([i for i in range(6) if before[i]!=after[i]],[3]);self.assertEqual(c.ge_paint(),0)
    def test_a_reconnect_keeps_the_cabinet(self):
        c=self.lib;self.put();c.irf_cab(3,1);c.irf_lost_reply(3);self.pump();self.assertEqual((c.irf_busy(),c.irf_held(3)),(0,self.crc(0)))
        c.irf_client_restart();self.pump();self.assertEqual((c.irf_busy(),c.irf_cab_get(3),c.irf_held(3)),(0,1,self.crc(0)))
    def test_sector_power_cut_preserves_old_or_new_and_neighbors(self):
        c=self.lib;a=bytes.fromhex(self.convert(name='OLD')['record']);b=bytes.fromhex(self.convert(name='NEW')['record'])
        aa=(ct.c_uint8*1048).from_buffer_copy(a);bb=(ct.c_uint8*1048).from_buffer_copy(b)
        # The COW primitive is shared by all groups. Partial data, header, and
        # old-sector erase each leave one usable version and both neighbor slots.
        for op,n in [(1,0),(1,1024),(2,0),(2,28),(2,60),(3,0),(3,2048),(4,0)]:
            c.ge_init();self.pump();self.assertEqual(c.irf_store_write(0,aa),1);self.assertEqual(c.irf_store_write(1,aa),1);self.assertEqual(c.irf_store_write(2,aa),1)
            c.ge_flash_cut(op,n);c.irf_store_write(1,bb);c.ge_flash_cut(0,0);c.ge_reboot();self.pump()
            got=self.js(['irGet',0],['irGet',1],['irGet',2]);self.assertEqual(got[0],a.hex());self.assertIn(got[1],[a.hex(),b.hex()]);self.assertEqual(got[2],a.hex());self.assertEqual(c.irf_store_write(1,bb),1)
    def test_malformed_record_plays_the_built_in_cabinet(self):
        c=self.lib;r=self.put();rec=bytearray.fromhex(r['record'])
        for bad in (float('nan'),float('inf'),-1e-5,0.0,1.0):   # a valid checksum over a scale no converter writes
            struct.pack_into('<f',rec,16,bad);struct.pack_into('<I',rec,1044,zlib.crc32(rec[:1044]));arr=(ct.c_uint8*1048).from_buffer_copy(rec)
            self.assertEqual(c.irf_store_write(0,arr),1);c.irf_cab(3,1);self.pump();self.assertEqual((c.irf_busy(),c.irf_held(3)),(0,0),bad)
    def test_legacy_quiet_ir_is_calibrated_without_rewriting_stored_record(self):
        c=self.lib;r=self.convert();rec=bytearray.fromhex(r['record']);scale=struct.unpack_from('<f',rec,16)[0]
        for by in (1,8):
            struct.pack_into('<f',rec,16,scale/by);struct.pack_into('<I',rec,1044,zlib.crc32(rec[:1044]));a=(ct.c_uint8*1048).from_buffer_copy(rec)
            self.assertEqual(c.irf_store_write(0,a),1);c.irf_cab(3,1);self.pump();self.assertEqual(self.js(['irGet',0])[0],rec.hex())
            self.assertLess(abs(c.irf_scale(0)/scale-1),1e-3,by)
if __name__=='__main__':unittest.main()
