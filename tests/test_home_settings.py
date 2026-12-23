"""The preset and the home view the pedal starts with, through the real controller code; simulated IO only."""
import ctypes as ct,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
class HomeSettingsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.c=ct.CDLL(str(build(ROOT/('build/home_settings.dll' if os.name=='nt' else 'build/home_settings.so'),ROOT/'tests/home_settings_host.c',includes=[ROOT/'tests/stubs'])))
    def setUp(self):self.c.ge_init()
    def pump_ms(self,ms):
        for _ in range(ms//20):self.c.ge_pump(1);self.c.ge_tick_draw()
    def settle(self):
        for _ in range(300):
            self.c.ge_pump(1);self.c.ge_tick_draw()
            if self.c.ge_ready():return
        self.fail('editor never settled')
    def two_presets(self):
        c=self.c;self.settle()
        self.assertEqual(c.ge_flash_save(3),1);self.settle()
        self.assertEqual(c.ge_flash_save(8),1);self.settle()
        self.assertEqual((c.ge_store_preset(3),c.ge_store_preset(8),c.ge_global(6)),(1,1,8))
    def test_landed_preset_survives_a_power_cycle(self):
        """beta.11 (user): the preset you land on is the boot preset."""
        c=self.c;self.two_presets()
        self.assertEqual(c.ge_flash_load(3),1);self.pump_ms(1000)
        self.assertEqual(c.ge_current_preset(),3);self.assertEqual(c.ge_global(6),8)   # held < 2 s: not yet
        self.pump_ms(1500);self.assertEqual(c.ge_global(6),3)
        ops=c.ge_flash_ops();self.pump_ms(3000);self.assertEqual(c.ge_flash_ops(),ops)  # one write
        c.ge_reboot();self.pump_ms(2000);self.assertEqual(c.ge_current_preset(),3)
    def test_browsing_presets_costs_one_write(self):
        c=self.c;self.two_presets();ops=c.ge_flash_ops()
        for i in (3,8,3):
            self.assertEqual(c.ge_flash_load(i),1);self.pump_ms(600)
        self.assertEqual(c.ge_flash_ops(),ops)
        self.pump_ms(2500);self.assertEqual(c.ge_global(6),3)
        once=c.ge_flash_ops();self.assertGreater(once,ops)
        self.assertEqual(c.ge_flash_load(8),1);self.pump_ms(3000);self.assertEqual(c.ge_global(6),8)
        self.assertEqual(c.ge_flash_load(3),1);self.settle();self.assertEqual(c.ge_flash_load(8),1);self.pump_ms(3000)
        self.assertEqual(c.ge_global(6),8)                                              # back where it was: no write
    def test_midi_program_change_is_remembered_too(self):
        c=self.c;self.two_presets()
        c.ge_midi(0x0c,0xc0,3,0);self.pump_ms(3000)
        self.assertEqual((c.ge_current_preset(),c.ge_global(6)),(3,3))
    def test_the_home_view_survives_a_power_cycle(self):
        c=self.c
        # 2026-12-05: the homes are CHAIN (0) and STOMP (2); PRESET (1) and SETLIST (3) only migrate older records
        for home in (2,0,2,0,2):
            c.hs_home(home);self.assertEqual(c.ge_global(5),home)
            c.ge_reboot();self.assertEqual(c.ge_global(5),home)
        c.hs_home(1);c.ge_reboot();self.assertEqual(c.ge_global(5),0)                  # a saved PRESET home comes back as CHAIN (LIST PRESETS)

if __name__=='__main__':unittest.main()
