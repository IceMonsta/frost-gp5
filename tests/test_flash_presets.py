"""Stage 2 stored presets (docs/Build%20Firmware.md) through the real controller and
DSP code on a simulated controller flash: the PRESETS menu (60 entries), SAVE
to flash (compact capture, copy-on-write group file), LOAD (compact recall),
power-cycle persistence, record format, guard after USB writes, packed AMP
model files and legacy fallback."""
import ctypes as ct,os,struct,sys,unittest,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
import pedal_files as F
import frost_layout as L
PST0=L.PRESET_PREFIX+'0'
PRESETS,CONFIRM,CHAIN,PARAMS=3,4,0,1
SAVE_ROW=61
CARD=12
EMPTY=255
class FlashPresetTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.lib=ct.CDLL(str(build(ROOT/('build/flash_presets.dll' if os.name=='nt' else 'build/flash_presets.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        c.ge_host.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint,ct.POINTER(ct.c_uint8)];c.ge_preset_label.restype=ct.c_char_p
        c.ge_actual_value.restype=ct.c_float;c.ge_preset_record.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint8)]
    def setUp(self):self.lib.ge_init();self.settle()
    def settle(self,n=300):
        for _ in range(n):
            self.lib.ge_pump(1)
            if self.lib.ge_ready():return
        self.fail('controller did not settle')
    def host(self,q):
        a=(ct.c_uint8*len(q))(*q);o=(ct.c_uint8*100)();n=self.lib.ge_host(a,len(q),o);return bytes(o[:n]) if n else None
    def record(self,i):
        b=(ct.c_uint8*512)();n=self.lib.ge_preset_record(i,b);return bytes(b) if n else None
    def open_presets(self):
        c=self.lib;pos=[c.ge_order(i) for i in range(L.N)].index(c.ge_selected());c.ge_turn(-(pos+1));c.ge_press()   # home: back past the first block to the title bar;self.assertEqual(c.ge_view(),PRESETS)
    def chain(self):
        c=self.lib;return ([c.ge_actual_type(i) for i in range(L.N)],[c.ge_order(i) for i in range(L.N)],[c.ge_actual_enabled(i) for i in range(L.N)],
                           [round(c.ge_actual_value(i,p),6) for i in range(L.N) for p in range(3)])
    def test_menu_lists_60_presets_wraps_and_paints(self):
        c=self.lib;self.open_presets();self.assertEqual(c.ge_paint(),0)
        self.assertEqual(c.ge_preset_label(0),b'01 ----');self.assertEqual(c.ge_preset_label(59),b'60 ----')
        c.ge_turn(60);self.assertEqual(c.ge_preset_choice(),60);self.assertEqual(c.ge_paint(),0)      # BACK
        c.ge_turn(1);self.assertEqual(c.ge_preset_choice(),SAVE_ROW);self.assertEqual(c.ge_paint(),0)   # wraps to the top row
        c.ge_turn(1);self.assertEqual(c.ge_preset_choice(),0);c.ge_turn(-2);self.assertEqual(c.ge_preset_choice(),60)
        c.ge_turn(-3*62-5);self.assertEqual(c.ge_paint(),0);c.ge_turn(-1);c.ge_turn(1)
        while c.ge_preset_choice()!=60:c.ge_turn(1)
        c.ge_press();self.assertEqual(c.ge_view(),0)   # BACK: home, where the title bar opened the list
    def test_menu_opens_on_the_current_preset(self):
        c=self.lib
        for i in (6,40):self.assertEqual(c.ge_flash_save(i),1);self.settle()
        self.assertEqual(c.ge_flash_load(40),1);self.settle();self.assertEqual(c.ge_current_preset(),40)
        self.open_presets();self.assertEqual(c.ge_preset_choice(),40);self.assertEqual(c.ge_paint(),0);self.settle()   # first draw: start-up recall of the same preset
        c.ge_turn(-41);self.assertEqual(c.ge_preset_choice(),SAVE_ROW)            # the save row sits above 01
    def test_save_current_preset_overwrites_the_current_number_in_one_press(self):
        c=self.lib;self.assertEqual(c.ge_flash_save(8),1);self.settle()
        self.assertEqual(self.host([0x7e,0x20,8,*b'MY LEAD'])[2],1);self.settle()   # named MY LEAD
        self.assertEqual(c.ge_current_preset(),8);old=self.record(8)
        c.ge_queue_raw(1,0,1750);self.settle();edited=self.chain()
        self.open_presets();self.assertEqual(c.ge_preset_choice(),8)
        c.ge_turn(-9);self.assertEqual(c.ge_preset_choice(),SAVE_ROW);c.ge_press();self.settle()
        self.assertEqual(c.ge_capture_error(),0);self.assertNotEqual(c.ge_view(),PRESETS)
        self.assertNotEqual(self.record(8),old);self.assertEqual(c.ge_preset_label(8),b'09 MY LEAD')   # name kept
        self.assertEqual([c.ge_store_preset(i) for i in (7,9)],[0,0])
        c.ge_queue_raw(1,0,2250);self.settle();self.assertEqual(c.ge_flash_load(8),1);self.settle();self.assertEqual(self.chain(),edited)
    def test_presets_saved_with_the_removed_space_shimmer_mode_load_as_hall(self):
        """SPACE's MODE 4 (SHIMMER, removed 2026-12-12) is out of range now: HALL, not the nearest limit (MOD costs more DSP)."""
        c=self.lib;self.assertEqual(c.ge_type_change(0,19),1);self.settle()
        self.assertEqual(c.ge_queue(0,3,3),1);self.settle();self.assertEqual(c.ge_flash_save(8),1);self.settle();rec=self.record(8)
        size=c.ge_files_size();image=(ct.c_uint8*size)();c.ge_files_get(image);raw=bytearray(image)
        n=len(rec.rstrip(b'\0'));at=raw.index(rec[:n]);length=L.RECORD_BYTES
        self.assertEqual(struct.unpack_from('<f',raw,at+32+4+12)[0],3.)
        for stored,want in ((4.,1),(3.,3)):
            struct.pack_into('<f',raw,at+32+4+12,stored);struct.pack_into('<I',raw,at+length-4,zlib.crc32(raw[at:at+length-4]))
            c.ge_init();self.settle();c.ge_files_set((ct.c_uint8*size)(*raw));self.assertEqual(c.ge_flash_load(8),1);self.settle()
            self.assertEqual((c.ge_actual_type(0),c.ge_actual_value(0,3)),(19,want))
    def test_save_current_preset_does_nothing_without_a_current_preset(self):
        c=self.lib;self.assertEqual(c.ge_current_preset(),255)
        self.open_presets();self.assertEqual(c.ge_preset_choice(),0);c.ge_turn(-1);self.assertEqual(c.ge_preset_choice(),SAVE_ROW)
        c.ge_press();self.settle();self.assertEqual(c.ge_view(),PRESETS);self.assertFalse(any(c.ge_store_preset(i) for i in range(60)))
    def test_save_load_and_power_cycle_through_the_menu(self):
        c=self.lib;before=c.ge_actual_revision()
        c.ge_queue_raw(1,0,1750);self.settle();saved=self.chain()
        self.open_presets();c.ge_turn(4);c.ge_press();self.assertEqual(c.ge_view(),CONFIRM);self.assertEqual(c.ge_paint(),0)
        c.ge_turn(2);c.ge_press();self.settle()                             # SAVE preset 05
        self.assertEqual(c.ge_capture_error(),0);self.assertEqual(c.ge_store_preset(4),1)
        self.assertEqual(c.ge_preset_label(4),b'05 PRESET 05');self.assertEqual(c.ge_actual_revision(),before+1)  # only the earlier edit
        r=self.record(4);n=L.RECORD_BYTES-4;self.assertEqual(r[:3],b'FP'+bytes([1 if L.N==6 else 4]));self.assertEqual(struct.unpack_from('<I',r,n)[0],zlib.crc32(r[:n]))
        c.ge_queue_raw(1,0,2250);self.settle();self.assertNotEqual(self.chain(),saved)
        c.ge_reboot();self.settle();self.assertNotEqual(self.chain(),saved)  # power cycle: defaults again
        self.assertEqual(c.ge_store_preset(4),1)                             # ...but the preset is still stored
        self.open_presets();self.assertEqual(c.ge_preset_choice(),4)                          # opens on the remembered 05
        c.ge_press();c.ge_turn(1);c.ge_press();self.settle()   # LOAD 05
        self.assertEqual(self.chain(),saved)
    def test_confirm_defaults_to_cancel_and_foot_is_selected_only(self):
        c=self.lib;rev=c.ge_actual_revision();self.open_presets();c.ge_press();self.assertEqual(c.ge_view(),CONFIRM)
        c.ge_foot();self.settle();self.assertEqual(c.ge_view(),PRESETS)       # footswitch is BACK in menus
        self.assertEqual(c.ge_actual_enabled(1),1);self.assertEqual(c.ge_actual_enabled(0),1)   # no bypass
        c.ge_press();self.assertEqual(c.ge_view(),CONFIRM)
        c.ge_press();self.assertEqual(c.ge_view(),PRESETS)                  # CANCEL is the default
        self.assertEqual(c.ge_store_preset(0),0);self.assertEqual(c.ge_actual_revision(),rev)   # no edit at all
    def test_load_on_an_empty_slot_gives_an_empty_chain_and_save_writes_there(self):
        c=self.lib;c.ge_queue_raw(1,0,1750);self.settle();self.assertEqual(c.ge_flash_save(0),1);self.settle()
        old=self.record(0);self.assertNotEqual(self.chain()[0],[EMPTY]*L.N)
        self.open_presets();self.assertEqual(c.ge_preset_choice(),0);c.ge_turn(4);c.ge_press();c.ge_turn(1)
        self.assertEqual(c.ge_paint(),0);self.settle();c.ge_press();self.settle();c.ge_pump(5)   # LOAD the empty preset 05
        self.assertNotIn(c.ge_view(),(PRESETS,CONFIRM));self.assertEqual(c.ge_preset_error(),0)
        types,order,enabled,_=self.chain()
        self.assertEqual((types,order,enabled),([EMPTY]*L.N,list(range(L.N)),[0]*L.N))
        self.assertEqual((c.ge_actual_pre(),c.ge_ctl_mask(),c.ge_changed(),c.ge_current_preset()),(0,0,0,4))
        self.assertEqual(c.ge_store_preset(4),0)                              # LOAD writes nothing
        self.open_presets();self.assertEqual(c.ge_preset_choice(),4);c.ge_turn(-5);self.assertEqual(c.ge_preset_choice(),SAVE_ROW)
        c.ge_press();self.settle();self.assertEqual(c.ge_capture_error(),0)
        self.assertEqual(c.ge_store_preset(4),1);self.assertEqual(self.record(0),old)
    def test_the_preset_card_numbers_an_empty_current_slot(self):
        c=self.lib
        def number():   # the card's top left corner: "--" or the current preset's number
            for _ in range(L.N+1):
                if c.ge_view()!=CARD:c.ge_turn(-1)
            self.assertEqual(c.ge_view(),CARD);self.assertEqual(c.ge_paint(),0)
            return [c.ge_pixel(y*160+x) for y in range(12) for x in range(40)]
        seen=[number()]                                                     # no current preset yet
        for slot in (4,5):
            c.ge_press();c.ge_turn(slot-c.ge_preset_choice());c.ge_press();c.ge_turn(1);c.ge_press();self.settle();c.ge_pump(5)
            self.assertEqual((c.ge_current_preset(),c.ge_store_preset(slot)),(slot,0))
            seen.append(number())
        self.assertEqual(len({tuple(x) for x in seen}),3)
    def test_overwrite_keeps_name_and_other_presets_and_survives_many_writes(self):
        c=self.lib
        for i in (0,1,14,15,59):self.assertEqual(c.ge_flash_save(i),1);self.settle()
        for k in range(40):                                                  # 40 rewrites of one group file
            c.ge_queue_raw(1,0,1000+10*k);self.settle();self.assertEqual(c.ge_flash_save(1),1);self.settle();self.assertEqual(c.ge_capture_error(),0)
        self.assertEqual([c.ge_store_preset(i) for i in (0,1,2,14,15,59)],[1,1,0,1,1,1])
        self.assertEqual(c.ge_preset_label(1),b'02 PRESET 02')
        files=F.Pedal(lambda q:self.host(bytes(q))).files();names=sorted(f['name'] for f in files)
        self.assertEqual(names,['glb-0']+[L.PRESET_PREFIX+str(g) for g in sorted({i//L.RECORDS_PER_FILE for i in (0,1,14,15,59)})])   # one copy per group file, no leaks
    def test_pedal_save_waits_after_a_usb_write(self):
        c=self.lib;self.assertEqual(self.host([0x7e,0x07,*struct.pack('<I',0x15f000)])[2],1)
        self.assertEqual(c.ge_flash_save(0),1);c.ge_pump(20);self.assertEqual((c.ge_capture_error(),c.ge_store_preset(0),c.ge_ready()),(0,0,0))   # held, not refused
        self.assertEqual(c.ge_flash_save(1),0)                                       # one save at a time
        c.ge_advance(2500);self.settle();self.assertEqual((c.ge_capture_error(),c.ge_store_preset(0)),(0,1))
    def test_power_cut_at_every_flash_step_leaves_old_or_new_preset(self):
        c=self.lib;c.ge_queue_raw(1,0,1250);self.settle();self.assertEqual(c.ge_flash_save(0),1);self.settle()
        old=self.record(0);c.ge_queue_raw(1,0,2750);self.settle()
        c.ge_flash_cut(0,0);self.assertEqual(c.ge_flash_save(0),1);self.settle();ops=c.ge_flash_ops();new=self.record(0)
        self.assertNotEqual(old,new);self.assertGreaterEqual(ops,3)
        seen=set()
        for cut in range(1,ops+1):
            for part in (0,4,60,2048):
                c.ge_init();self.settle();c.ge_queue_raw(1,0,1250);self.settle();self.assertEqual(c.ge_flash_save(0),1);self.settle()
                self.assertEqual(self.record(0),old)
                c.ge_queue_raw(1,0,2750);self.settle();c.ge_flash_cut(cut,part);c.ge_flash_save(0);c.ge_pump(100)
                c.ge_flash_cut(0,0);c.ge_reboot();self.settle()
                r=self.record(0);self.assertIn(r,(old,new),(cut,part));seen.add(r==new)
                self.assertEqual(c.ge_flash_save(1),1);self.settle();self.assertEqual(c.ge_store_preset(1),1)   # store still writable
        self.assertEqual(seen,{False,True})
    def test_a_cut_before_the_old_copy_is_erased_does_not_leak_a_sector(self):
        c=self.lib;self.assertEqual(c.ge_flash_save(0),1);self.settle()
        c.ge_flash_cut(0,0);c.ge_queue_raw(1,0,2750);self.settle();c.ge_flash_save(0);self.settle();ops=c.ge_flash_ops()
        c.ge_init();self.settle();self.assertEqual(c.ge_flash_save(0),1);self.settle()
        c.ge_queue_raw(1,0,2750);self.settle();c.ge_flash_cut(ops,0);c.ge_flash_save(0);c.ge_pump(100);c.ge_flash_cut(0,0)   # cut exactly at the old-copy erase
        ped=F.Pedal(lambda q:self.host(bytes(q)))
        self.assertEqual(len([f for f in ped.files() if f['name']==PST0]),2)          # two copies after the cut
        c.ge_reboot();self.settle();self.assertEqual(c.ge_flash_save(0),1);self.settle()
        self.assertEqual(len([f for f in ped.files() if f['name']==PST0]),1)          # the next save removes both old ones
if __name__=='__main__':unittest.main()
