import ctypes as ct
import os
from pathlib import Path
import struct
import sys
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from host import build
sys.path.insert(0,str(Path(__file__).resolve().parent))
import frost_layout as L
from preset_wire import request,checksum,BEGIN,WRITE,COMMIT,STATUS

def bits(x):return struct.unpack('<I',struct.pack('<f',x))[0]

class PresetClientTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lib=ct.CDLL(str(build(ROOT/('build/preset_client.dll' if os.name=='nt' else 'build/preset_client.so'),
            ROOT/'tests/slot_editor_host.c',includes=[ROOT/'tests/stubs'])))
        c=cls.lib;c.ge_turn.argtypes=[ct.c_int];c.ge_queue_raw.argtypes=[ct.c_uint,ct.c_uint,ct.c_int]
        c.ge_wire.argtypes=[ct.c_uint,ct.POINTER(ct.c_uint8),ct.c_uint]
        c.ge_reply.argtypes=[ct.POINTER(ct.c_uint8),ct.c_uint]
        c.ge_actual_value.restype=c.ge_ir_coefficient.restype=ct.c_float
    def setUp(self):self.lib.ge_init();self.settle()
    def settle(self,n=400):
        for _ in range(n):
            self.lib.ge_pump(1)
            if self.lib.ge_ready():return
        self.fail(f'client did not settle: state {self.lib.ge_preset_state()} error {self.lib.ge_preset_error()}')
    def until(self,state,n=400):
        for _ in range(n):
            if self.lib.ge_preset_state()==state:return
            self.lib.ge_pump(1)
        self.fail(f'expected state {state}, got {self.lib.ge_preset_state()}')
    def wire(self,p):
        a=(ct.c_uint8*len(p))(*p);self.assertEqual(self.lib.ge_wire(int.from_bytes(p[:2],'little'),a,len(p)),1)
    def words(self,profile):return [self.lib.ge_bank_word(profile,i) for i in range(L.PRESET_WORDS)]
    def prepared(self):return tuple(self.lib.ge_prepared_word(i) for i in range(12))
    def test_chain_too_big_refuses_route_and_preset(self):
        """32h: the DSP refuses a route or preset whose effects do not fit its
        effect (overlay) memory; the old chain stays and the screen says why."""
        c=self.lib;c.ge_message.restype=ct.c_char_p
        try:
            before=[c.ge_actual_type(i) for i in range(6)];rev=c.ge_actual_revision()
            c.ge_full_type(5)                                   # "does not fit"
            self.assertEqual(c.ge_type_change(4,5),1);self.settle()
            self.assertEqual([c.ge_actual_type(i) for i in range(6)],before);self.assertEqual(c.ge_actual_revision(),rev)
            self.assertEqual(c.ge_error(),4);self.assertEqual(c.ge_message(),b'CHAIN TOO BIG')
            self.assertEqual(c.ge_preset_start(1),1)            # profile 1 holds type 5
            for _ in range(400):
                c.ge_pump(1)
                if not c.ge_preset_state() and c.ge_ready():break
            self.assertEqual(c.ge_preset_error(),2);self.assertEqual(c.ge_message(),b'CHAIN TOO BIG')
            self.assertEqual([c.ge_actual_type(i) for i in range(6)],before)
            c.ge_full_type(255)                                 # fits again: the same preset loads
            self.assertEqual(c.ge_preset_start(1),1);self.settle()
            self.assertFalse(c.ge_preset_error());self.assertEqual([c.ge_actual_type(i) for i in range(6)],[0,6,5,8,3,255])
        finally:c.ge_full_type(255)
    def draw(self,ms=0):
        c=self.lib;c.ge_advance(ms)
        for _ in range(12):c.ge_tick_draw()
    def test_dsp_limit_refuses_route_and_preset_with_popup(self):
        """32i: a chain whose measured-cost estimate exceeds the DSP budget is
        refused before it plays; the screen shows a DSP LIMIT popup for about
        2.5 s and the previous chain keeps running."""
        c=self.lib;c.ge_message.restype=ct.c_char_p
        try:
            before=[c.ge_actual_type(i) for i in range(6)];rev=c.ge_actual_revision()
            c.ge_load_budget(c.ge_load_chain()+1000)          # current chain fits, POG (110k) does not
            self.assertEqual(c.ge_type_change(4,28),1);self.settle()
            self.assertEqual([c.ge_actual_type(i) for i in range(6)],before);self.assertEqual(c.ge_actual_revision(),rev)
            self.assertEqual(c.ge_error(),5);self.assertEqual(c.ge_message(),b'DSP LIMIT')
            self.draw();self.assertEqual(c.ge_popup(),2)
            corner=c.ge_pixel(0);edge=c.ge_pixel(40*160+1);far=c.ge_pixel(79*160+159)
            self.assertEqual(corner,edge);self.assertEqual(corner,far)   # 2026-12-06: the warning fills the screen
            self.draw(2000);self.assertEqual(c.ge_popup(),2)   # still up after 2 s
            self.draw(700);self.assertEqual(c.ge_popup(),0)    # gone after ~2.5 s
            c.ge_load_budget(50000)                             # profile 1 cannot fit
            self.assertEqual(c.ge_preset_start(1),1)
            for _ in range(400):
                c.ge_pump(1)
                if not c.ge_preset_state() and c.ge_ready():break
            self.assertEqual(c.ge_preset_error(),3);self.assertEqual(c.ge_message(),b'DSP LIMIT')
            self.draw();self.assertEqual(c.ge_popup(),2)
            self.assertEqual([c.ge_actual_type(i) for i in range(6)],before)
            # 2026-12-08: turning PARA closes it at once and changes nothing under it
            view=c.ge_view();sel=c.ge_selected();muts=c.ge_mutations()
            c.ge_turn(1);self.draw(10);self.assertEqual(c.ge_popup(),0)
            self.assertEqual((c.ge_view(),c.ge_selected(),c.ge_mutations()),(view,sel,muts))
        finally:c.ge_load_budget(0xffffffff)
    def test_chain_too_big_popup(self):
        c=self.lib
        try:
            c.ge_full_type(5);self.assertEqual(c.ge_type_change(4,5),1);self.settle()
            self.draw();self.assertEqual(c.ge_popup(),1)
        finally:c.ge_full_type(255)
    def test_memory_in_use_popup_names_the_block(self):
        """2026-12-20: a block that needs a memory another block holds (a second delay-class block beside
        DELAY, ANT DELAY beside it) is refused on the pedal with a MEMORY IN USE popup that names the block in
        the way; the website's refusal reason stays 0 (it shows its own 'Shares with' hint)."""
        c=self.lib;c.ge_message.restype=ct.c_char_p
        self.assertEqual(c.ge_type_change(4,5),1);self.settle()     # DELAY
        self.assertEqual(c.ge_type_change(5,8),1);self.settle()     # REVERB
        before=[c.ge_type(i) for i in range(9)];seen=c.ge_refusals()
        for kind in (68,73,75,109):          # SHIMMER, VERBITY2, CLEARCOAT, ANT DELAY: all need the delay ring
            self.assertEqual(c.ge_type_change(6,kind),0)
            self.assertEqual(c.ge_error(),6);self.assertEqual(c.ge_clash(),5);self.assertEqual(c.ge_message(),b'MEMORY IN USE')
            self.draw();self.assertEqual(c.ge_popup(),3)
            self.draw(2600);self.assertEqual(c.ge_popup(),0)
        self.assertEqual(c.ge_refusals(),seen+4)
        self.assertEqual([c.ge_type(i) for i in range(9)],before)
        self.assertEqual(c.ge_type_change(6,20),0);self.assertEqual(c.ge_clash(),8)   # SPRING beside REVERB
        self.assertEqual(c.ge_type_change(6,0),1);self.settle()                          # GAIN: no memory class
        self.assertEqual(c.ge_error(),0);self.assertEqual(c.ge_type(6),0)
        self.assertEqual(c.ge_type_change(4,68),1);self.settle()                         # SHIMMER in DELAY's place
        self.assertEqual(c.ge_type_change(6,109),1);self.settle()                        # ANT DELAY beside SHIMMER
        self.assertEqual(c.ge_type_change(7,109),0);self.assertEqual(c.ge_clash(),109)   # a second ANT DELAY
        self.assertEqual(c.ge_type_change(7,17),0);self.assertEqual(c.ge_clash(),109)    # DIGI beside SHIMMER, but ANT DELAY has the free end
        self.assertEqual(c.ge_type_change(6,0),1);self.settle()                          # ANT DELAY out
        self.assertEqual(c.ge_type_change(7,17),1);self.settle();self.assertEqual(c.ge_error(),0)   # 2026-12-20: DIGI in SHIMMER's free end
        self.assertEqual(c.ge_tail_cap(7),280);self.assertEqual(c.ge_tail_cap(4),0)       # its TIME stops at 280 ms there (SHIMMER STD, 2026-12-20 option 1)
        self.assertEqual(c.ge_type_change(6,42),0);self.assertEqual(c.ge_clash(),17)     # a second delay (TAPE) beside the pair
    def test_load_table_and_factory_bank(self):
        """Estimates from the pedal-measured 48 kHz table: every factory preset fits the budget; a chain that
        overloads the pedal does not."""
        import json
        c=self.lib;c.ge_load_estimate_modes.argtypes=[ct.POINTER(ct.c_uint),ct.POINTER(ct.c_uint)]
        def est(chain):   # a type, or (type, value of the parameter that sets its cost)
            pairs=[(b,255) if isinstance(b,int) else b for b in chain]+[(255,255)]*(L.N-len(chain))
            return c.ge_load_estimate_modes((ct.c_uint*L.N)(*[t for t,_ in pairs]),(ct.c_uint*L.N)(*[m for _,m in pairs]))
        budget=c.ge_load_default();self.assertEqual((budget,est([])),(211000,45400))
        self.assertLessEqual(est([30,45,3,20]),budget)
        self.assertGreater(est([33,28,13,45]),budget)
        for row in json.loads((ROOT/'presets/factory.json').read_text())['presets']:
            chain=[(b['type'],int(b['params'].get('MODE',1)) if b['type']==19 else 255) for b in row['chain']]
            self.assertLessEqual(est(chain),budget,row['name'])                         # SPACE costed by its MODE
        room,hall,plate,mod=[est([9,49,3,17,(19,m)]) for m in range(4)]                 # a lead chain: only PLATE and MOD are too much
        self.assertLessEqual(max(room,hall),budget);self.assertGreater(min(plate,mod),budget)
        # nine-slot work: native NAM and eight effects
        live=[1,57,9,2,33,6,17,(19,1),255];self.assertLessEqual(est(live),budget)
        def swap(i,b):return est(live[:i]+[b]+live[i+1:])
        for t in (11,10,14,15,56,62,64,13,63,65):self.assertLessEqual(swap(2,t),budget,t)
        for t in (42,18):self.assertLessEqual(swap(6,t),budget,t)
        self.assertEqual(swap(6,42)-est(live),25600-18400)                              # TAPE in DIGI's place
        self.assertLessEqual(swap(3,31),budget);self.assertLessEqual(swap(7,(19,2)),budget);self.assertLessEqual(swap(8,37),budget)
        self.assertGreater(swap(8,28),budget)                                           # OCTAVE as the ninth block
    def test_space_mode_edit_is_refused_when_the_chain_would_not_fit(self):
        """beta.10: SPACE MODE costs 61-106k cycles (measured while playing). On a
        full chain a costlier MODE is refused with the DSP LIMIT popup and the
        old mode keeps playing; a cheaper MODE is always accepted."""
        c=self.lib;c.ge_message.restype=ct.c_char_p
        try:
            c.ge_load_budget(10**9)
            for slot,t in enumerate((57,49,3,17,19)):self.assertEqual(c.ge_type_change(slot,t),1);self.settle()
            c.ge_load_budget(c.ge_load_chain()+5000)           # MODE 1 (default) fits, MOD does not
            self.assertEqual(c.ge_value(4,3),1)
            self.assertEqual(c.ge_queue(4,3,3),1);self.settle()
            self.assertEqual(c.ge_error(),5);self.assertEqual(c.ge_message(),b'DSP LIMIT');self.assertEqual(c.ge_value(4,3),1)
            self.draw();self.assertEqual(c.ge_popup(),2)
            self.assertEqual(c.ge_queue(4,3,0),1);self.settle();self.assertEqual(c.ge_value(4,3),0)   # ROOM: cheaper, accepted
        finally:c.ge_load_budget(c.ge_load_default())
    def test_pitch_interval_and_voice_edits_are_refused_when_the_chain_would_not_fit(self):
        """2026-12-22: WHAMMY is costed by INTERVAL and HARMNY by VOICE. Values past the first two count too: 2OCT UP
        (5) and OCT UP (3) are refused on a full chain, and a cheaper value is always accepted."""
        c=self.lib;c.ge_message.restype=ct.c_char_p
        try:
            for kind,p,start,dear,cheap in ((112,0,4,5,3),(115,2,0,3,4)):
                c.ge_load_budget(10**9)
                for slot,t in enumerate((57,kind,3,17,255)):
                    if c.ge_type(slot)!=t:self.assertEqual(c.ge_type_change(slot,t),1);self.settle()
                self.assertEqual(c.ge_value(1,p),start)
                c.ge_load_budget(c.ge_load_chain()+5000)
                self.assertEqual(c.ge_queue(1,p,dear),1);self.settle()
                self.assertEqual(c.ge_error(),5,kind);self.assertEqual(c.ge_message(),b'DSP LIMIT');self.assertEqual(c.ge_value(1,p),start)
                self.assertEqual(c.ge_queue(1,p,cheap),1);self.settle();self.assertEqual(c.ge_value(1,p),cheap)
                c.ge_load_budget(10**9);self.assertEqual(c.ge_queue(1,p,dear),1);self.settle();self.assertEqual(c.ge_value(1,p),dear)
        finally:c.ge_load_budget(c.ge_load_default())
    def open_bank(self):
        c=self.lib;pos=[c.ge_order(i) for i in range(L.N)].index(c.ge_selected());c.ge_turn(-(pos+1));c.ge_press()   # home: back past the first block to the title bar;self.assertEqual(c.ge_view(),3)
    def test_all_profiles_reach_real_dsp_assets_policies_parameters_and_mute(self):
        c=self.lib
        for profile,types in enumerate(([0,1,2,3,255,255],[0,6,5,8,3,255],[0,1,4,7,3,255])):
            before=c.ge_actual_revision();commands=c.ge_commands()
            self.assertEqual(c.ge_preset_start(profile),1)
            self.settle();self.assertFalse(c.ge_preset_error())
            self.assertEqual(c.ge_actual_revision(),before+1);self.assertEqual(c.ge_commands(),commands+1)
            self.assertEqual([c.ge_type(i) for i in range(6)],types)
            self.assertEqual([c.ge_actual_type(i) for i in range(6)],types)
            self.assertEqual([c.ge_order(i) for i in range(6)],list(range(6)))
            for slot,t in enumerate(types):
                self.assertEqual(c.ge_enabled(slot),t!=255)
                if t==3:
                    self.assertEqual(c.ge_ir_taps(slot),4)
                    self.assertEqual([c.ge_ir_coefficient(slot,j) for j in range(4)],[.5,.25,.125,.0625])
            self.assertAlmostEqual(c.ge_actual_value(0,0),.75)
            if profile==1:
                self.assertEqual([c.ge_policy(i) for i in range(6)],[0,1,1,1,0,0])
                self.assertEqual(c.ge_actual_value(2,0),80)
            self.assertTrue(c.ge_muted());self.assertEqual(c.ge_faults(),0)
        self.assertEqual(c.ge_preset_bytes(),{6:352,9:480}[L.N]-(8 if ct.sizeof(ct.c_void_p)==4 else 0)) # lossless quick frame + codec state
    def test_bank_words_have_explicit_canonical_unused_fields(self):
        for p in range(3):
            w=self.words(p)
            self.assertEqual(w[:2],[1,44100]);self.assertEqual(w[L.PW_ORDER:L.PW_ENABLED],list(range(L.N)))
            self.assertEqual(w[L.PW_TAPS:L.PW_IR+4],[4,0,bits(.5),bits(.25),bits(.125),bits(.0625)])
            self.assertEqual(w[L.PW_IR+4:],[0]*(2*L.IR_SAMPLES-4))
            self.assertEqual(w[L.PW_PARAMS],bits(.75));self.assertNotEqual(checksum(w),0)
    def test_no_live_mutation_before_commit_and_completion_waits_for_audio(self):
        c=self.lib;self.assertEqual(c.ge_preset_start(1),1);self.until(5)
        self.assertEqual(c.ge_transfer_next(),L.PRESET_WORDS);self.assertEqual(c.ge_actual_revision(),1)
        self.assertEqual(c.ge_actual_type(1),1);self.assertFalse(c.ge_ready())
        self.assertEqual(c.ge_prepare(),48);self.assertEqual(self.prepared()[3],COMMIT);c.ge_deliver()
        self.assertEqual(c.ge_actual_revision(),2);self.assertEqual(c.ge_actual_type(1),1)
        c.ge_advance(20);c.ge_tick();self.assertEqual(c.ge_preset_state(),6)
        for _ in range(8):c.ge_advance(20);c.ge_tick()
        self.assertFalse(c.ge_ready());self.assertEqual(c.ge_actual_type(1),1)
        c.ge_audio(4);self.settle();self.assertEqual(c.ge_actual_type(1),6)
    def test_exact_retry_at_each_mutating_step_for_lost_request_reply_and_token(self):
        c=self.lib
        for state in (3,4,5):
            for mode in (1,2,3):
                c.ge_init();self.settle();c.ge_preset_start(1);self.until(state)
                self.assertEqual(c.ge_prepare(),48);saved=self.prepared();c.ge_drop(1,mode);c.ge_deliver()
                self.assertEqual(c.ge_prepare(),48);self.assertEqual(self.prepared(),saved)
                c.ge_deliver();self.settle()
                self.assertFalse(c.ge_preset_error());self.assertEqual(c.ge_actual_revision(),2)
                self.assertEqual(c.ge_commands(),1);self.assertTrue(c.ge_muted())
    def test_malformed_progress_crc_session_and_phase_are_not_adopted(self):
        c=self.lib
        for offset,value in ((20,999),(24,8),(28,10),(36,3),(44,0xdeadbeef)):
            c.ge_init();self.settle();c.ge_preset_start(1);self.until(4);c.ge_prepare();saved=self.prepared()
            token=saved[2];session=saved[4]
            w=self.words(1)
            reply=bytearray(struct.pack('<HH11I',0x7f43,48,1,token,0,1,session,1,5,token,0,0,checksum(w[:5])))
            struct.pack_into('<I',reply,offset,value)
            a=(ct.c_uint8*48)(*reply);self.assertEqual(c.ge_reply(a,48),0)
            self.assertEqual(c.ge_preset_next(),0);self.assertEqual(c.ge_prepare(),48)
            self.assertEqual(self.prepared(),saved);c.ge_deliver();self.settle()
            self.assertEqual(c.ge_actual_revision(),2)
    def test_discovery_aborts_orphan_upload_above_remote_token_floor(self):
        c=self.lib
        self.wire(request(9000,BEGIN,session=40,revision=1,data=[checksum(self.words(0))]))
        self.wire(request(9001,WRITE,session=40,revision=1,data=self.words(0)[:5]))
        c.ge_preset_start(1);self.until(2)
        self.assertEqual(c.ge_prepare(),48);saved=self.prepared()
        self.assertEqual((saved[2],saved[3],saved[4]),(9002,4,40))
        c.ge_drop(1,1);c.ge_deliver();c.ge_prepare();self.assertEqual(self.prepared(),saved);c.ge_deliver()
        self.settle();self.assertFalse(c.ge_preset_error());self.assertGreater(c.ge_token(),9002)
        self.assertEqual(c.ge_actual_revision(),2);self.assertEqual(c.ge_actual_type(1),6)
    def test_discovery_accepts_empty_transfer_with_existing_global_mutation_floor(self):
        c=self.lib
        self.wire(struct.pack('<HH8I',0x7f40,36,1,9000,1,1,0,0,0,bits(1.25)))
        c.ge_pump(15);self.settle();c.ge_preset_start(0);self.settle()
        self.assertFalse(c.ge_preset_error());self.assertEqual(c.ge_actual_revision(),3)
        self.assertGreater(c.ge_token(),9000)
    def test_remote_mutation_invalidates_upload_and_never_commits_old_body(self):
        c=self.lib;c.ge_preset_start(1);self.until(4);c.ge_pump(10)
        self.wire(struct.pack('<HH8I',0x7f40,36,1,9000,1,1,0,0,0,bits(1.25)))
        self.settle();self.assertTrue(c.ge_preset_error());self.assertEqual(c.ge_actual_revision(),2)
        self.assertEqual(c.ge_actual_type(1),1);self.assertEqual(c.ge_actual_value(0,0),1.25)
        c.ge_preset_start(1);self.settle();self.assertFalse(c.ge_preset_error());self.assertEqual(c.ge_actual_revision(),3)
    def test_remote_mutation_after_acceptance_is_reported_without_retrying_recall(self):
        c=self.lib;c.ge_preset_start(1);self.until(6);c.ge_audio(4)
        self.wire(struct.pack('<HH8I',0x7f40,36,1,9000,1,2,0,0,0,bits(1.25)))
        self.settle();self.assertTrue(c.ge_preset_error());self.assertEqual(c.ge_actual_revision(),3)
        self.assertEqual(c.ge_actual_value(0,0),1.25)
    def test_reconnect_discards_transfer_client_and_next_recall_recovers_orphan(self):
        c=self.lib;c.ge_preset_start(1);self.until(4);c.ge_pump(12);c.ge_reconnect();self.settle()
        self.assertEqual(c.ge_actual_revision(),1);self.assertEqual(c.ge_preset_state(),0)
        c.ge_preset_start(2);self.settle();self.assertEqual(c.ge_actual_type(2),4)
        c.ge_preset_start(1);self.until(5);c.ge_dsp_reset();self.settle()
        self.assertEqual(c.ge_actual_revision(),1);self.assertEqual(c.ge_actual_type(1),1)
        c.ge_preset_start(1);self.settle();self.assertEqual(c.ge_actual_revision(),2)
    def test_discovery_waits_for_foreign_accepted_recall_without_aborting_it(self):
        c=self.lib;w=self.words(0);crc=checksum(w);token=9000
        self.wire(request(token,BEGIN,session=8,revision=1,data=[crc]))
        for i in range(0,L.PRESET_WORDS,5):
            token+=1;self.wire(request(token,WRITE,session=8,revision=1,index=i,data=w[i:i+5]))
        token+=1;self.wire(request(token,COMMIT,session=8,revision=1,index=L.PRESET_WORDS,data=[crc]))
        self.assertEqual(c.ge_preset_start(1),1)
        c.ge_prepare();c.ge_deliver();self.assertEqual(c.ge_preset_state(),1)
        self.assertEqual(c.ge_actual_revision(),2);self.assertEqual(c.ge_transition(),1)
        self.settle();self.assertFalse(c.ge_preset_error());self.assertEqual(c.ge_actual_revision(),3)
        self.assertEqual(c.ge_commands(),2);self.assertEqual(c.ge_actual_type(1),6)
    def test_reconnect_after_lost_commit_ack_imports_once_without_replaying_old_intent(self):
        c=self.lib;c.ge_preset_start(1);self.until(5);c.ge_prepare();c.ge_drop(1,1);c.ge_deliver()
        self.assertEqual(c.ge_actual_revision(),2);c.ge_reconnect();self.settle()
        self.assertEqual(c.ge_actual_revision(),2);self.assertEqual(c.ge_commands(),1)
        self.assertEqual(c.ge_actual_type(1),6);self.assertFalse(c.ge_preset_error())
        c.ge_preset_start(2);self.settle();self.assertEqual(c.ge_actual_revision(),3)
    def test_pending_edits_drain_before_load_and_never_rebase_over_preset(self):
        c=self.lib;self.assertEqual(c.ge_queue_raw(0,0,1500),1)
        self.assertEqual(c.ge_preset_start(1),0);c.ge_prepare()
        self.assertEqual(c.ge_preset_start(1),0);c.ge_deliver();self.settle()
        self.assertEqual(c.ge_preset_start(1),1);self.assertEqual(c.ge_queue_raw(0,0,2000),0)
        c.ge_foot();self.settle();self.assertEqual(c.ge_actual_value(0,0),.75)
        self.assertEqual([c.ge_actual_enabled(i) for i in range(6)],[1,1,1,1,1,0])
    def test_counter_exhaustion_fails_closed_without_wrap(self):
        c=self.lib;c.ge_set_token(0xfffffff0);self.assertEqual(c.ge_preset_start(0),1)
        c.ge_pump(2);self.assertTrue(c.ge_preset_error());self.assertEqual(c.ge_actual_revision(),1)
        self.assertEqual(c.ge_transfer_state(),0)
        c.ge_init();self.settle()
        self.wire(request(9000,BEGIN,session=0xffffffff,revision=1,data=[checksum(self.words(0))]))
        c.ge_preset_start(0);self.settle();self.assertTrue(c.ge_preset_error());self.assertEqual(c.ge_actual_revision(),1)

if __name__=='__main__':unittest.main()
