"""The computer's file commands (firmware/controller/flash_files.h) on a simulated flash, through tools/pedal_files.py."""
import ctypes as ct,os,struct,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
import pedal_files as F
import frost_layout as L
class PedalFilesTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lib=ct.CDLL(str(build(ROOT/('build/pedal_files.dll' if os.name=='nt' else 'build/pedal_files.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        cls.lib.ge_host.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint,ct.POINTER(ct.c_uint8)]
    def setUp(self):self.lib.ge_init();self.pedal=F.Pedal(self.ask)
    def ask(self,payload):
        q=(ct.c_uint8*len(payload))(*payload);out=(ct.c_uint8*100)()
        n=self.lib.ge_host(q,len(payload),out);return bytes(out[:n]) if n else None
    def test_who_and_bounds(self):
        self.assertEqual(self.pedal.who(),((0,2,1),'frost'));self.assertEqual(self.pedal.storage(),L.STORAGE)
        self.assertIsNone(self.ask([0x7e,0x99]))                                  # not ours: platform handles it
        self.assertEqual(self.ask([0x7e,0x05,*struct.pack('<I',0x13e000),4])[2],0) # before run A
        self.assertEqual(self.ask([0x7e,0x05,*struct.pack('<I',0x15fffc),8])[2],0) # crosses the end
        self.assertEqual(self.ask([0x7e,0x07,*struct.pack('<I',0x160000)])[2],0)   # the settings store: refused
        self.assertEqual(self.ask([0x7e,0x07,*struct.pack('<I',0x13f800)])[2],0)   # not sector aligned
        self.assertEqual(self.ask([0x7e,0x08,*struct.pack('<I',0x13f002),1,2,3,4])[2],0)
        self.assertEqual(self.ask([0x7e,0x08,*struct.pack('<I',0x13f000),1,2,3,4,5])[2],0)       # not a multiple of 4
        self.assertEqual(self.lib.ge_rx_resets(),0)
        self.assertEqual(self.ask([0x7e,0x07,*struct.pack('<I',0x13f000)])[2],1)
        self.assertEqual(self.lib.ge_rx_resets(),1)                               # DSP-link receiver cleared after a write
    def test_a_written_file_is_listed_and_a_lost_reply_is_asked_again(self):
        data=bytes(range(200));h=F.header(7,F.PRESET_FIRM,'psx-6',data);asks=[]
        def lossy(q):
            asks.append(1);r=self.ask(q);return None if len(asks)%5==0 else r
        p=F.Pedal(lossy);a=F.BASE+4*F.SECTOR
        p.erase(a);p.program(a+F.HEADER,data);p.program(a,h[:60]);p.changed()
        self.assertEqual(p.read(a+F.HEADER,200),data)
        self.assertEqual([(f['name'],f['sector'],f['seq'],f['length']) for f in p.files()],[('psx-6',4,7,200)])
        with self.assertRaises(RuntimeError):self.pedal.read(0x160000,4)
if __name__=='__main__':unittest.main()
