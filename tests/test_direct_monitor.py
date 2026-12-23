"""Saved direct monitoring preference through the real PARA menu and flash record."""
import ctypes as ct
import os
import unittest
import test_global_settings as settings
from host import build
from test_global_settings import ROOT
import settings_nav as nav

class DirectMonitorTests(settings.GlobalSettingsTests):
    @classmethod
    def setUpClass(cls):
        cls.lib=ct.CDLL(str(build(ROOT/('build/direct_monitor.dll' if os.name=='nt' else 'build/direct_monitor.so'),
            ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_TEST_USB_MONITOR=1'])))
        cls.lib.ge_actual_value.restype=ct.c_float
        cls.lib.ge_preset_label.restype=ct.c_char_p
        nav.open_on_first_row(cls.lib)
        cls.lib.ge_monitor_label.restype=ct.c_char_p

    def test_default_edit_persist_and_reset(self):
        c=self.lib
        self.assertEqual((c.ge_monitor_saved(),c.ge_monitor_now(),c.ge_monitor_label()),(1,1,b'ON'))
        self.open_settings();self.set_value(nav.DIRECT_MONITOR,1)
        self.assertEqual((c.ge_monitor_saved(),c.ge_monitor_now(),c.ge_monitor_label()),(0,0,b'OFF'))
        self.leave();c.ge_reboot();self.settle()
        self.assertEqual((c.ge_monitor_saved(),c.ge_monitor_now()),(0,0))
        self.open_settings();self.go_row(nav.RESET);c.ge_press();c.ge_turn(1);c.ge_press()
        self.assertEqual((c.ge_monitor_saved(),c.ge_monitor_now()),(1,1))
        self.leave();c.ge_reboot();self.settle();self.assertEqual(c.ge_monitor_now(),1)

    def test_older_record_defaults_on_and_invalid_value_rejected(self):
        c=self.lib
        for encoded in (0,3,255):
            c.ge_monitor_record(encoded);c.ge_monitor_override(0);c.ge_reboot();self.settle()
            self.assertEqual((c.ge_monitor_saved(),c.ge_monitor_now()),(1,1))

    def test_host_override_is_visible_but_does_not_save_itself(self):
        c=self.lib;c.ge_monitor_override(0)
        self.assertEqual((c.ge_monitor_label(),c.ge_monitor_saved()),(b'OFF',1))
        self.open_settings();self.leave();c.ge_reboot();self.settle()
        self.assertEqual(c.ge_monitor_now(),1)
        c.ge_monitor_override(0);self.open_settings();self.set_value(nav.DIRECT_MONITOR,-1)
        self.assertEqual((c.ge_monitor_saved(),c.ge_monitor_now()),(1,1))

    def test_instrument_is_saved_and_stays_off_the_dsp(self):
        """AUDIO -> INSTRUMENT: GTR by default, kept in byte 31 of the record, RESET SETTINGS puts GTR back. It only
        sets the INSTR a newly added effect starts with (test_live_host), so it sends nothing to the DSP."""
        c=self.lib;c.ge_bass_input_label.restype=ct.c_char_p
        self.assertEqual((c.ge_bass_input(),c.ge_bass_input_label()),(0,b'GTR'))
        flags=c.ge_dsp_global_flags()
        self.open_settings();self.set_value(nav.INSTRUMENT,1);self.leave();self.blocks(8);self.settle();self.blocks(8)
        self.assertEqual((c.ge_bass_input(),c.ge_bass_input_label(),c.ge_dsp_global_flags()),(1,b'BASS',flags))
        c.ge_reboot();self.settle();self.blocks(8);self.settle();self.assertEqual(c.ge_bass_input(),1)
        self.open_settings();self.set_value(nav.INSTRUMENT,1);self.leave();self.blocks(8);self.settle();self.blocks(8)
        self.assertEqual(c.ge_bass_input(),0)
        self.open_settings();self.set_value(nav.INSTRUMENT,1);self.leave()
        self.open_settings();self.go_row(nav.RESET);c.ge_press();c.ge_turn(1);c.ge_press()
        self.assertEqual(c.ge_bass_input(),0)
        for encoded,want in ((0,0),(1,0),(2,1)):   # 0: a record from before INSTRUMENT
            c.ge_bass_input_record(encoded);c.ge_reboot();self.settle();self.assertEqual(c.ge_bass_input(),want,encoded)
        c.ge_bass_input_record(3);c.ge_reboot();self.settle();self.assertEqual(c.ge_bass_input(),0)   # invalid: defaults
        c.ge_bass_input_record(1);c.ge_reboot();self.settle()

    def save_wait(self):   # past the 1.5 s save delay of the website's settings
        self.settle();self.lib.ge_advance(2000);self.settle()
        for _ in range(20):self.lib.ge_pump(1)
        self.settle()
    def test_instrument_gtr_on_an_older_record_is_saved(self):
        """Issue #69: a record from before INSTRUMENT (byte 31 = 0). CC 45 GTR, already the choice, must still save it
        so the website reads GTR back; then BASS works too."""
        c=self.lib;c.ge_bass_input_record(0);c.ge_reboot();self.settle()
        self.assertEqual((c.ge_bass_input(),c.ge_glb_byte(31)),(0,0))
        c.ge_midi(11,0xbf,45,0);self.save_wait()
        self.assertEqual((c.ge_bass_input(),c.ge_glb_byte(31)),(0,1))                  # GTR, now in the record
        c.ge_midi(11,0xbf,45,127);self.save_wait()
        self.assertEqual((c.ge_bass_input(),c.ge_glb_byte(31)),(1,2))                  # then BASS
        c.ge_midi(11,0xbf,45,127);self.save_wait()
        self.assertEqual(c.ge_glb_byte(31),2)

    def test_bluetooth_menu_applies_persists_and_reset_restores_on(self):
        c=self.lib
        self.assertEqual((c.ge_bluetooth_saved(),c.ge_bluetooth_now()),(1,1))
        self.open_settings();self.set_value(nav.BLUETOOTH,1)
        self.assertEqual((c.ge_bluetooth_saved(),c.ge_bluetooth_now()),(0,0))
        self.leave();c.ge_reboot();self.settle()
        self.assertEqual((c.ge_bluetooth_saved(),c.ge_bluetooth_now()),(0,0))
        self.open_settings();self.set_value(nav.BLUETOOTH,-1)
        self.assertEqual(c.ge_bluetooth_now(),1)
        self.set_value(nav.BLUETOOTH,1)
        self.go_row(nav.RESET);c.ge_press();c.ge_turn(1);c.ge_press()
        self.assertEqual((c.ge_bluetooth_saved(),c.ge_bluetooth_now()),(1,1))

    def test_bluetooth_older_record_on(self):
        c=self.lib
        for encoded in (0,3,255):
            c.ge_bluetooth_record(encoded);c.ge_reboot();self.settle()
            self.assertEqual((c.ge_bluetooth_saved(),c.ge_bluetooth_now()),(1,1))

if __name__=='__main__':unittest.main()
