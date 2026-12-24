#ifndef FROST_MIDI_CONTROL_H
#define FROST_MIDI_CONTROL_H
/* Channel 1: global bypass CC 0, block on/off CC 1..9, parameters CC 10..99
 * (10 * one-based block + zero-based parameter), utilities CC 100..127 (113: relative preset step).
 * Channel 16 is the independent footswitch/website transport. */
#define FROST_MIDI_BLOCKS FROST_SLOT_COUNT
/* Block-knob CC -> position*10 + parameter, or -1. */
static int midi_knob(unsigned cc)
{
    if(cc>=10u && cc<=99u)return (int)(cc-10u);
    return -1;
}
/* Scene: positions first..first+count-1 from the value's bits; other blocks keep
 * their state. One mask, one revision. */
static int midi_scene(unsigned first,unsigned count,unsigned value)
{
    unsigned i,mask=0;
    for(i=0;i<FROST_SLOT_COUNT;++i)if(editor.desired_enabled[i])mask|=1u<<i;
    for(i=first;i<first+count && i<FROST_MIDI_BLOCKS;++i){
        unsigned slot=editor.order[i];
        if(value&(1u<<(i-first)))mask|=1u<<slot;else mask&=~(1u<<slot);
    }
    return editor_queue_mask(&editor,mask);
}
/* USB-MIDI 1.0 packets, cable 0, channel 1. Called only on the serialized
 * controller loop. No UART IO, allocation or flash writes in this callback.
 * Performance edits use the same coalescing queue as PARA and the website. */
static unsigned midi_expression_slot,midi_expression_param;
static unsigned midi_expression_last=255u,midi_expression_assigned;static int midi_expression_dir;   /* CC 101 jitter filter; CC 102/103 sent */
static uint32_t midi_expression_ms;   /* when CC 101 last moved */
static unsigned midi_preset=255,midi_clock_enabled,midi_clock_ticks,midi_clock_running,midi_tempo_pending;
static uint32_t midi_tap_mark,midi_clock_mark,midi_clock_last,midi_tempo;
static uint32_t midi_relative_ms;static int midi_relative_dir;   /* CC 113: the last step (midi_step_preset) */
static void fsw_reset(void);
static unsigned led_dirty;static uint32_t led_changed_ms;   /* LED colours from the website, not saved yet */
/* At boot only: a DSP reconnect (fw_dsp_ready -> midi_init) keeps a colour that is still waiting to be saved. */
static void midi_boot(void){led_dirty=0;led_changed_ms=0;midi_init();}
static void midi_init(void)
{
    midi_volume=127;midi_expression_slot=midi_expression_param=midi_bypass=0;
    midi_expression_last=255u;midi_expression_dir=0;midi_expression_assigned=0;vol_sent=127u;   /* the DSP starts at unity */
    expr_want=255u;expr_awaiting=0;expr_next_ms=gp5_ms();
    midi_preset=255;midi_clock_enabled=midi_clock_ticks=midi_clock_running=midi_tempo_pending=0;
    midi_tap_mark=midi_clock_mark=midi_clock_last=midi_tempo=0;
    midi_relative_ms=0;midi_relative_dir=0;
    midi_tap_tempo=midi_tap_note=midi_tap_target=255u;
    fsw_reset();
}
static int midi_editable(void)
{
    return boot_load_done && editor_editable(&editor) && !editor.recover &&
        !preset_client.state && !capture_client.state && !ir_file_client.state &&
        !ir_file_client.recover && !global_client.state &&
        !(files_host_written && (uint32_t)(gp5_ms()-files_host_write_ms)<FROST_STORE_GUARD_MS);
}
/* MIDI addresses positions in the visible chain, not internal slot identities. */
/* Direct CCs carry control integers when the whole range fits in 0..127.
 * Expression always spans the full range, including signed/large controls. */
static int midi_parameter(unsigned position,unsigned parameter,unsigned value,unsigned expression)
{
    unsigned slot;const FrostControlEffect *e;const Parameter *p;int v;
    if(position>=FROST_MIDI_BLOCKS || !midi_editable())return 0;
    slot=editor.order[position];e=frost_control_find(editor.types[slot]);
    if(!e || parameter>=e->count)return 0;
    p=&e->p[parameter];
    v=!expression && p->minimum>=0 && p->maximum<=127?(int)value:
        p->minimum+(int)(((unsigned)(p->maximum-p->minimum)*value+63u)/127u);
    if(v<p->minimum)v=p->minimum;
    if(v>p->maximum)v=p->maximum;
    if(v<p->maximum && p->step>1)v=p->minimum+((v-p->minimum+p->step/2)/p->step)*p->step;
    if(v>p->maximum)v=p->maximum;
    if(!editor_queue_parameter(&editor,slot,parameter,v))return 0;
    changed=1;++generation;return 1;
}
/* MIDI tap and clock are the global tap tempo: `ms` is the beat; every tempo
 * block in the chain follows it through GLOBAL SETTINGS -> TAP TEMPO -> TAP
 * NOTE (tap_apply_all: delay TIME in ms, modulation rate in Hz, clamped). */
static void midi_tempo_apply(unsigned ms)
{
    if(ms<200u || ms>2000u)return;midi_tempo=ms;midi_tempo_pending=1;
    if(!midi_editable())return;
    midi_tempo_pending=0;tap_apply_all(ms,gp5_ms());++generation;
}
static void midi_clock(unsigned status)
{
    uint32_t now=gp5_ms();
    if(!midi_clock_enabled)return;
    if(status==0xfcu){midi_clock_running=0;midi_clock_ticks=0;return;}
    if(status==0xfau || status==0xfbu){midi_clock_running=1;midi_clock_ticks=0;midi_clock_mark=now;midi_clock_last=now;return;}
    if(status!=0xf8u || !midi_clock_running)return;
    if(!midi_clock_ticks || now-midi_clock_last>500u){midi_clock_mark=now;midi_clock_ticks=1;}
    else if(++midi_clock_ticks==25u){unsigned ms=now-midi_clock_mark;midi_clock_ticks=1;midi_clock_mark=now;
        if(ms>=200u && ms<=2000u && (!midi_tempo || ms+2u<midi_tempo || ms>midi_tempo+2u))midi_tempo_apply(ms);
    }
    midi_clock_last=now;
}
/* An empty place loads as an empty chain. */
static int midi_go(unsigned preset)
{
    if(preset>=FROST_PRESETS)return 0;
    midi_preset=preset;return 1; /* one bounded latest-wins recall mailbox */
}
/* A Program Change by number: an empty place is ignored. */
static int midi_load(unsigned preset){return preset<FROST_PRESETS && store_preset(preset) && midi_go(preset);}
/* Footswitch, PC 100/101 and CC 113: the previous/next place, from the one already asked for if a load is pending. */
static void midi_step_preset(int direction)
{
    (void)midi_go(preset_beside(midi_preset<FROST_PRESETS?midi_preset:current_preset,direction));
}
/* CC 113 (relative preset navigation, after ShimShamSam's PR #67, which used CC 100): 1 = next, 127 = previous
 * (one detent of 7-bit two's complement); other values, a button release of 0 too, are ignored. Some encoders
 * send two messages per detent, and one message can reach the pedal twice (its USB port and the website's
 * controller bridge): the same direction again within 40 ms is the same detent. An ignored message does not
 * restart the window, so a fast spin still moves (every other message at worst), and a reversal is never dropped. */
#define MIDI_RELATIVE_MS 40u
static void midi_relative(unsigned value,uint32_t now)
{
    int dir;
    if(value!=1u && value!=127u)return;
    dir=value==1u?1:-1;
    if(dir==midi_relative_dir && now-midi_relative_ms<MIDI_RELATIVE_MS)return;
    midi_relative_dir=dir;midi_relative_ms=now;midi_step_preset(dir);
}
/* External footswitches with three gestures each: tap, double press and hold (2 s). A controller (the M-VAVE
 * Chocolate Plus, set up by the website's Controller page) sends on MIDI channel 16, just before each press, the
 * twelve bytes that say what that footswitch does, so the setup lives in the controller and nothing is stored here:
 *   CC 16..27 = definition bytes: tap, double, hold, each as kind, a, b, c
 *   CC 28 = footswitch n pressed, CC 29 = footswitch n released (value n = 0..15)
 * kinds: 0 nothing; 1 CC a = b; 2 PC a; 3 toggle CC a by the pedal's state (105 tuner, 0 bypass all, 1..9 the
 * effect at a chain position; other CCs alternate 127 and 0); 4 CC a alternating b and c; 5 the current preset's CTL
 * effects, each switched the other way (as the GP-5's own footswitch does in FOOTSWITCH CTL).
 * The actions run as channel-1 messages (docs/MIDI Command.md). A tap runs on the press when the footswitch has
 * neither a double nor a hold action; otherwise on the release, 400 ms later when it has a double action. A tap
 * tempo (CC 104) tap always runs on the press so its timing is exact; such a footswitch has no double press.
 * Two neighbouring footswitches pressed together (n and n+1, within 100 ms) run a fourth action instead of their own.
 * Footswitch n sends that pair's action with its definition, before its press:
 *   CC 30 = b, CC 31 = c (left out when 0), then CC 32+kind = a (kind 1..5 as above)
 *   CC 38 = footswitch n pressed, and it is part of a pair (with n-1 or n+1), in place of CC 28.
 * Such a footswitch acts 100 ms after its press (when no neighbour joined it), so a tap tempo keeps its spacing. */
#define FROST_FSW 16u
#define FROST_FSW_HOLD_MS 2000u
#define FROST_FSW_DOUBLE_MS 400u
#define FROST_FSW_PAIR_MS 100u
/* def: tap, double, hold, then the pair with the next footswitch (g = 3), each as kind, a, b, c.
 * joins: part of a pair; wait: the press is held back while a neighbour may still join it. */
typedef struct { uint8_t def[16],have,down,done,tapped,pending,alt,later,joins,wait; uint32_t down_ms,up_ms; } FrostFsw;
static FrostFsw fsw[FROST_FSW];
static uint8_t fsw_def[16];
static unsigned fsw_got;                           /* bit i: definition byte i received since the last press (bit 12: the pair) */
void fw_midi_event(const uint8_t *packet);
/* The last MIDI messages that reached Frost, before any filtering (USB from a computer or from a controller's
 * USB HOST port, BLE), for the website's diagnostic report: what a controller really sends when the pedal does
 * something unexpected. Timing clock and other real-time bytes are only counted. A footswitch action that Frost runs
 * itself (fsw_fire) is logged too, marked. RAM only: a power-off clears it. Read by 7E 22 (slot_editor.h).
 * The website talks to the pedal in SysEx over the same USB port, about 17 packets a second (measured 29/11): only
 * the start of a SysEx message that is not the website's is logged, the rest counted. And the first website command
 * after 10 s without one keeps a copy of the log as it was (fw_site_command, from bank_host.inc): the report then
 * still shows what came before the website was connected, such as a controller on the USB HOST port. That command's
 * own SysEx start, logged just before it ran, is left out of the copy. */
#define FROST_MIDI_LOG 64u
#define FROST_SITE_QUIET_MS 10000u
typedef struct { uint32_t ms; uint8_t p[4]; } FrostMidiLog;   /* ms bit 31: a footswitch action Frost ran itself */
static FrostMidiLog midi_log[FROST_MIDI_LOG],midi_before[FROST_MIDI_LOG];
static uint32_t midi_log_total,midi_log_clock,midi_log_sysex,midi_before_total,midi_before_at,midi_site_ms;
static unsigned midi_log_self,midi_site_seen,midi_before_kept;
void fw_site_command(void);
void fw_site_command(void)
{
    uint32_t now=gp5_ms();unsigned i;
    if(!midi_site_seen || now-midi_site_ms>FROST_SITE_QUIET_MS){
        /* The website was quiet, so this command's SysEx start was logged a moment ago as the newest entry: not in the copy. */
        const FrostMidiLog *e=&midi_log[(midi_log_total-1u)%FROST_MIDI_LOG];
        unsigned cin=e->p[0]&0x0fu,own=midi_log_total && cin>=4u && cin<=7u && e->p[1]==0xf0u && ((now-e->ms)&0x7fffffffu)<1000u;
        for(i=0;i<FROST_MIDI_LOG;++i)midi_before[i]=midi_log[i];
        midi_before_total=midi_log_total-own;
        midi_before_kept=(midi_log_total<FROST_MIDI_LOG?(unsigned)midi_log_total:FROST_MIDI_LOG)-own;
        midi_before_at=now|1u;   /* never 0: 0 means no copy yet */
    }
    midi_site_seen=1;midi_site_ms=now;
}
static void midi_log_add(const uint8_t *p,uint32_t now)
{
    FrostMidiLog *e;unsigned cin=p[0]&0x0fu;
    if(cin==0x0fu && p[1]>=0xf8u){++midi_log_clock;return;}
    if(cin>=4u && cin<=7u){                         /* SysEx */
        ++midi_log_sysex;
        if(p[1]!=0xf0u || (midi_site_seen && now-midi_site_ms<3000u))return;
    }
    e=&midi_log[midi_log_total%FROST_MIDI_LOG];
    e->ms=(now&0x7fffffffu)|(midi_log_self?0x80000000u:0u);e->p[0]=p[0];e->p[1]=p[1];e->p[2]=p[2];e->p[3]=p[3];++midi_log_total;
}
static void fsw_reset(void)
{unsigned n,i;for(n=0;n<FROST_FSW;++n){for(i=0;i<16u;++i)fsw[n].def[i]=0;fsw[n].have=fsw[n].down=fsw[n].done=fsw[n].tapped=fsw[n].pending=fsw[n].alt=fsw[n].later=fsw[n].joins=fsw[n].wait=0;fsw[n].down_ms=fsw[n].up_ms=0;}for(i=0;i<16u;++i)fsw_def[i]=0;fsw_got=0;}
static unsigned fsw_has(const FrostFsw *s,unsigned g){return s->def[4u*g]!=0u && s->def[4u*g]<=5u;}
static unsigned fsw_tap_tempo(const FrostFsw *s){return s->def[0]==1u && s->def[1]==104u;}
/* CCs that edit the chain or the view: like PARA, they wait while the pedal is busy (a preset load, a settings
 * sync after a bypass...) instead of being lost; fsw_service runs them as soon as it is idle. */
static unsigned fsw_waits(unsigned kind,unsigned a){return kind==5u || (kind!=2u && (a==105u || a==106u || a==107u || (a>=1u && a<=9u) || midi_knob(a)>=0));}
/* kind 5: the CTL group of the preset playing now (foot_release in slot_editor.h does the same for the GP-5's own footswitch). */
static void fsw_ctl(void)
{
    unsigned i,mask=0,targets=0;
    ctl_sync();
    for(i=0;i<FROST_SLOT_COUNT;++i)if(editor.types[i]!=FROST_EMPTY){if(editor.desired_enabled[i])mask|=1u<<i;targets|=ctl_mask&(1u<<i);}
    if(targets && editor_queue_mask(&editor,mask^targets)){changed=1;++generation;}
}
static void fsw_fire(FrostFsw *s,unsigned g)       /* g: 0 tap, 1 double, 2 hold, 3 the pair with the next footswitch */
{
    const uint8_t *d=s->def+4u*g;unsigned kind=d[0],a=d[1],b=d[2],c=d[3],v;uint8_t p[4];
    if(!fsw_has(s,g) || a>127u)return;
    /* Busy: run it later. A switch (kinds 3..5) keeps its parity, so pressing it twice during a preset load leaves
     * the effect as it was instead of switching it once; a fixed value (kind 1) runs once. */
    if(fsw_waits(kind,a) && !midi_editable()){if(kind>=3u)s->later^=(uint8_t)(1u<<g);else s->later|=(uint8_t)(1u<<g);return;}
    if(kind==5u){fsw_ctl();return;}
    if(kind==2u){p[0]=0x0cu;p[1]=0xc0u;p[2]=(uint8_t)a;p[3]=0;midi_log_self=1;fw_midi_event(p);midi_log_self=0;return;}
    if(kind==3u){
        if(a==105u)v=view==TUNER?0u:127u;
        else if(a==0u)v=midi_bypass?0u:127u;
        else if(a>=1u && a<=FROST_MIDI_BLOCKS)v=editor.desired_enabled[editor.order[a-1u]]?0u:127u;
        else{s->alt^=(uint8_t)(1u<<g);v=(s->alt>>g)&1u?127u:0u;}
    }else if(kind==4u){s->alt^=(uint8_t)(1u<<g);v=(s->alt>>g)&1u?b:c;}
    else v=b;
    p[0]=0x0bu;p[1]=0xb0u;p[2]=(uint8_t)a;p[3]=(uint8_t)(v&127u);midi_log_self=1;fw_midi_event(p);midi_log_self=0;
}
/* The press itself, once no neighbour can join it any more. */
static void fsw_go(FrostFsw *s)
{
    s->wait=0;
    if(fsw_tap_tempo(s)){s->tapped=1;fsw_fire(s,0);}
    else if(!fsw_has(s,1) && !fsw_has(s,2)){s->done=1;fsw_fire(s,0);}
}
/* Footswitch n is pressed: a neighbour pressed less than 100 ms ago and still waiting makes it a pair. */
static unsigned fsw_pair(unsigned n,uint32_t now)
{
    unsigned k;
    for(k=0;k<2u;++k){
        unsigned m=k?n+1u:n-1u;FrostFsw *o,*low;
        if((k==0u && n==0u) || m>=FROST_FSW)continue;
        o=&fsw[m];low=&fsw[m<n?m:n];
        if(!o->down || !o->wait || !fsw_has(low,3) || now-o->down_ms>FROST_FSW_PAIR_MS)continue;
        o->wait=0;o->done=1;o->tapped=0;                 /* neither footswitch acts on its own any more */
        fsw[n].down=1;fsw[n].done=1;fsw[n].tapped=0;fsw[n].wait=0;fsw[n].down_ms=now;
        fsw_fire(low,3);return 1;
    }
    return 0;
}
static void fsw_press(unsigned n,uint32_t now,unsigned joins)
{
    FrostFsw *s=&fsw[n];unsigned i;
    if((fsw_got&0xfffu)==0xfffu){
        for(i=0;i<12u;++i)s->def[i]=fsw_def[i];
        for(i=12u;i<16u;++i)s->def[i]=(fsw_got&0x1000u)?fsw_def[i]:0u;
        s->have=1;s->joins=(uint8_t)joins;
    }
    fsw_got=0;for(i=12u;i<16u;++i)fsw_def[i]=0;
    if(!s->have)return;
    if(s->pending && fsw_has(s,1) && !fsw_tap_tempo(s) && now-s->up_ms<=FROST_FSW_DOUBLE_MS){
        s->pending=0;s->down=1;s->done=1;s->tapped=0;s->wait=0;s->down_ms=now;fsw_fire(s,1);return;
    }
    if(s->pending){s->pending=0;fsw_fire(s,0);}    /* a late second press: the first one was a tap */
    if(s->joins && fsw_pair(n,now))return;
    s->down=1;s->done=0;s->tapped=0;s->down_ms=now;
    if(s->joins){s->wait=1;return;}                 /* fsw_service goes on in 100 ms unless a neighbour joins */
    fsw_go(s);
}
static void fsw_release(unsigned n,uint32_t now)
{
    FrostFsw *s=&fsw[n];
    if(!s->down)return;
    if(s->wait && fsw_tap_tempo(s)){s->down=0;return;}   /* the tap still runs 100 ms after the press, like every tap */
    if(s->wait)fsw_go(s);                           /* released within 100 ms: it was a press on its own */
    s->down=0;
    if(s->done || s->tapped){s->done=s->tapped=0;return;}
    if(fsw_has(s,1) && !fsw_tap_tempo(s)){s->pending=1;s->up_ms=now;return;}
    fsw_fire(s,0);
}
static void fsw_service(uint32_t now)
{
    unsigned n;
    for(n=0;n<FROST_FSW;++n){
        FrostFsw *s=&fsw[n];unsigned g;
        if(s->later && midi_editable())for(g=0;g<4u;++g)if(s->later&(1u<<g)){s->later&=(uint8_t)~(1u<<g);fsw_fire(s,g);}
        if(s->wait && now-s->down_ms>=FROST_FSW_PAIR_MS){fsw_go(s);if(!s->down)s->done=s->tapped=0;}
        if(s->down && !s->done && fsw_has(s,2) && now-s->down_ms>=FROST_FSW_HOLD_MS){s->done=1;s->tapped=0;fsw_fire(s,2);}
        if(s->pending && now-s->up_ms>FROST_FSW_DOUBLE_MS){s->pending=0;fsw_fire(s,0);}
    }
}
/* The website's colour picker, also on channel 16: CC 40 = LED ON colour (0..10), CC 41 = LED OFF colour (0..4), in the
 * order of GLOBAL SETTINGS -> DISPLAY. The footswitch shows it at once; the global settings are saved 1.5 s after the
 * last change, so trying colours does not write the storage at every click. CC 45 = GLOBAL SETTINGS -> AUDIO ->
 * INSTRUMENT (0..63 GTR, 64..127 BASS), from the website's INPUT panel: the INSTR the next added effects start with
 * (slot_editor.h arm_new_effect), saved the same way. */
#define FROST_LED_SAVE_MS 1500u
static void led_service(uint32_t now)
{
    if(!led_dirty || !boot_load_done || !fw_editor_ready() || (uint32_t)(now-led_changed_ms)<FROST_LED_SAVE_MS)return;
    if(globals_save(now))led_dirty=0;else led_changed_ms=now;   /* storage busy (a host write): try again later */
}
static void fsw_midi(unsigned cc,unsigned value,uint32_t now)
{
    if(cc==40u || cc==41u){
        if(cc==40u && value<FROST_LED_ON_CHOICES)globals.led_on=value;
        else if(cc==41u && value<FROST_LED_OFF_CHOICES)globals.led_off=value;
        else return;
        led_dirty=1;led_changed_ms=now;++generation;return;
    }
    if(cc==45u){unsigned bass=value>=64u;if(bass!=globals.bass_input || !globals_instrument_kept){   /* an older record: save it so it says GTR */globals.bass_input=bass;led_dirty=1;led_changed_ms=now;++generation;}return;}
    if(cc==42u){unsigned v=value<=6u?value:0u;if(v!=loop_state)++generation;loop_state=v;loop_state_ms=now;return;}   /* the website's looper */
    if(cc==43u){if(value>127u)value=127u;if(144u*value/127u!=144u*loop_pos/127u)++generation;loop_pos=value;return;}  /* its position: redraw when the bar moves */
    if(cc==44u){if(value!=loop_info)++generation;loop_info=value;return;}                                            /* its track and section */
    if(cc>=16u && cc<=27u){fsw_def[cc-16u]=(uint8_t)value;fsw_got|=1u<<(cc-16u);return;}
    if(cc==30u || cc==31u){fsw_def[cc-16u]=(uint8_t)value;return;}               /* the pair's b and c */
    if(cc>=33u && cc<=37u){fsw_def[12]=(uint8_t)(cc-32u);fsw_def[13]=(uint8_t)value;fsw_got|=0x1000u;return;}
    if((cc==28u || cc==38u) && value<FROST_FSW){fsw_press(value,now,cc==38u);return;}
    if(cc==29u && value<FROST_FSW)fsw_release(value,now);
}
static void midi_service(void)
{
    fsw_service(gp5_ms());led_service(gp5_ms());
    /* Finish a short CLEAR/restore handshake instead of the obsolete upload.
     * The one-slot mailbox remains latest-wins while cancellation runs. */
    if(midi_preset<FROST_PRESETS && midi_preset!=current_preset && !preset_client.state &&
       !capture_client.state && ir_file_client.state)(void)ir_file_cancel(&editor);
    if(midi_preset<FROST_PRESETS && midi_editable() && fw_editor_ready()){
        if(fw_flash_load(midi_preset)){
            midi_preset=255;boot_load_done=1;changed=0;   /* last_preset_service saves it */
            midi_tempo_pending=midi_clock_enabled && midi_tempo;
            if(view==SETLIST_HOME)view=CHAIN;
            else if(view==TUNER && tuner_home==SETLIST_HOME)tuner_home=CHAIN;   /* the tuner stays open; closing it shows this preset */
            ++generation;
        }
    }
    if(midi_preset==255u && midi_tempo_pending && midi_editable())midi_tempo_apply(midi_tempo);
}
/* A WAH block with EXP ON in the chain (engaged: also switched on). */
static int midi_wah_exp(int engaged)
{
    unsigned i;
    for(i=0;i<FROST_SLOT_COUNT;++i)
        if(editor.types[i]==FROST_WAH && editor_integer(&editor,i,3)>=1 && (!engaged || editor.desired_enabled[i]))return 1;
    return 0;
}
/* The expression pedal's input volume for the DSP (0..127, 127 = unity): the pedal
 * while no WAH with EXP ON is switched on and no CC 102/103 target was sent; unity
 * before the pedal first moves. */
static unsigned midi_input_volume(void)
{return midi_expression_last<128u && !midi_expression_assigned && !midi_wah_exp(1)?midi_expression_last:127u;}
void fw_midi_event(const uint8_t *packet)
{
    unsigned cin=packet[0],status=packet[1],cc=packet[2],value=packet[3];
    uint32_t now=gp5_ms();
    midi_log_add(packet,now);
    if(cin==0x0fu && status>=0xf8u){midi_clock(status);return;}
    if(cin==0x0bu && status==0xbfu && cc<128u && value<128u){fsw_midi(cc,value,now);return;}   /* channel 16: footswitch gestures */
    if(cin==0x0cu && status==0xc0u && cc<128u){
        if(cc==100u || cc==101u)midi_step_preset(cc==101u?1:-1);
        else (void)midi_load(cc);
        return;
    }
    if(cin!=0x0bu || status!=0xb0u || cc>=128u || value>=128u)return;
    if(cc==100u){midi_volume=value;return;}
    if(cc==113u){midi_relative(value,now);return;}
    if(cc==102u){if(value<FROST_SLOT_COUNT){midi_expression_slot=value;midi_expression_assigned=1;}return;}
    if(cc==103u){if(value<FROST_PARAMETERS){midi_expression_param=value;midi_expression_assigned=1;}return;}
    if(cc==101u){
        /* A pedal resting between two values flickers by one step: a 1-step move
         * against the last direction is ignored (a real reversal moves 2+ steps). */
        int d=midi_expression_last<128u?(int)value-(int)midi_expression_last:0;
        if((d==1 && midi_expression_dir<0) || (d==-1 && midi_expression_dir>0))return;
        if(d)midi_expression_dir=d>0?1:-1;
        midi_expression_last=value;midi_expression_ms=now;
        /* A WAH with EXP ON follows the pedal on the light expression command, even while
         * switched off (it starts where the foot is). While none is switched on, CC 101 is
         * the input volume (midi_input_volume), or the CC 102/103 target once one is sent. */
        if(midi_wah_exp(0))expr_want=value;
        if(midi_expression_assigned && !midi_wah_exp(1))(void)midi_parameter(midi_expression_slot,midi_expression_param,value,1u);
        return;
    }
    {int k=midi_knob(cc);if(k>=0){(void)midi_parameter((unsigned)k/10u,(unsigned)k%10u,value,0u);return;}}
    if(cc==108u){midi_clock_enabled=value>=64u;midi_clock_running=midi_clock_enabled;midi_clock_ticks=0;return;}
    /* Tap tempo settings: volatile overrides, like every MIDI command never saved. */
    if(cc==109u){midi_tap_tempo=value>=64u;if(!midi_tap_tempo)tap_mode=0;++generation;return;}
    if(cc==110u){if(value<3u){midi_tap_note=value;if(midi_clock_enabled && midi_tempo)midi_tempo_pending=1;++generation;}return;}
    if(cc==111u){midi_tap_target=value>=64u;++generation;return;}
    if(cc==104u && value>=64u){
        unsigned ms=now-midi_tap_mark;if(midi_tap_mark && ms>=200u && ms<=2000u)midi_tempo_apply(ms);
        midi_tap_mark=now;return;
    }
    if(cc==0u){midi_bypass=value>=64u;global_client.next_check=now;++generation;return;}
    if(cc==105u && value<64u){                   /* closing the tuner works while a preset loads too */
        if(view==TUNER){view=tuner_home;tuner_client.want=0;tuner_client.next_poll=now;++generation;}return;
    }
    if(!midi_editable())return;
    if(cc>=1u && cc<=9u){
        if(cc<=FROST_MIDI_BLOCKS && editor_queue_enable(&editor,editor.order[cc-1u],value>=64u)){changed=1;++generation;}return;
    }
    if((cc==106u && value<64u) || (cc==107u && value<8u && FROST_MIDI_BLOCKS>6u)){
        if(midi_scene(cc==106u?0u:6u,cc==106u?6u:3u,value)){changed=1;++generation;}return;
    }
    if(cc==105u){
        if(view!=TUNER){tuner_home=is_home_view(view)?view:home_view();view=TUNER;tuner_client.have=0;tuner_ref_unlocked=0;}
        tuner_client.want=1;tuner_client.next_poll=now;++generation;
    }
}
#endif
