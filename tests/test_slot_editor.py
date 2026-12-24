import ctypes as ct
import math
import os
from pathlib import Path
import struct
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
import settings_nav
sys.path.insert(0,str(Path(__file__).resolve().parent))
import frost_layout as L
def bits(x):return struct.unpack('<I',struct.pack('<f',x))[0]

class SlotEditorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lib=ct.CDLL(str(build(ROOT/('build/generic_editor.dll' if os.name=='nt' else 'build/generic_editor.so'),
            ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        cls.lib.ge_turn.argtypes=[ct.c_int]
        cls.lib.ge_queue_raw.argtypes=[ct.c_uint,ct.c_uint,ct.c_int]
        cls.lib.ge_wire.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint8),ct.c_uint]
        cls.lib.ge_actual_value.restype=ct.c_float
        settings_nav.open_on_first_row(cls.lib)
    def setUp(self):self.lib.ge_init()
    def test_block_menu_opens_on_the_effect(self):
        """2026-12-05: the block menu opens on the effect itself (a press there picks another); one turn on is the
        first control."""
        c=self.lib;self.settle();c._raw_press();self.assertEqual(c.ge_view(),1);self.assertEqual(c.ge_paint(),0)
        c._raw_press();self.assertEqual(c.ge_view(),8)              # the effect picker (TYPE_MODEL)
        c.ge_foot();c.ge_foot();self.assertEqual(c.ge_view(),1)
        c._raw_press();self.assertEqual(c.ge_view(),8)              # still on the effect
    def settle(self,n=100):
        for _ in range(n):
            self.lib.ge_pump(1)
            if self.lib.ge_ready():return
        self.fail('editor did not become coherent/idle')
    def wire(self,cmd,p):
        a=(ct.c_uint8*len(p))(*p);self.assertEqual(self.lib.ge_wire(cmd,a,len(p)),1)
    def remote_route(self,types=(0,1,2,3,255,255),order=(0,1,2,3,4,5),pre=3,token=8000):
        """Route write 0x7f42; six-entry types/order, extended with EMPTY blocks in place."""
        self.wire(0x7f42,struct.pack('<HH4I%dB%dx'%(2*L.N,L.ROUTE_PAD),0x7f42,L.ROUTE_WRITE,1,token,self.lib.ge_actual_revision(),pre,
                                     *L.slots(*types[:6]),*L.ext_order(order)))
    def remote_parameter(self,slot,type,p,value,token=9000):
        self.wire(0x7f40,struct.pack('<HH8I',0x7f40,36,1,token,1,self.lib.ge_actual_revision(),slot,type,p,bits(value)))
    def select(self,slot):
        c=self.lib
        self.assertEqual(c.ge_view(),0)
        for _ in range(16):   # up to one turn per block (nine on a nine-slot pedal)
            if c.ge_selected()==slot:return
            c.ge_turn(1)
        self.fail('slot not selectable')
    def home_bypass(self,reopen=False):
        """Footswitch is BACK inside menus: step back to Chain, tap there to
        bypass the selected block, and optionally reopen its PARA menu."""
        c=self.lib
        for _ in range(6):
            if c.ge_view()==0:break
            c.ge_foot()
        self.assertEqual(c.ge_view(),0);c.ge_foot();self.settle()
        if reopen:c.ge_press()
    def test_initial_snapshot_is_coherent_and_does_not_overwrite_dsp(self):
        c=self.lib;c.ge_pump(1)
        self.assertFalse(c.ge_ready());self.assertEqual([c.ge_type(i) for i in range(6)],[255]*6)
        self.settle()
        self.assertEqual([c.ge_type(i) for i in range(6)],[0,1,2,3,255,255])
        self.assertEqual([c.ge_enabled(i) for i in range(6)],[1,1,1,1,0,0])
        self.assertEqual(c.ge_actual_revision(),1);self.assertEqual(c.ge_mutations(),0)
        self.assertEqual(c.ge_selected(),1);self.assertEqual(c.ge_view(),0)
        self.assertEqual(c.ge_paint(),0)
    def test_para_parameter_edit_and_foot_only_selected_slot(self):
        c=self.lib;self.settle();c.ge_press();c.ge_press();c.ge_turn(3)
        self.settle();self.assertAlmostEqual(c.ge_actual_value(1,0),10**(-5+4*.53),places=9)
        self.assertEqual(c.ge_value(1,0),53)
        before=[c.ge_actual_enabled(i) for i in range(6)]
        c.ge_foot();self.assertEqual(c.ge_view(),1)          # VALUE -> PARAMETERS, no bypass
        c.ge_foot();self.assertEqual(c.ge_view(),0)          # PARAMETERS -> Chain
        self.settle();self.assertEqual([c.ge_actual_enabled(i) for i in range(6)],before)
        self.assertEqual(c.ge_value(1,0),53)
        c.ge_foot();self.settle()
        after=[c.ge_actual_enabled(i) for i in range(6)]
        self.assertEqual(after,[before[i] if i!=1 else 0 for i in range(6)])
        self.assertTrue(c.ge_muted());self.assertEqual(c.ge_paint(),0)
    def test_footswitch_contact_bounce_toggles_once(self):
        """A bouncing switch must toggle the selected block exactly once per
        press: bounce on the press and on the release (a release bounce after a
        normal 80 ms hold used to count as a second press and revert the
        toggle), and fast repeated taps each still count."""
        c=self.lib;self.settle();start=c.ge_actual_enabled(1)
        def tap(hold=80):
            for down,ms in ((1,60),(0,2),(1,2),(0,hold),(1,3),(0,2),(1,2),(0,2)):c.ge_foot_edge(down,ms)
            c.ge_tick_draw()
        for n in range(1,7):
            tap();self.assertEqual(c.ge_enabled(1),(start+n)%2,n)
        self.settle();self.assertEqual(c.ge_actual_enabled(1),start)
        # a clean tap shorter than the lock still releases (applied from fw_draw)
        c.ge_foot_edge(1,60);c.ge_foot_edge(0,10);self.assertEqual(c.ge_enabled(1),start)
        c.ge_advance(30);c.ge_tick_draw();self.assertEqual(c.ge_enabled(1),1-start)   # toggles on the (held-back) release
        c.ge_foot_edge(1,60);self.assertEqual(c.ge_enabled(1),1-start) # the next press waits for its release
        c.ge_foot_edge(0,60);self.settle();self.assertEqual(c.ge_actual_enabled(1),start)
    def pick(self,category,model,drop=None):
        """Category-then-model picker gesture from an EMPTY slot (UTILITY/CAB,
        EMPTY is entry 4 there): the title bar (an empty block opens on it), category list, model list."""
        c=self.lib;c.ge_press();c.ge_press();c.ge_turn(category-6);c.ge_press()
        c.ge_turn(model-(4 if category==6 else 0))
        if drop:c.ge_drop(*drop)
        c.ge_press()
    def test_empty_slot_type_picker_and_new_type_defaults(self):
        c=self.lib;self.settle();self.select(4)
        self.pick(6,0) # EMPTY -> UTILITY / CAB: GAIN
        self.assertEqual(c.ge_type(4),255) # no optimistic replacement before confirmation
        self.settle();self.assertEqual((c.ge_type(4),c.ge_actual_type(4)),(0,0))
        self.assertEqual(c.ge_actual_enabled(4),1)   # a new effect starts on
        self.home_bypass();self.assertEqual(c.ge_actual_enabled(4),0)
        self.assertEqual(c.ge_value_raw(4,0),0)   # new GAIN defaults to 0 dB
        self.assertEqual(c.ge_paint(),0)
    def test_rainsel_picked_after_a_split_joins_the_paths_at_unity(self):
        """2026-12-16: a RAINSEL chosen on the pedal after a SPLIT that nothing has joined yet is the JOIN of the two
        paths: DRY (path A) and WET (path B) start at 100, so joining keeps SPLIT's levels. Anywhere else it keeps its
        own 50 / 50, and a RAINSEL already in a stored chain keeps its values."""
        SPLIT,RAINSEL=84,79
        c=self.lib
        for types,join in (((0,SPLIT,2,3,255,255),1),((0,1,2,3,255,255),0),((0,SPLIT,2,RAINSEL,255,255),0)):
            c.ge_init();self.settle();self.remote_route(types=types);c.ge_pump(40);self.settle()
            self.select(4);self.pick(6,8);self.settle()      # UTILITY / CAB: RAINSEL
            for _ in range(4):c.ge_pump(10);self.settle()
            self.assertEqual((c.ge_type(4),c.ge_actual_type(4)),(RAINSEL,RAINSEL),types)
            want=100. if join else 50.
            self.assertEqual((c.ge_actual_value(4,0),c.ge_actual_value(4,1)),(want,want),types)
            self.assertEqual((c.ge_value(4,0),c.ge_value(4,1)),(int(want),int(want)),types)
    def test_instrument_bass_starts_a_picked_guitar_model_on_bass(self):
        """GLOBAL SETTINGS > AUDIO > INSTRUMENT BASS: a guitar model picked for a block on the pedal starts with its INSTR
        (the last control) at BASS; with GTR (the default) it starts at GTR. The blocks already in the chain keep theirs."""
        c=self.lib;c.ge_human_name.restype=ct.c_char_p
        try:
            for bass in (0,1):
                c.ge_init();self.settle();c.ge_set_bass_input(bass)
                self.select(4);self.pick(0,0);self.settle()          # OVERDRIVE: its first model
                for _ in range(4):c.ge_pump(10);self.settle()
                t=c.ge_type(4);n=c.ge_human_count(t)
                self.assertEqual(c.ge_actual_type(4),t);self.assertEqual(c.ge_human_name(t,n-1),b'INSTR',t)
                self.assertEqual(c.ge_value(4,n-1),bass,t);self.assertEqual(c.ge_actual_value(4,n-1),float(bass),t)
                for s in range(4):self.assertEqual(c.ge_actual_type(s),c.ge_type(s))
        finally:c.ge_set_bass_input(0)
    def test_the_chain_shows_a_join_of_split_paths_as_a_plus_b(self):
        """A RAINSEL that joins a SPLIT's paths reads A+B on the chain; before a SPLIT, or a second RAINSEL after the
        join, it keeps its utility tag."""
        SPLIT,RAINSEL=84,79
        c=self.lib;c.ge_chain_tag.restype=ct.c_char_p
        for types,tags in (((RAINSEL,SPLIT,2,RAINSEL,RAINSEL,255),(b'UTL',b'UTL',b'EQ',b'A+B',b'UTL')),
                           ((SPLIT,RAINSEL,SPLIT,2,RAINSEL,255),(b'UTL',b'A+B',b'UTL',b'EQ',b'A+B'))):
            c.ge_init();self.settle();self.remote_route(types=types);c.ge_pump(40);self.settle()
            self.assertEqual(tuple(c.ge_chain_tag(s) for s in range(5)),tags,types)
    def test_position_reorders_display_but_keeps_stable_selected_identity(self):
        c=self.lib;self.settle();c.ge_press();c.ge_turn(1);c.ge_press();c.ge_turn(3);c.ge_press()   # POSITION: the first row after the knob
        self.settle()
        self.assertEqual([c.ge_order(i) for i in range(6)],[0,2,3,4,1,5])
        self.assertEqual(c.ge_selected(),1)
        self.home_bypass(reopen=True);self.assertEqual(c.ge_actual_enabled(1),0)
        self.assertEqual(c.ge_actual_enabled(2),1)
        c.ge_turn(c.ge_row_total()-1);c.ge_press() # BACK row (the last) -> chain
        self.assertEqual(c.ge_view(),0);c.ge_turn(-1)
        self.assertEqual(c.ge_selected(),4) # adjacent route position, not slot ID arithmetic
        mutations=c.ge_mutations();c.ge_foot();c.ge_pump(10)
        self.assertEqual(c.ge_mutations(),mutations)
    ROW_PARAM,ROW_CAB,ROW_TYPE,ROW_POSITION,ROW_REMOVE,ROW_BACK,ROW_PRESETS=range(7)
    def test_footswitch_is_back_in_effect_and_global_menus(self):
        CHAIN,PARAMETERS,VALUE,TYPE_CATEGORY,TYPE_MODEL,SETTINGS,SETTINGS_VALUE=0,1,2,7,8,9,10
        c=self.lib;self.settle();enabled=[c.ge_enabled(i) for i in range(6)]
        types=[c.ge_type(i) for i in range(6)];mutations=c.ge_mutations()
        c.ge_press();c.ge_turn(-1)          # the title bar (no TYPE row since 2026-12-03)
        c.ge_press();self.assertEqual(c.ge_view(),TYPE_MODEL);c.ge_turn(1)  # straight into the block's category (2026-12-04)
        c.ge_foot();self.assertEqual(c.ge_view(),TYPE_CATEGORY)            # model list -> categories
        c.ge_foot();self.assertEqual(c.ge_view(),PARAMETERS)               # categories -> menu, on the effect (2026-12-05)
        c.ge_turn(c.ge_human_count(c.ge_type(c.ge_selected()))+1);self.assertEqual(c.ge_row_kind(c.ge_parameter()),3)
        c.ge_press();self.assertEqual(c.ge_view(),VALUE);c.ge_turn(2)   # POSITION choice
        c.ge_foot();self.assertEqual(c.ge_view(),PARAMETERS)               # cancels the pending choice
        c.ge_foot();self.assertEqual(c.ge_view(),CHAIN)
        c.ge_pump(10);self.settle()
        self.assertEqual([c.ge_type(i) for i in range(6)],types)
        self.assertEqual([c.ge_enabled(i) for i in range(6)],enabled)    # no bypass from a menu
        self.assertEqual([c.ge_order(i) for i in range(6)],[0,1,2,3,4,5])
        self.assertEqual(c.ge_mutations(),mutations)
        c.ge_long_press();self.assertEqual(c.ge_view(),SETTINGS)
        c.ge_press();self.assertEqual(c.ge_settings_menu(),1)               # AUDIO submenu
        c.ge_turn(1);c.ge_press();self.assertEqual(c.ge_view(),SETTINGS_VALUE);c.ge_turn(-3)   # OUTPUT LEVEL
        c.ge_foot();self.assertEqual(c.ge_view(),SETTINGS)                  # value kept, menu stays
        self.assertEqual(c.ge_global(1),97)
        c.ge_foot();self.assertEqual(c.ge_view(),SETTINGS);self.assertEqual(c.ge_settings_menu(),0)   # AUDIO -> GLOBAL SETTINGS
        c.ge_foot();self.assertEqual(c.ge_view(),CHAIN);self.settle()       # saved and left
        self.assertEqual(c.ge_global(1),97)
        self.assertEqual([c.ge_enabled(i) for i in range(6)],enabled)
        self.assertEqual(c.ge_paint(),0)
    def test_para_reaches_every_block_and_every_position(self):
        """Nine slots (2026-12-01, user report): PARA on CHAIN wrapped after block 6, and POSITION
        only offered 1..6."""
        c=self.lib;self.settle();N=L.N
        for i in range(N):                                   # every slot an effect: an empty slot past the first is hidden
            if c.ge_type(i)==255:c.ge_type_change(i,0);self.settle()
        self.assertNotIn(255,[c.ge_type(i) for i in range(N)])
        start=c.ge_selected();pos0=[c.ge_order(i) for i in range(N)].index(start)
        seen=[]
        for _ in range(N+1):c.ge_turn(1);seen.append(c.ge_selected())   # N blocks and the title bar (it keeps the selection)
        self.assertEqual(sorted(set(seen)),list(range(N)));self.assertEqual(seen[-1],start)   # every block, then back
        c.ge_press();n=c.ge_human_count(c.ge_type(start));c.ge_turn(n)
        self.assertEqual(c.ge_row_kind(c.ge_parameter()),self.ROW_POSITION)
        c.ge_press();self.assertEqual(c.ge_choice(),pos0)
        c.ge_turn(N-1-pos0);self.assertEqual(c.ge_choice(),N-1)                         # position N
        c.ge_turn(1);self.assertEqual(c.ge_choice(),0)                                   # then 1
        c.ge_turn(-1);c.ge_press();c.ge_pump(20);self.settle()
        self.assertEqual(c.ge_order(N-1),start)
    def test_chain_shows_one_empty_slot(self):
        """2026-12-06 (as the website): of the empty slots the chain shows, and PARA stops on, only the first in
        chain order; the effects all."""
        c=self.lib;self.settle();N=L.N
        order=[c.ge_order(i) for i in range(N)];types=[c.ge_type(i) for i in range(N)]
        empties=[s for s in order if types[s]==255];self.assertGreater(len(empties),1)
        want={s for s in order if types[s]!=255}|{empties[0]}
        seen=set()
        for _ in range(2*N):c.ge_turn(1);seen.add(c.ge_selected())
        self.assertEqual(seen,want)
    def test_remove_effect_row_asks_then_empties_only_the_selected_slot(self):
        c=self.lib;self.settle();c.ge_press()                 # PARA menu of slot 1
        n=c.ge_human_count(c.ge_type(1));self.assertEqual(c.ge_row_total(),n+5)   # no TYPE (the effect's block) or PRESETS (home title bar) rows
        self.assertEqual([c.ge_row_kind(n+k) for k in range(5)],[self.ROW_POSITION,self.ROW_REMOVE,7,8,self.ROW_BACK])   # ... CTL, ON/OFF, BACK
        c.ge_turn(n+1);c.ge_press();self.assertEqual(c.ge_view(),2);self.assertEqual(c.ge_paint(),0)   # CONFIRM?
        c.ge_turn(1);self.assertEqual(c.ge_view(),1);c.ge_pump(10);self.assertEqual(c.ge_type(1),1)        # turning cancels
        before=[c.ge_type(i) for i in range(6)]
        c.ge_press();c.ge_press();self.settle()
        self.assertEqual([c.ge_type(i) for i in range(6)],[255 if i==1 else before[i] for i in range(6)])
        self.assertEqual(c.ge_view(),1);self.assertEqual(c.ge_parameter(),0);self.assertEqual(c.ge_paint(),0)
        self.assertNotIn(self.ROW_REMOVE,[c.ge_row_kind(i) for i in range(c.ge_row_total())])  # an empty slot has nothing to remove
    def test_ir_cab_is_the_first_row(self):
        """2026-12-05: the cabinet opens on its IR selector (CAB), then its knobs (VOL, LOW CUT, HIGH CUT)."""
        c=self.lib;self.settle();self.select(3);c.ge_press()
        n=c.ge_human_count(c.ge_type(3));self.assertEqual(c.ge_row_total(),n+6)
        self.assertEqual(c.ge_row_kind(0),self.ROW_CAB);self.assertEqual(c.ge_row_kind(1),self.ROW_PARAM);self.assertEqual(c.ge_row_kind(n),self.ROW_PARAM)
        self.assertEqual(c.ge_row_kind(c.ge_row_total()-1),self.ROW_BACK);self.assertEqual(c.ge_paint(),0)
        c.ge_press();self.assertEqual(c.ge_view(),self.IR_LIST);c.ge_turn(1);self.assertEqual(c.ge_paint(),0)
        c.ge_foot();self.assertEqual(c.ge_view(),1)
    IR_LIST,NAM_LIST=17,16
    def open_cab_list(self):
        c=self.lib;self.settle();self.select(3);c.ge_press();c.ge_press()   # CAB is the cabinet's first control
        self.assertEqual(c.ge_view(),self.IR_LIST)
    def test_cab_ir_list_names_moves_applies_and_refuses_empty(self):
        c=self.lib;self.settle();c.ge_plant_ir(0,b'ROOM MIC');c.ge_plant_ir(2,b'Alpha');self.assertEqual(c.ge_ir_cab(3),0)
        self.open_cab_list();self.assertEqual(c.ge_paint(),0)           # opens on the current cab (00 NONE)
        c.ge_turn(1);c.ge_press();self.assertEqual(c.ge_view(),1);self.assertEqual(c.ge_ir_cab(3),1)   # 01 ROOM MIC, applied
        self.assertEqual(c.ge_row_kind(c.ge_parameter()),self.ROW_CAB);self.assertEqual(c.ge_paint(),0)
        c.ge_press();self.assertEqual(c.ge_view(),self.IR_LIST);c.ge_turn(1);c.ge_press()   # 02 is empty: refused
        self.assertEqual(c.ge_view(),self.IR_LIST);self.assertEqual(c.ge_ir_cab(3),1);self.assertEqual(c.ge_paint(),0)
        c.ge_turn(1);c.ge_press();self.assertEqual(c.ge_view(),1);self.assertEqual(c.ge_ir_cab(3),3)   # 03 ALPHA
        c.ge_press();c.ge_turn(-1);c.ge_turn(-1);c.ge_turn(-1);c.ge_foot();self.assertEqual(c.ge_view(),1)   # footswitch backs out unchanged
        self.assertEqual(c.ge_ir_cab(3),3)
        c.ge_press();self.assertEqual(c.ge_view(),self.IR_LIST)
        c.ge_turn(-3);c.ge_turn(-1)                      # opens on 03; back to 00 and one more wraps to BACK (the last row)
        c.ge_press();self.assertEqual(c.ge_view(),1);self.assertEqual(c.ge_ir_cab(3),3)   # BACK: no change
    def test_nam_model_list_sets_parameter_zero(self):
        c=self.lib;self.settle();c.ge_plant_native(0,5,b'jcm800');c.ge_plant_native(0,6,b'Fender')
        self.assertEqual(c.ge_type_change(3,33),1);self.settle();self.select(3);c.ge_press();self.assertEqual(c.ge_row_kind(0),self.ROW_PARAM)
        self.assertEqual(c.ge_parameter(),0);c.ge_press();self.assertEqual(c.ge_view(),self.NAM_LIST);self.assertEqual(c.ge_paint(),0)
        c.ge_turn(5);c.ge_press();self.assertEqual(c.ge_view(),1);self.settle();self.assertEqual(c.ge_value(3,0),5)
        c.ge_press();c.ge_turn(2);c.ge_press();self.assertEqual(c.ge_view(),self.NAM_LIST)   # 07 is empty: refused, still model 5
        self.assertEqual(c.ge_value(3,0),5);c.ge_turn(-1);c.ge_press();self.settle();self.assertEqual(c.ge_value(3,0),6)
        self.assertEqual(c.ge_view(),1);self.assertEqual(c.ge_paint(),0)
    def test_remote_route_duplicates_and_foreign_values_are_imported(self):
        c=self.lib;self.settle()
        self.remote_route(types=(2,0,2,3,255,255),order=(3,2,1,0,4,5),pre=1)
        c.ge_pump(40);self.settle()
        self.assertEqual([c.ge_order(i) for i in range(L.N)],list(L.ext_order((3,2,1,0,4,5))))
        self.assertEqual(c.ge_type(0),2);self.assertEqual(c.ge_type(2),2)
        self.assertEqual(c.ge_queue_raw(0,2,250),1);self.settle()
        self.assertAlmostEqual(c.ge_actual_value(0,2),.25)
        self.assertEqual(c.ge_actual_value(2,2),1.)
        self.remote_parameter(0,2,2,.5);c.ge_pump(30);self.settle()
        self.assertEqual(c.ge_value_raw(0,2),500)
    def test_raw_snapshot_values_are_not_quantized_by_bypass_edits(self):
        c=self.lib;self.settle();value=1.2345
        self.remote_parameter(3,3,0,value);c.ge_pump(30);self.settle()
        self.assertEqual(c.ge_raw(3,0),bits(value));self.assertEqual(c.ge_value_raw(3,0),1235)
        self.select(3);c.ge_foot();self.settle()
        self.assertEqual(bits(c.ge_actual_value(3,0)),bits(value))
    def test_lost_route_request_reply_and_wrong_token_recover_without_double_apply(self):
        c=self.lib
        for mode in (1,2,3):
            c.ge_init();self.settle();revision=c.ge_actual_revision()
            c.ge_drop(1,mode);self.assertEqual(c.ge_type_change(4,0),1)
            self.settle(150)
            self.assertEqual(c.ge_type(4),0)
            self.assertEqual(c.ge_actual_revision(),revision+1)
            self.assertEqual(c.ge_mutations(),2)
    def test_coherent_refresh_discards_torn_epoch_and_malformed_snapshots(self):
        c=self.lib
        for poison in (1,2,3):
            c.ge_init();c.ge_poison(poison);c.ge_pump(2)
            self.assertFalse(c.ge_ready())
            self.assertEqual([c.ge_type(i) for i in range(6)],[255]*6)
            self.settle();self.assertEqual(c.ge_type(0),0)
        c.ge_init();c.ge_pump(2) # route plus slot 0, still no published snapshot
        self.remote_parameter(0,0,0,2.)
        self.settle();self.assertEqual(c.ge_value_raw(0,0),2000)
    def test_newer_intent_survives_ack_and_type_changes_drop_old_parameter_intent(self):
        c=self.lib;self.settle();c.ge_queue_raw(0,0,1500)
        self.assertEqual(c.ge_prepare(),36)
        c.ge_queue_raw(0,0,1750);c.ge_deliver();self.settle()
        self.assertAlmostEqual(c.ge_actual_value(0,0),1.75)
        c.ge_queue_raw(0,0,1500);self.assertEqual(c.ge_prepare(),36)
        self.remote_route(types=(2,1,2,3,255,255),token=8001);c.ge_deliver()
        c.ge_pump(40);self.settle()
        self.assertEqual(c.ge_type(0),2)
        self.assertEqual(c.ge_actual_value(0,0),1.) # no old GAIN edit applied as EQ LOW
    def test_route_conflict_is_not_blindly_rebased_and_capacity_is_bounded(self):
        c=self.lib;self.settle();c.ge_queue_raw(0,0,1500);c.ge_type_change(4,0)
        self.assertEqual(c.ge_prepare(),36) # flush prior parameter before route
        self.remote_route(pre=0);c.ge_deliver();c.ge_pump(50);self.settle()
        self.assertEqual(c.ge_type(4),255);self.assertEqual(c.ge_route_state(),0)
        self.assertEqual(c.ge_error(),2)
        c.ge_init();self.settle();mutations=c.ge_mutations()              # slot 3 has the one cabinet a chain can have
        q=(ct.c_uint8*4)(0x7e,0x17,4,3);o=(ct.c_uint8*100)();c.ge_host.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint,ct.POINTER(ct.c_uint8)]
        self.assertEqual(c.ge_host(q,4,o),3);self.assertEqual(o[2],0)
        c.ge_pump(10);self.assertEqual(c.ge_mutations(),mutations);self.assertEqual(c.ge_type(4),255)
    def test_noop_route_and_lost_parameter_reply_complete_once(self):
        c=self.lib;self.settle();revision=c.ge_actual_revision()
        self.assertEqual(c.ge_type_change(0,0),1);self.settle()
        self.assertEqual(c.ge_actual_revision(),revision+1)
        for mode in (1,2,3):
            c.ge_init();self.settle();revision=c.ge_actual_revision()
            c.ge_drop(1,mode);c.ge_queue_raw(3,0,1250);self.settle()
            self.assertEqual(c.ge_actual_revision(),revision+1)
            self.assertEqual(c.ge_value_raw(3,0),1250);self.assertEqual(c.ge_mutations(),2)
            self.assertAlmostEqual(c.ge_actual_value(3,0),1.25)
    def test_reconnect_discards_uncertain_mutation_at_boot_boundary(self):
        c=self.lib;self.settle();c.ge_drop(1,1);c.ge_queue_raw(0,0,1750);c.ge_tick()
        self.assertFalse(c.ge_ready());self.assertEqual(c.ge_mutations(),1)
        c.ge_dsp_reset();self.settle()
        self.assertEqual(c.ge_value_raw(0,0),0);self.assertEqual(c.ge_actual_revision(),1)
        self.assertEqual(c.ge_mutations(),1) # old uncertain write is never replayed into the new boot
    def test_fast_para_turns_move_a_value_in_tens(self):
        # slow turns: one step each; from the third quick turn the same way, ten steps a detent on round tens
        c=self.lib;self.settle();c.ge_press();c.ge_press()
        for want in (51,52):c.ge_turn(1);self.assertEqual(c.ge_value(1,0),want)
        c.ge_turn(1);self.assertEqual(c.ge_value(1,0),60)
        c.ge_turn(2);self.assertEqual(c.ge_value(1,0),80)
        c.ge_advance(200);c.ge_turn(1);self.assertEqual(c.ge_value(1,0),81)   # a pause: back to single steps
        c.ge_advance(200);c.ge_turn(-1);c.ge_turn(-1);self.assertEqual(c.ge_value(1,0),79)
        c.ge_turn(-1);self.assertEqual(c.ge_value(1,0),70)
        c.ge_turn(-9);self.assertEqual(c.ge_value(1,0),0)                     # held at the minimum
    def test_overdrive_picker_parameters_and_selected_bypass(self):
        c=self.lib;self.settle();self.select(4)
        self.pick(0,7);self.settle() # OVERDRIVE category: generic DRIVE after the five models, YELLOW and CLEARDRV
        self.assertEqual(c.ge_type(4),4);self.assertEqual(c.ge_enabled(4),1)
        self.assertEqual([c.ge_value(4,p) for p in range(3)],[16,50,25])
        self.home_bypass(reopen=True)
        for p,value in enumerate((20,54,29)):
            c.ge_press();c.ge_turn(4)
            if p==2:c.ge_drop(1,1)
            self.settle();c.ge_press()
            self.assertEqual(c.ge_value(4,p),value)
            self.assertAlmostEqual(c.ge_actual_value(4,p),(4.8,.54,.58)[p],places=6)
            self.assertEqual(c.ge_paint(),0)
            c.ge_turn(1)
        self.home_bypass();self.assertEqual(c.ge_enabled(4),1)
        self.assertEqual([c.ge_enabled(i) for i in range(4)],[1]*4)
        self.assertTrue(c.ge_muted())
    def test_delay_picker_parameters_retries_and_capacity(self):
        c=self.lib;self.settle();self.select(4)
        self.pick(2,2,drop=(1,1));self.settle() # DELAY category, generic DELAY last
        self.assertEqual(c.ge_type(4),5);self.assertEqual(c.ge_enabled(4),1)
        self.assertEqual([c.ge_value(4,p) for p in range(3)],[250,37,30])
        self.home_bypass(reopen=True)
        for p,value in enumerate((270,41,34)):
            c.ge_press();c.ge_turn(4);self.settle();c.ge_press()
            self.assertEqual(c.ge_value(4,p),value)
            self.assertAlmostEqual(c.ge_actual_value(4,p),(270.,.3895,.34)[p],places=6)
            self.assertEqual(c.ge_paint(),0);c.ge_turn(1)
        before=c.ge_mutations();self.assertEqual(c.ge_type_change(5,5),0)
        c.ge_pump(10);self.assertEqual(c.ge_mutations(),before);self.assertEqual(c.ge_error(),6);self.assertEqual(c.ge_clash(),5)   # MEMORY IN USE, DELAY holds it
        self.home_bypass();self.assertEqual(c.ge_enabled(4),1)
        self.assertEqual([c.ge_enabled(i) for i in range(4)],[1]*4);self.assertTrue(c.ge_muted())
    def test_chorus_flanger_picker_controls_and_negative_feedback_retry(self):
        c=self.lib
        for type,defaults,desired in ((6,[80,50,30],[100,54,34]),(7,[30,50,56],[50,54,-56])):
            c.ge_init();self.settle();self.select(4)
            self.pick(4,type+4,drop=(1,2));self.settle() # MODULATION: generic CHORUS/FLANGER after H-TREM, ROTARY, RING
            self.assertEqual(c.ge_type(4),type);self.assertEqual(c.ge_enabled(4),1)
            self.assertEqual([c.ge_value(4,p) for p in range(3)],defaults)
            self.home_bypass(reopen=True)
            for p,value in enumerate(desired):
                c.ge_press();c.ge_turn(-112 if type==7 and p==2 else 4)
                if p==2:c.ge_drop(1,1)
                self.settle();c.ge_press()
                self.assertEqual(c.ge_value(4,p),value)
                self.assertAlmostEqual(c.ge_actual_value(4,p),((1.,.54,.34) if type==6 else (.5,.54,-.504))[p],places=6)
                self.assertEqual(c.ge_paint(),0);c.ge_turn(1)
            self.home_bypass();self.assertEqual(c.ge_enabled(4),1)
            self.assertEqual([c.ge_enabled(i) for i in range(4)],[1]*4);self.assertTrue(c.ge_muted())
    def test_modulation_shared_capacity_is_two_across_types(self):
        c=self.lib;self.settle()
        self.assertEqual(c.ge_type_change(4,6),1);self.settle()
        self.assertEqual(c.ge_type_change(5,7),1);self.settle()
        before=c.ge_mutations();self.assertEqual(c.ge_type_change(0,6),0)
        c.ge_pump(10);self.assertEqual(c.ge_mutations(),before);self.assertEqual(c.ge_error(),3)
        self.assertEqual([c.ge_type(i) for i in range(6)],[0,1,2,3,6,7])
    def test_reverb_picker_parameters_retry_and_selected_bypass(self):
        c=self.lib;self.settle();self.select(4)
        self.pick(3,2,drop=(1,1));self.settle() # REVERB category, generic REVERB last
        self.assertEqual(c.ge_type(4),8);self.assertEqual(c.ge_enabled(4),1)
        self.assertEqual([c.ge_value(4,p) for p in range(3)],[79,50,25])
        self.home_bypass(reopen=True)
        for p,value in enumerate((83,54,29)):
            c.ge_press();c.ge_turn(4)
            if p==2:c.ge_drop(1,2)
            self.settle();c.ge_press()
            self.assertEqual(c.ge_value(4,p),value)
            self.assertAlmostEqual(c.ge_actual_value(4,p),(.7885,.46,.29)[p],places=6)
            self.assertEqual(c.ge_paint(),0);c.ge_turn(1)
        self.home_bypass();self.assertEqual(c.ge_enabled(4),1)
        self.assertEqual([c.ge_enabled(i) for i in range(4)],[1]*4);self.assertTrue(c.ge_muted())
    def test_reverb_capacity_rejects_second_instance_without_wire_mutation(self):
        c=self.lib;self.settle();self.assertEqual(c.ge_type_change(4,8),1);self.settle()
        before=c.ge_mutations();self.assertEqual(c.ge_type_change(5,8),0)
        c.ge_pump(10);self.assertEqual(c.ge_mutations(),before);self.assertEqual(c.ge_error(),6);self.assertEqual(c.ge_clash(),8)   # MEMORY IN USE, REVERB holds it
        self.assertEqual([c.ge_type(i) for i in range(6)],[0,1,2,3,8,255])
    def test_reconnect_imports_actual_state_and_ui_bounds_are_safe(self):
        c=self.lib;self.settle();c.ge_queue_raw(0,0,1750);self.settle()
        c.ge_dsp_reset();self.settle();self.assertEqual(c.ge_value_raw(0,0),0)
        self.assertEqual(c.ge_actual_revision(),1)
        c.ge_press();c.ge_press();c.ge_turn(2147483647);self.settle()
        self.assertEqual(c.ge_value_raw(1,0),100000)
        c.ge_turn(-2147483648);self.settle();self.assertEqual(c.ge_value_raw(1,0),10)
        c.ge_press();c.ge_turn(c.ge_row_total()-1);c.ge_press();c.ge_turn(-1) # BACK (after CTL) to chain, select gain
        self.assertEqual(c.ge_view(),0)
        c.ge_turn(2);c.ge_press() # EQ menu; scroll all rows and paint safely
        for _ in range(12):c.ge_turn(1);self.assertEqual(c.ge_paint(),0)
        self.assertTrue(c.ge_muted())

    def test_no_type_row_and_an_on_off_switch_before_back(self):
        """2026-12-05: the effect is picked from its block before the rows (no TYPE row); an ON/OFF switch comes
        just before BACK and a press switches the block; an empty block has none."""
        c=self.lib;self.settle();c.ge_press()
        self.assertNotIn(self.ROW_TYPE,[c.ge_row_kind(i) for i in range(c.ge_row_total())])
        self.assertEqual(c.ge_row_kind(c.ge_row_total()-2),8)
        slot=c.ge_selected();on=c.ge_enabled(slot)
        c.ge_turn(c.ge_row_total()-2);c.ge_press();self.settle()
        self.assertEqual((c.ge_view(),c.ge_enabled(slot)),(1,on^1));self.assertEqual(c.ge_paint(),0)
        c.ge_press();self.settle();self.assertEqual(c.ge_enabled(slot),on)
    def test_active_state_survives_preset_save_and_recall(self):
        c=self.lib;self.settle();c.ge_paint();self.settle();on=c.ge_actual_enabled(1)
        c.ge_foot();self.settle();self.assertEqual(c.ge_actual_enabled(1),1-on)         # the footswitch switches the selected block
        self.assertEqual(c.ge_flash_save(0),1);self.settle()
        c.ge_foot();self.settle();self.assertEqual(c.ge_actual_enabled(1),on)
        self.assertEqual(c.ge_flash_load(0),1);self.settle();self.assertEqual(c.ge_actual_enabled(1),1-on)

class SlowIdlePollTests(unittest.TestCase):
    """beta.12 on the pedal: the line-test build polls an idle DSP every 60 s.
    A website reorder whose read-back met the DSP mid-fade waited for that
    poll, leaving the editor (and the website) busy for up to a minute."""
    @classmethod
    def setUpClass(cls):
        cls.lib=ct.CDLL(str(build(ROOT/('build/generic_editor_slowpoll.dll' if os.name=='nt' else 'build/generic_editor_slowpoll.so'),
            ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'],flags=['-DFROST_EDITOR_POLL_MS=60000u'])))
    def test_reorder_read_back_retries_soon_while_the_dsp_fades(self):
        c=self.lib;c.ge_init()
        for _ in range(100):
            c.ge_pump(1)
            if c.ge_ready():break
        self.assertTrue(c.ge_ready())
        o=L.ext_order((0,1,3,2,4,5));self.assertEqual(c.ge_web_order((ct.c_uint8*L.N)(*o),L.N),1)   # move block 3 one place later
        for _ in range(25):                                # 0.5 s of 20 ms main-loop passes
            c.ge_pump(1)
            if c.ge_ready():break
        self.assertTrue(c.ge_ready(),'editor still busy after the DSP finished the reorder')
        self.assertEqual([c.ge_order(i) for i in range(6)],[0,1,3,2,4,5])
        self.assertEqual([c.ge_actual_order(i) for i in range(6)],[0,1,3,2,4,5])

if __name__=='__main__':unittest.main()
