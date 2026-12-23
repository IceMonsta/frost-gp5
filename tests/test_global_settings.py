"""Stage 2b global settings and home screens (docs/User%20Guide.md) through
the real controller and DSP code on a simulated controller flash: long press,
the settings menu, persistence, DSP sync (input gain, cabinet override, output
mode), Preset view, Stomp view, reset / factory reset, boot preset."""
import ctypes as ct,os,sys,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'tools'),str(ROOT/'tests')]
from host import build
import settings_nav
CHAIN,PARAMS,SETTINGS,SVALUE,SCONFIRM,PHOME,STOMP=0,1,9,10,11,12,13
IN_GAIN,OUT_LEVEL,OUT_MODE,CAB,BRIGHT,HOME,HOLD,VERSION,RESET,FACTORY,EQ_BASS,EQ_MIDDLE,EQ_TREBLE,TAP_NOTE,TEMPO_LIGHT,TAP_TEMPO,TAP_TARGET,BACK=range(18)
class GlobalSettingsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        c=cls.lib=ct.CDLL(str(build(ROOT/('build/global_settings.dll' if os.name=='nt' else 'build/global_settings.so'),ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        c.ge_actual_value.restype=ct.c_float;c.ge_preset_label.restype=ct.c_char_p
        settings_nav.open_on_first_row(c)
    def setUp(self):self.lib.ge_init();self.settle()
    def settle(self,n=300):
        for _ in range(n):
            self.lib.ge_pump(1);self.lib.ge_tick_draw()
            if self.lib.ge_ready():return
        self.fail('controller did not settle')
    def blocks(self,n=8):self.lib.ge_audio(n)
    def open_settings(self):
        c=self.lib;c.ge_long_press();self.assertEqual(c.ge_view(),SETTINGS);self.assertEqual(c.ge_paint(),0)
    def go_row(self,row):
        c=self.lib;settings_nav.go_row(c,row);self.assertEqual(c.ge_settings_row(),row)
    def set_value(self,row,turns):
        c=self.lib;self.go_row(row);c.ge_press();self.assertEqual(c.ge_view(),SVALUE);c.ge_turn(turns);self.assertEqual(c.ge_paint(),0);c.ge_press();self.assertEqual(c.ge_view(),SETTINGS)
    def leave(self):
        c=self.lib;self.go_row(BACK);c.ge_press();self.settle()
    def test_menu_tree_audio_display_system_and_eq_submenu(self):
        """32k: GLOBAL SETTINGS lists AUDIO, DISPLAY, FOOTSWITCH (2026-12-19), TAP TEMPO, SYSTEM and BACK; GLOBAL EQ
        is a submenu of AUDIO; BACK and the footswitch go up one level, back to
        the entry that was opened."""
        c=self.lib;self.open_settings()
        self.assertEqual((c.ge_settings_menu(),c.ge_settings_count()),(0,6))
        rows={}
        for top in range(5):
            settings_nav.top(c);settings_nav.turn_to(c,top);c.ge_press()
            rows[top]=[]
            for pos in range(c.ge_settings_count()):
                settings_nav.turn_to(c,pos);rows[top].append(c.ge_settings_row())
        N=settings_nav
        self.assertEqual(rows[0][:4]+rows[0][5:],[N.IN_GAIN,N.OUT_LEVEL,N.OUT_MODE,N.CAB]+([N.DIRECT_MONITOR] if hasattr(c,"ge_monitor_now") else [])+[N.INSTRUMENT,N.BACK])
        self.assertEqual(rows[1],[N.HOME,N.CHAIN,N.LIST,N.BRIGHT,N.BACK])
        self.assertEqual(rows[2],[N.FOOTSWITCH,N.HOLD,N.LED_ON,N.LED_OFF,N.BACK])   # the footswitch settings, out of DISPLAY
        self.assertEqual(rows[3],[N.TAP_TEMPO,N.TAP_NOTE,N.TAP_TARGET,N.TEMPO_LIGHT,N.BACK])
        self.assertEqual(rows[4],[N.FIRMWARE,N.VERSION]+([N.BLUETOOTH] if hasattr(c,"ge_bluetooth_now") else [])+([N.RESET] if hasattr(c,"ge_bluetooth_now") else [N.RESET,N.FACTORY])+[N.BACK])
        c.ge_press();self.assertEqual((c.ge_settings_menu(),c.ge_settings_pos()),(0,4))   # BACK -> top, on SYSTEM
        settings_nav.turn_to(c,3);c.ge_press();self.assertEqual(c.ge_settings_menu(),5)
        settings_nav.turn_to(c,4);c.ge_press();self.assertEqual((c.ge_settings_menu(),c.ge_settings_pos()),(0,3))   # on TAP TEMPO
        settings_nav.turn_to(c,2);c.ge_press();self.assertEqual(c.ge_settings_menu(),6)
        settings_nav.turn_to(c,4);c.ge_press();self.assertEqual((c.ge_settings_menu(),c.ge_settings_pos()),(0,2))   # on FOOTSWITCH
        settings_nav.top(c);settings_nav.turn_to(c,0);c.ge_press();settings_nav.turn_to(c,4);c.ge_press()
        self.assertEqual(c.ge_settings_menu(),4)
        self.assertEqual([(settings_nav.turn_to(c,p),c.ge_settings_row())[1] for p in range(4)],[N.EQ_BASS,N.EQ_MIDDLE,N.EQ_TREBLE,N.BACK])
        c.ge_press();self.assertEqual((c.ge_settings_menu(),c.ge_settings_pos()),(1,4))   # BACK -> AUDIO, on GLOBAL EQ
        c.ge_foot();self.assertEqual((c.ge_settings_menu(),c.ge_settings_pos()),(0,0))    # footswitch -> top, on AUDIO
        self.assertEqual(c.ge_view(),SETTINGS);self.assertEqual(c.ge_paint(),0)
        c.ge_foot();self.settle();self.assertEqual(c.ge_view(),CHAIN)
        self.open_settings();self.assertEqual((c.ge_settings_menu(),c.ge_settings_pos()),(0,0))   # reopens at the top
    def test_footswitch_led_colours(self):
        """FOOTSWITCH -> LED ON / LED OFF: EFFECT and DARK by default (2026-12-03: the light takes the selected
        block's colour, as on the screen), a chosen colour
        otherwise; the value being edited shows on the footswitch; the choice survives a restart; RESET SETTINGS
        brings back the defaults; EFFECT follows the selected effect's colour."""
        c=self.lib;N=settings_nav;LED=lambda r,g,b:0x01000000|r|(g<<8)|(b<<16)
        self.assertEqual((c.ge_led_choice(0),c.ge_led_choice(1)),(10,1))   # default: EFFECT / DARK (2026-12-04: an effect that is off is not lit)
        on=c.ge_enabled(c.ge_selected())
        self.open_settings();self.go_row(N.LED_ON);c.ge_press();c.ge_turn(3)    # EFFECT -> MINT -> GREEN -> BLUE
        self.assertEqual(c.ge_led(),LED(0,6,32))                   # shown on the footswitch while choosing
        c.ge_press();self.go_row(N.LED_OFF);c.ge_press();c.ge_turn(1);c.ge_turn(-1)  # DARK -> DIM BLUE -> DARK
        self.assertEqual(c.ge_led(),LED(0,0,0))
        c.ge_press();self.leave()
        self.assertEqual(c.ge_led(),LED(0,6,32) if on else LED(0,0,0))
        c.ge_foot();self.settle()                                  # the footswitch turns the selected effect the other way
        self.assertEqual(c.ge_led(),LED(0,0,0) if on else LED(0,6,32))
        c.ge_reboot();self.settle()
        self.assertEqual((c.ge_led_choice(0),c.ge_led_choice(1)),(2,1))
        self.open_settings();self.go_row(N.LED_ON);c.ge_press();c.ge_turn(-3)   # BLUE -> MINT -> EFFECT (wraps)
        self.assertEqual(c.ge_led_choice(0),10);effect=c.ge_led()
        self.assertTrue(effect&0x01000000 and effect not in (LED(0,6,32),1))
        c.ge_press();self.leave()
        self.open_settings();self.go_row(RESET);c.ge_press();c.ge_turn(1);c.ge_press();self.settle()
        self.assertEqual((c.ge_led_choice(0),c.ge_led_choice(1)),(10,1))   # back to EFFECT / DARK
    def test_empty_block_has_no_light(self):
        """2026-12-04: the footswitch is dark while an empty block is selected, whatever LED ON / LED OFF say."""
        c=self.lib;LED=lambda r,g,b:0x01000000|r|(g<<8)|(b<<16)
        empty=[s for s in range(9) if c.ge_type(s)==255]
        full=[s for s in range(9) if c.ge_type(s)!=255]
        if not empty:c.ge_type_change(8,255);empty=[8];full=[s for s in full if s!=8]
        c.ge_select(empty[0]);self.assertEqual(c.ge_led(),LED(0,0,0))
        c.ge_select(full[0])
        if c.ge_enabled(full[0]):self.assertNotEqual(c.ge_led(),LED(0,0,0))
    def test_signal_chain_size(self):
        """DISPLAY -> SIGNAL CHAIN: MEDIUM (the 2x3 grid) by default; SMALL / MEDIUM / LARGE wrap; the choice
        survives a restart; RESET SETTINGS brings back MEDIUM; every size paints the home screen."""
        c=self.lib;N=settings_nav
        self.assertEqual(c.ge_chain_size(),1)
        self.open_settings();self.go_row(N.CHAIN);c.ge_press();c.ge_turn(1);c.ge_press()
        self.assertEqual(c.ge_chain_size(),2)
        self.leave();self.settle();self.assertEqual(c.ge_view(),CHAIN);c.ge_paint()
        c.ge_reboot();self.settle();self.assertEqual(c.ge_chain_size(),2)
        self.open_settings();self.go_row(N.CHAIN);c.ge_press();c.ge_turn(1);c.ge_press()   # LARGE -> SMALL (wraps)
        self.assertEqual(c.ge_chain_size(),0);self.leave();self.settle();c.ge_paint()
        for s in range(6):c.ge_select(s);c.ge_paint()                                       # every block selected once
        self.open_settings();self.go_row(RESET);c.ge_press();c.ge_turn(1);c.ge_press();self.settle()
        self.assertEqual(c.ge_chain_size(),1)
    def test_stomp_home_hides_signal_chain(self):
        """2026-12-10: HOME = STOMP drops SIGNAL CHAIN (the chain grid size) from DISPLAY and FOOTSWITCH (BLOCK / CTL,
        2026-12-14) from the FOOTSWITCH menu (2026-12-19): both act only in CHAIN, which brings them back."""
        c=self.lib;N=settings_nav
        def display(menu=N.TOP_DISPLAY):
            N.top(c);N.turn_to(c,menu);c.ge_press()
            return [(N.turn_to(c,p),c.ge_settings_row())[1] for p in range(c.ge_settings_count())]
        self.open_settings();self.assertEqual(display()[:3],[N.HOME,N.CHAIN,N.LIST])
        self.assertEqual(display(N.TOP_FOOT)[:2],[N.FOOTSWITCH,N.HOLD])
        self.go_row(N.HOME);c.ge_press();c.ge_turn(1);c.ge_press()
        self.assertEqual(c.ge_settings_row(),N.HOME)
        self.assertEqual(display(),[N.HOME,N.LIST,N.BRIGHT,N.BACK])
        self.assertEqual(display(N.TOP_FOOT),[N.HOLD,N.LED_ON,N.LED_OFF,N.BACK])
        self.go_row(N.BRIGHT);self.assertEqual(c.ge_settings_row(),N.BRIGHT);c.ge_paint()
        self.go_row(N.LED_ON);self.assertEqual(c.ge_settings_row(),N.LED_ON);c.ge_paint()
        self.go_row(N.HOME);c.ge_press();c.ge_turn(1);c.ge_press()
        self.assertEqual(display()[:2],[N.HOME,N.CHAIN]);self.assertEqual(display(N.TOP_FOOT)[0],N.FOOTSWITCH);self.leave()
    def test_long_press_opens_settings_short_press_still_edits(self):
        c=self.lib;c.ge_press();self.assertEqual(c.ge_view(),PARAMS)
        c.ge_turn(c.ge_row_total()-1);c.ge_press();self.assertEqual(c.ge_view(),CHAIN)    # BACK row (the last) returns home
        self.open_settings();self.leave();self.assertEqual(c.ge_view(),CHAIN)
    def test_settings_edit_clamp_persist_and_reach_the_dsp(self):
        c=self.lib;self.open_settings()
        self.set_value(IN_GAIN,-6);self.set_value(OUT_LEVEL,-25);self.set_value(OUT_MODE,1);self.set_value(CAB,1)
        self.set_value(BRIGHT,-3);self.assertEqual(c.ge_backlight(),70)
        self.set_value(IN_GAIN,-40);self.assertEqual(c.ge_global(0),-20)    # clamps at -20 dB
        self.set_value(IN_GAIN,14);self.set_value(BRIGHT,-20);self.assertEqual(c.ge_global(4),0);self.assertEqual(c.ge_backlight(),1)  # 0 % keeps a faint light
        self.leave();self.blocks(8);self.settle();self.blocks(8)
        self.assertEqual([c.ge_global(i) for i in range(6)],[-6,75,1,1,0,0])
        self.assertEqual(c.ge_dsp_global(3),-60);self.assertAlmostEqual(c.ge_dsp_global(0),501,delta=1);self.assertEqual(c.ge_dsp_global(1),1);self.assertEqual(c.ge_dsp_global(2),1)
        c.ge_reboot();self.settle();self.blocks(8);self.settle();self.blocks(8)
        self.assertEqual([c.ge_global(i) for i in range(6)],[-6,75,1,1,0,0]);self.assertEqual(c.ge_backlight(),1)
        self.assertEqual(c.ge_dsp_global(3),-60);self.assertEqual(c.ge_dsp_global(1),1)
    def test_output_mode_cycles_three_ways_persists_and_loads_old_records(self):
        """AUDIO -> OUTPUT MODE: MONO -> STEREO -> BALANCED wraps in both directions and
        prints BALANCED; BALANCED reaches the DSP as bit 2 with bit 0 clear, survives a
        restart, and records written with the older values 0 (MONO) and 1 (STEREO) still
        load unchanged."""
        c=self.lib;c.ge_out_mode_text.restype=ct.c_char_p
        c.ge_files_get.argtypes=[ct.POINTER(ct.c_uint8)];c.ge_files_set.argtypes=[ct.POINTER(ct.c_uint8)]
        self.assertEqual((c.ge_global(2),c.ge_out_mode_text()),(0,b'MONO'))
        self.open_settings();self.go_row(OUT_MODE);c.ge_press();self.assertEqual(c.ge_view(),SVALUE)
        for mode,label in ((1,b'STEREO'),(2,b'BALANCED'),(0,b'MONO')):
            c.ge_turn(1);self.assertEqual(c.ge_global(2),mode);self.assertEqual(c.ge_out_mode_text(),label)
        c.ge_turn(-1);self.assertEqual((c.ge_global(2),c.ge_out_mode_text()),(2,b'BALANCED'))   # wraps the other way
        c.ge_press();self.assertEqual(c.ge_view(),SETTINGS)
        self.leave();self.blocks(8);self.settle();self.blocks(8)
        self.assertEqual(c.ge_global(2),2);self.assertEqual(c.ge_dsp_global(2),4)   # balanced bit, stereo bit clear
        c.ge_reboot();self.settle();self.blocks(8);self.settle();self.blocks(8)
        self.assertEqual(c.ge_global(2),2);self.assertEqual(c.ge_dsp_global(2),4)
        for old,label in ((1,b'STEREO'),(0,b'MONO')):   # a record saved with the older value loads unchanged
            self.open_settings();self.set_value(OUT_MODE,(old-c.ge_global(2))%3);self.leave()
            image=(ct.c_uint8*c.ge_files_size())();c.ge_files_get(image);saved=bytes(image)
            self.open_settings();self.set_value(OUT_MODE,(2-old)%3);self.leave()
            self.assertEqual(c.ge_global(2),2)
            restored=(ct.c_uint8*len(saved))(*saved);c.ge_files_set(restored);c.ge_reboot();self.settle()
            self.assertEqual((c.ge_global(2),c.ge_out_mode_text()),(old,label))
    def test_cab_override_bypasses_ir_and_returns(self):
        c=self.lib;self.assertEqual(c.ge_actual_type(3),3)                   # default chain holds an IR
        self.open_settings();self.set_value(CAB,1);self.leave();self.blocks(8);self.settle();self.blocks(8)
        self.assertEqual(c.ge_dsp_global(1),1)
        self.open_settings();self.set_value(CAB,1);self.leave();self.blocks(8);self.settle();self.blocks(8)
        self.assertEqual(c.ge_dsp_global(1),0)
    def test_preset_view_para_and_foot_step_through_every_place(self):
        c=self.lib
        vals={}
        for i,v in ((2,1200),(5,1500),(9,1900)):
            c.ge_queue_raw(1,0,v);self.settle();vals[i]=c.ge_actual_value(1,0);self.assertEqual(c.ge_flash_save(i),1);self.settle()
        self.assertEqual(len(set(vals.values())),3)
        # 2026-12-05: the preset screen sits before block 1 (PARA back from the first block); LIST PRESETS starts there
        order=[c.ge_order(i) for i in range(9)];c.ge_turn(-(order.index(c.ge_selected())+1))
        self.assertEqual(c.ge_view(),PHOME);self.assertEqual(c.ge_paint(),0)
        self.assertEqual(c.ge_current_preset(),9)                               # the last saved
        c.ge_foot();self.settle();self.assertEqual(c.ge_current_preset(),10)    # an empty place: an empty chain
        self.assertEqual([c.ge_actual_type(i) for i in range(9)],[255]*9);self.assertEqual(c.ge_view(),PHOME)
        self.assertEqual(c.ge_flash_load(1),1);self.settle();c.ge_foot();self.settle();self.assertEqual(c.ge_current_preset(),2)
        self.assertEqual(c.ge_actual_value(1,0),vals[2]);self.assertEqual(c.ge_view(),PHOME)
        [(c.ge_foot(),self.settle()) for _ in range(3)];self.assertEqual(c.ge_current_preset(),5);self.assertEqual(c.ge_actual_value(1,0),vals[5])
        c.ge_turn(1);self.assertEqual(c.ge_view(),CHAIN);self.assertEqual(c.ge_selected(),order[0])   # PARA on: block 1
        c.ge_turn(-1);self.assertEqual(c.ge_view(),PHOME);self.assertEqual(c.ge_paint(),0)
        c.ge_reboot();self.settle()                                             # boots on the chain, not the list
        self.assertEqual(c.ge_view(),CHAIN)
    def test_stomp_view(self):
        c=self.lib;self.open_settings();self.set_value(HOME,1);self.leave();self.assertEqual(c.ge_view(),STOMP);self.assertEqual(c.ge_paint(),0)
        first=c.ge_selected();c.ge_turn(1);self.assertNotEqual(c.ge_selected(),first);self.assertEqual(c.ge_paint(),0)
        sel=c.ge_selected();before=c.ge_actual_enabled(sel);c.ge_foot();self.settle();self.assertEqual(c.ge_actual_enabled(sel),1-before)
        c.ge_press();self.assertEqual(c.ge_view(),PARAMS)
    def test_reset_settings_and_factory_reset_asks_twice(self):
        c=self.lib;c.ge_flash_save(0);self.settle();self.assertEqual(c.ge_store_preset(0),1)
        self.open_settings();self.set_value(IN_GAIN,5);self.set_value(HOME,1)
        self.go_row(RESET);c.ge_press();self.assertEqual(c.ge_view(),SCONFIRM);c.ge_press();self.assertEqual(c.ge_view(),SETTINGS)   # CANCEL default
        self.assertEqual(c.ge_global(0),5)
        c.ge_press();c.ge_turn(1);c.ge_press();self.assertEqual([c.ge_global(i) for i in range(6)],[0,100,0,0,100,0]);self.assertEqual(c.ge_store_preset(0),1)
        if hasattr(c,'ge_bluetooth_now'):return                                        # with USB audio there is no FACTORY RESET
        self.go_row(FACTORY);c.ge_press();c.ge_turn(1);c.ge_press();self.assertEqual(c.ge_view(),SCONFIRM)   # first YES: asks again
        self.assertEqual(c.ge_paint(),0);self.assertEqual(c.ge_store_preset(0),1)
        c.ge_press();self.assertEqual(c.ge_view(),SETTINGS);self.assertEqual(c.ge_store_preset(0),1)          # second ask: CANCEL default
        c.ge_press();c.ge_turn(1);c.ge_press();c.ge_turn(1);c.ge_press();self.assertEqual(c.ge_store_preset(0),0)
        self.go_row(VERSION);c.ge_press();self.assertEqual(c.ge_view(),SETTINGS)
    def test_last_preset_is_loaded_at_boot(self):
        c=self.lib;c.ge_queue_raw(1,0,1600);self.settle();want=c.ge_actual_value(1,0);c.ge_flash_save(7);self.settle()
        c.ge_queue_raw(1,0,1000);self.settle();c.ge_advance(11000);self.settle()   # debounced save of the current preset
        self.assertEqual(c.ge_global(6),7)
        c.ge_reboot();self.settle();self.blocks(8);self.settle()
        self.assertEqual(c.ge_current_preset(),7);self.assertEqual(c.ge_actual_value(1,0),want)
    def test_system_starts_with_read_only_firmware_frost_then_version(self):
        c=self.lib;c.ge_firmware_name.restype=ct.c_char_p
        self.open_settings();settings_nav.top(c);settings_nav.turn_to(c,settings_nav.TOP_SYSTEM);c.ge_press()
        self.assertEqual((c.ge_settings_pos(),c.ge_settings_row()),(0,settings_nav.FIRMWARE))
        self.assertEqual(c.ge_firmware_name(),b'FROST');c.ge_press();self.assertEqual(c.ge_view(),SETTINGS)
        c.ge_turn(1);self.assertEqual(c.ge_settings_row(),VERSION);c.ge_press();self.assertEqual(c.ge_view(),SETTINGS)
        self.assertEqual(c.ge_paint(),0)
    def test_release_version_is_complete_and_fits_settings_row(self):
        c=self.lib;c.ge_firmware_text.restype=ct.c_char_p
        label=c.ge_firmware_text().decode()
        from version import build_version
        self.assertEqual(label,build_version())
        self.assertGreaterEqual(153-6*len(label),15+6*len('VERSION')+6)
        self.open_settings();self.go_row(VERSION);self.assertEqual(c.ge_paint(),0)
    def test_output_eq_clamps_persists_and_reconciles_to_dsp(self):
        c=self.lib;self.open_settings()
        self.set_value(EQ_BASS,-50);self.set_value(EQ_MIDDLE,50);self.set_value(EQ_TREBLE,6)
        self.leave();self.blocks();self.settle();self.blocks()
        self.assertEqual([c.ge_global_eq(i) for i in range(3)],[-12,12,6])
        self.assertEqual([c.ge_dsp_eq(i) for i in range(3)],[-12,12,6])
        c.ge_reboot();self.settle();self.blocks();self.settle()
        self.assertEqual([c.ge_global_eq(i) for i in range(3)],[-12,12,6])
        self.assertEqual([c.ge_dsp_eq(i) for i in range(3)],[-12,12,6])

if __name__=='__main__':unittest.main()
