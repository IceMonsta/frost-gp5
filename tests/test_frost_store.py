"""tools/frost_store.py (Python twin of web/store.js) against the real controller
C code on a simulated flash: preset rename/delete, backup/restore, and the
storage version in the 7E 0D reply; and against a pedal on regular Frost: its
amp models in a backup."""
import ctypes as ct,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
import amp_records as B
import pedal_files as F
import frost_store as S
from amp_records import model
import frost_layout as L
class FrostStoreTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.lib=ct.CDLL(str(build(ROOT/('build/frost_store_editor.dll' if os.name=='nt' else 'build/frost_store_editor.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        c.ge_host.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint,ct.POINTER(ct.c_uint8)]
        c.ge_preset_label.restype=ct.c_char_p
    def setUp(self):
        self.lib.ge_init()
        for _ in range(300):
            self.lib.ge_pump(1)
            if self.lib.ge_ready():break
        self.pedal=F.Pedal(self.host);self.st=S.Store(self.pedal)
    def host(self,q):
        q=bytes(q);a=(ct.c_uint8*len(q))(*q);o=(ct.c_uint8*100)();n=self.lib.ge_host(a,len(q),o);return bytes(o[:n]) if n else None
    def settle(self):
        for _ in range(300):
            self.lib.ge_pump(1)
            if self.lib.ge_ready():return
    def test_presets_rename_delete_backup_restore(self):
        c=self.lib;self.assertEqual(self.pedal.storage(),L.STORAGE)
        for i in (0,59):
            c.ge_advance(3000);self.assertEqual(c.ge_flash_save(i),1);self.settle()
        self.assertEqual(self.st.presets(),{0:'PRESET 01',59:'PRESET 60'})
        self.st.preset_rename(59,'Last One');self.assertEqual(c.ge_preset_label(59),b'60 LAST ONE')
        bak=self.st.backup();self.st.preset_delete(0);self.assertEqual(c.ge_store_preset(0),0)
        self.st.restore(bak);self.assertEqual(self.st.presets(),{0:'PRESET 01',59:'Last One'});self.assertEqual(c.ge_store_preset(0),1)
class RegularFrostTests(unittest.TestCase):
    def setUp(self):self.old=B.OldPedal();self.pedal=self.old.pedal();self.st=S.Store(self.pedal)
    def test_backup_is_read_only_and_restore_brings_legacy_amp_files_back(self):
        import flash_wizard as W
        self.old.legacy_amp(2,B.pack_record('OLD',model()));self.old.save(3,B.old_preset('CLEAN'))
        flash=bytes(self.old.flash)
        bak,_=W.read_twice(lambda:self.pedal,S.Store,lambda *_:None)
        with self.assertRaises(W.Stop):W.confirm(lambda _:'no',False,'Will write: app')
        self.assertEqual(bytes(self.old.flash),flash);self.assertEqual(self.st.amps(),{})         # still a file of its own, untouched
        self.assertEqual(W.content_hash(self.st.backup()),W.content_hash(bak))
        self.assertEqual(self.st.migrate(),1);self.assertEqual((self.st.amps(),self.old.amp(2)),({2:'OLD'},'OLD'))
        self.assertEqual(sorted(f['name'] for f in self.pedal.files()),['amp-0','psx-0'])
        self.old.flash[:]=b'\xff'*len(self.old.flash);self.st.restore(bak)
        self.assertEqual((self.st.amps(),self.old.amp(2),self.st.presets()),({2:'OLD'},'OLD',{3:'CLEAN'}))
    def test_a_preset_of_the_native_version_is_not_given_to_regular_frost(self):
        import struct,zlib
        r=bytearray(B.old_preset('NAM'));r[2]=4;struct.pack_into('<I',r,432,zlib.crc32(bytes(r[:432]))&0xffffffff);r=bytes(r)
        self.assertTrue(S.is_preset(r));self.assertEqual(S.convert_preset(r,9,10,5),r)
        with self.assertRaises(ValueError):S.convert_preset(r,9,10,4)
        self.assertEqual(S.preset_name(S.rename_preset(r,'NEW')),'NEW')
if __name__=='__main__':unittest.main()
