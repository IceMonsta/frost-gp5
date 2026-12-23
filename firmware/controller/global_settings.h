#ifndef FROST_GLOBAL_SETTINGS_H
#define FROST_GLOBAL_SETTINGS_H
/* Stage 2b global settings (docs/User%20Guide.md): one 64-byte record in
 * the group file glb-0 (firmware FGLB) on controller flash area A, written
 * copy-on-write like presets (preset_store.h). Input gain, cabinet override and
 * output mode go to the DSP (firmware/protocol/global_wire.h) through a small
 * reconcile client; output level scales the volume knob's level; brightness
 * drives the backlight. Main-loop code only. */
#include "preset_store.h"
#include "firmware/protocol/global_wire.h"
#include "firmware/version.h"
#ifdef FROST_USB_AUDIO
#include "usb_audio.h"
#include "bt/ble.h"
#endif
#define FROST_FIRMWARE_TEXT FROST_VERSION_DISPLAY
#define FROST_GLB_FIRM 0x424c4746u            /* "FGLB" */
#define FROST_GLB_BYTES 64u
/* HOME: CHAIN or STOMP (2026-12-05). PRESET and SETLIST are kept only to read older records: they are now the LIST
 * screen (globals.list_mode), a stop before block 1 in both homes. */
enum { HOME_CHAIN, HOME_PRESET, HOME_STOMP, HOME_SETLIST, HOMES };
enum { LIST_PRESETS, LIST_SETLIST, LISTS };
#define FROST_GLOBAL_GROUP_BYTES FROST_GROUP_DATA
/* Setlists share the unused tail of glb-0. No extra storage sector. */
static uint32_t globals_record(void)
{uint32_t d=store_group(FROST_GLB_FIRM,"glb-0",FROST_GLOBAL_GROUP_BYTES);return d?d:store_group(FROST_GLB_FIRM,"glb-0",FROST_GLB_BYTES);}
enum { FOOT_BLOCK, FOOT_CTL, FOOT_AB };   /* FOOTSWITCH -> FOOTSW: what a tap does on the CHAIN home */
typedef struct {
    int eq_db[3];                    /* output BASS/MIDDLE/TREBLE, -12..12 dB */
    int in_gain_db;                  /* -20..+20 */
    unsigned out_level;              /* 0..100 % */
    unsigned out_mode;               /* 0 mono, 1 stereo, 2 balanced (mono signal inverted on the right output) */
    unsigned cab_override;           /* 0 off, 1 on: every IR block bypassed */
    unsigned brightness;             /* 0..100 %, steps of 10 */
    unsigned home;                   /* HOME_* */
    unsigned last_preset;            /* 0..59, 255 = none */
    unsigned tuner_ref;              /* tuner reference A4, 425..450 Hz */
    unsigned foot_hold;              /* FOOTSWITCH -> HOLD, a footswitch hold on any home screen: 0 tuner, 1 back (previous preset / song part) */
    unsigned factory_state;          /* 0 fresh, 1 initialized/skipped, 2 seeding */
    unsigned tap_note;               /* 32t: 0 quarter, 1 dotted eighth, 2 eighth */
    unsigned tempo_light;            /* 32t: 1 = footswitch LED flashes the tempo */
    unsigned tap_tempo;              /* 32u: 1 = footswitch hold on a tempo effect taps; 0 (default) = as before */
    unsigned footswitch_ctl;          /* FOOT_BLOCK (default) the selected block, FOOT_CTL the preset's CTL group, FOOT_AB the last two presets */
    unsigned tap_target;             /* 0 (default) = a tap sets the selected effect, 1 = every tempo effect in the chain */
    unsigned direct_monitor;         /* 1 (default) = hear the chain alongside USB playback */
    unsigned usb_rec;                /* USB recording: 0 (default) = the stereo output, 1 = WET+DRY (left effects, right dry guitar) */
    unsigned bluetooth;              /* 1 (default) = BLE MIDI enabled */
    unsigned led_on;                 /* footswitch LED colour of an effect that is on: FROST_LED_ON_* (0 = mint, as before) */
    unsigned led_off;                /* ... and of an effect that is off: FROST_LED_OFF_* (0 = dim red, as before) */
    unsigned chain_size;             /* DISPLAY -> SIGNAL CHAIN: 0 small, 1 medium (default, the 2x3 grid), 2 large */
    unsigned list_mode;              /* DISPLAY -> LIST: LIST_PRESETS (default) or LIST_SETLIST, the screen before block 1 */
    unsigned ab_preset;              /* FOOTSWITCH = A/B: the other preset of the pair, as last written, 255 = none */
    unsigned bass_input;             /* AUDIO -> INSTRUMENT: the INSTR a newly added effect starts with, 0 GTR (default), 1 BASS (slot_editor.h arm_new_effect) */
} FrostGlobals;
/* FOOTSWITCH -> LED ON / LED OFF choices (slot_editor.h led_colour). EFFECT follows the selected effect's category colour. */
enum { FROST_LED_ON_MINT, FROST_LED_ON_GREEN, FROST_LED_ON_BLUE, FROST_LED_ON_ICE, FROST_LED_ON_PURPLE, FROST_LED_ON_PINK, FROST_LED_ON_RED, FROST_LED_ON_ORANGE, FROST_LED_ON_YELLOW, FROST_LED_ON_WHITE, FROST_LED_ON_EFFECT, FROST_LED_ON_CHOICES };
enum { FROST_LED_OFF_DIM_RED, FROST_LED_OFF_DARK, FROST_LED_OFF_DIM_BLUE, FROST_LED_OFF_DIM_WHITE, FROST_LED_OFF_DIM_EFFECT, FROST_LED_OFF_CHOICES };
static FrostGlobals globals;
/* Performance controls are volatile: MIDI never saves global preferences. */
static unsigned midi_bypass;
/* MIDI CC 92/93/94 override the saved tap tempo settings until restart or
 * until that setting is edited in GLOBAL SETTINGS (255 = no override). */
static unsigned midi_tap_tempo=255u,midi_tap_note=255u,midi_tap_target=255u;
static unsigned tap_tempo_on(void){return midi_tap_tempo<=1u?midi_tap_tempo:globals.tap_tempo;}
static unsigned tap_note_now(void){return midi_tap_note<=2u?midi_tap_note:globals.tap_note;}
static unsigned tap_target_now(void){return midi_tap_target<=1u?midi_tap_target:globals.tap_target;}
static unsigned global_output_flags(void){return (globals.out_mode==2u?FROST_GLOBAL_BALANCED:(globals.out_mode&1u)) | (globals.usb_rec?FROST_GLOBAL_USB_DRY:0u) | (midi_bypass?FROST_GLOBAL_BYPASS:0u);}
void gp5_backlight_duty(unsigned percent);
static void globals_defaults(FrostGlobals *g)
{g->eq_db[0]=g->eq_db[1]=g->eq_db[2]=0;g->in_gain_db=0;g->out_level=100;g->out_mode=0;g->cab_override=0;g->brightness=100;g->home=HOME_CHAIN;g->usb_rec=0;g->last_preset=255;g->tuner_ref=440;g->foot_hold=0;g->factory_state=0;g->tap_note=0;g->tempo_light=1;g->tap_tempo=0;g->tap_target=0;g->footswitch_ctl=0;g->direct_monitor=1;g->bluetooth=1;g->led_on=FROST_LED_ON_EFFECT;g->led_off=FROST_LED_OFF_DARK;g->chain_size=1u;g->list_mode=LIST_PRESETS;g->ab_preset=255;g->bass_input=0;}
static int globals_valid(const FrostGlobals *g)
{return g->eq_db[0]>=-12 && g->eq_db[0]<=12 && g->eq_db[1]>=-12 && g->eq_db[1]<=12 && g->eq_db[2]>=-12 && g->eq_db[2]<=12 && g->in_gain_db>=-20 && g->in_gain_db<=20 && g->out_level<=100 && g->out_mode<=2 && g->usb_rec<=1u && g->cab_override<=1 &&
        g->brightness<=100 && g->brightness%10u==0 && g->home<HOMES && g->foot_hold<=1u && (g->last_preset<FROST_PRESETS || g->last_preset==255) && g->tuner_ref>=425u && g->tuner_ref<=450u && g->tap_note<=2u && g->tempo_light<=1u && g->tap_tempo<=1u && g->tap_target<=1u && g->footswitch_ctl<=FOOT_AB && g->direct_monitor<=1u && g->bluetooth<=1u && g->led_on<FROST_LED_ON_CHOICES && g->led_off<FROST_LED_OFF_CHOICES && g->chain_size<=2u && g->list_mode<LISTS && (g->ab_preset<FROST_PRESETS || g->ab_preset==255) && g->bass_input<=1u;}
/* record: 'FG' 1 0 | in_gain(i8) out_level out_mode cab brightness home last_preset 0 | ... | led_on+1 @24 led_off+1 @25 chain_size+1 @26 list_mode+1 @27 usb_rec+1 @28 A/B @29 A/B pair+1 @30 instrument+1 @31 | 0... | crc32 @60 */
static unsigned globals_instrument_kept;   /* the record holds INSTRUMENT (byte 31): an older one needs a save even when the choice is the same */
static void globals_read(void)
{
    char name[8];uint32_t d;FrostGlobals g;
    globals_defaults(&globals);globals_instrument_kept=0;
    store_group_name(name,'g','l','b',0);
    if(!(d=globals_record()))return;
    if(FROST_FILE_AT(d)[0]!=0x46 || FROST_FILE_AT(d)[1]!=0x47 || FROST_FILE_AT(d)[2]!=1u ||
       files_crc(d,60)!=files_word(d+60))return;
    g.in_gain_db=(int)(int8_t)FROST_FILE_AT(d)[4];g.out_level=FROST_FILE_AT(d)[5];g.out_mode=FROST_FILE_AT(d)[6];
    g.cab_override=FROST_FILE_AT(d)[7];g.brightness=FROST_FILE_AT(d)[8];g.home=FROST_FILE_AT(d)[9];g.last_preset=FROST_FILE_AT(d)[10];
    g.tuner_ref=FROST_FILE_AT(d)[11]?400u+FROST_FILE_AT(d)[11]:440u;   /* 0 (a 31v record) = 440 */
    g.foot_hold=FROST_FILE_AT(d)[12]?FROST_FILE_AT(d)[12]-1u:0u;   /* byte 12 was SETLIST HOLD: 1 TUNER, 2 PREV PART (now BACK); 0 = tuner */
    g.factory_state=FROST_FILE_AT(d)[13]<=2u?FROST_FILE_AT(d)[13]:1u;
    for(unsigned i=0;i<3u;++i)g.eq_db[i]=(int)(int8_t)FROST_FILE_AT(d)[14u+i];
    g.tap_note=FROST_FILE_AT(d)[17]?FROST_FILE_AT(d)[17]-1u:0u;       /* 32t; 0 (older record) = quarter */
    g.tempo_light=FROST_FILE_AT(d)[18]?FROST_FILE_AT(d)[18]-1u:1u;    /* 32t; 0 (older record) = on */
    g.tap_tempo=FROST_FILE_AT(d)[19]?FROST_FILE_AT(d)[19]-1u:0u;      /* 32u; 0 (older record) = off */
    g.tap_target=FROST_FILE_AT(d)[20]?FROST_FILE_AT(d)[20]-1u:0u;     /* 0 (older record) = selected */
    g.footswitch_ctl=FROST_FILE_AT(d)[29]==1u?FOOT_AB:FROST_FILE_AT(d)[21];   /* A/B has its own byte: an earlier firmware reads BLOCK */
    g.direct_monitor=FROST_FILE_AT(d)[22]?FROST_FILE_AT(d)[22]-1u:1u; /* older record = on */
    g.bluetooth=FROST_FILE_AT(d)[23]?FROST_FILE_AT(d)[23]-1u:1u; /* older record = on */
    g.led_on=FROST_FILE_AT(d)[24]?FROST_FILE_AT(d)[24]-1u:FROST_LED_ON_MINT;      /* older record = mint */
    g.led_off=FROST_FILE_AT(d)[25]?FROST_FILE_AT(d)[25]-1u:FROST_LED_OFF_DIM_RED; /* older record = dim red */
    g.chain_size=FROST_FILE_AT(d)[26]?FROST_FILE_AT(d)[26]-1u:1u;                 /* older record = medium */
    g.list_mode=FROST_FILE_AT(d)[27]?FROST_FILE_AT(d)[27]-1u:g.home==HOME_SETLIST?LIST_SETLIST:LIST_PRESETS;
    g.usb_rec=FROST_FILE_AT(d)[28]?FROST_FILE_AT(d)[28]-1u:0u;                    /* older record = stereo */
    g.ab_preset=FROST_FILE_AT(d)[30]?FROST_FILE_AT(d)[30]-1u:255u;                /* older record = none yet */
    g.bass_input=FROST_FILE_AT(d)[31]?FROST_FILE_AT(d)[31]-1u:0u;                 /* older record = GTR */
    if(g.home==HOME_PRESET || g.home==HOME_SETLIST){g.list_mode=g.home==HOME_SETLIST?LIST_SETLIST:LIST_PRESETS;g.home=HOME_CHAIN;}   /* older homes: the chain with that LIST */
    if(globals_valid(&g)){globals=g;globals_instrument_kept=FROST_FILE_AT(d)[31]!=0u;}
}
static unsigned globals_kept_rec;
static unsigned globals_due;static uint32_t globals_next;     /* a save waits for the background writer, not before globals_next */
static void globals_load(void)
{   /* recording is mono here: the choice stays in the record as it was */
    globals_read();globals_kept_rec=globals.usb_rec;globals.usb_rec=0;globals_due=0;
}
/* 1 = written (or nothing to do). */
static int globals_save(uint32_t now)
{
    (void)now;globals_due=1;return 1;       /* written by globals_service */
}
static int globals_write(uint32_t now)
{
    if(store_job.step)return 0;
    char name[8];unsigned i,bytes=FROST_GLB_BYTES;uint32_t old;
    if(files_host_written && (uint32_t)(now-files_host_write_ms)<FROST_STORE_GUARD_MS)return 0;
    old=store_group(FROST_GLB_FIRM,"glb-0",FROST_GLOBAL_GROUP_BYTES);
    if(old){bytes=FROST_GLOBAL_GROUP_BYTES;for(i=64u;i<bytes;++i)store_buf[i]=FROST_FILE_AT(old)[i];}
    for(i=0;i<FROST_GLB_BYTES;++i)store_buf[i]=0;
    store_buf[0]=0x46;store_buf[1]=0x47;store_buf[2]=1;
    store_buf[4]=(uint8_t)(int8_t)globals.in_gain_db;store_buf[5]=(uint8_t)globals.out_level;store_buf[6]=(uint8_t)globals.out_mode;
    store_buf[7]=(uint8_t)globals.cab_override;store_buf[8]=(uint8_t)globals.brightness;store_buf[9]=(uint8_t)globals.home;
    store_buf[10]=(uint8_t)globals.last_preset;store_buf[11]=(uint8_t)(globals.tuner_ref-400u);
    store_buf[12]=(uint8_t)(globals.foot_hold+1u);
    store_buf[13]=(uint8_t)globals.factory_state;
    for(i=0;i<3u;++i)store_buf[14u+i]=(uint8_t)(int8_t)globals.eq_db[i];
    store_buf[17]=(uint8_t)(globals.tap_note+1u);store_buf[18]=(uint8_t)(globals.tempo_light+1u);store_buf[19]=(uint8_t)(globals.tap_tempo+1u);store_buf[20]=(uint8_t)(globals.tap_target+1u);
    store_buf[21]=globals.footswitch_ctl==FOOT_CTL;store_buf[29]=globals.footswitch_ctl==FOOT_AB;
    store_buf[22]=(uint8_t)(globals.direct_monitor+1u);
    store_buf[23]=(uint8_t)(globals.bluetooth+1u);
    store_buf[24]=(uint8_t)(globals.led_on+1u);store_buf[25]=(uint8_t)(globals.led_off+1u);store_buf[26]=(uint8_t)(globals.chain_size+1u);store_buf[27]=(uint8_t)(globals.list_mode+1u);store_buf[28]=(uint8_t)(globals.usb_rec+1u);
    store_buf[30]=globals.ab_preset<FROST_PRESETS?(uint8_t)(globals.ab_preset+1u):0u;
    store_buf[31]=(uint8_t)(globals.bass_input+1u);
    store_buf[28]=(uint8_t)(globals_kept_rec+1u);
    frost_wire_put32(store_buf+60,store_crc_ram(store_buf,60));
    {uint32_t d=globals_record();for(i=0;d && i<FROST_GLB_BYTES && FROST_FILE_AT(d)[i]==store_buf[i];++i){}if(d && i==FROST_GLB_BYTES)return 1;}   /* nothing new */
    store_group_name(name,'g','l','b',0);
    if(!store_write_group(FROST_GLB_FIRM,name,bytes))return 0;
    globals_instrument_kept=1;return 1;
}
/* 0 % keeps a faint backlight (1 %) so the screen can still be read in the dark. */
static void globals_apply_backlight(void){gp5_backlight_duty(globals.brightness?globals.brightness:1u);}
/* Host commands may temporarily override this saved preference. */
static unsigned direct_monitor_now(void)
{
#ifdef FROST_USB_AUDIO
    return (unsigned)gp5_usb_audio_direct();
#else
    return globals.direct_monitor;
#endif
}
static void globals_apply_direct_monitor(void)
{
#ifdef FROST_USB_AUDIO
    gp5_usb_audio_set_direct((int)globals.direct_monitor);
#endif
}
static void globals_apply_bluetooth(void)
{
#ifdef FROST_USB_AUDIO
    gp5_bt_set_enabled((int)globals.bluetooth);
#endif
}
static inline unsigned globals_level(unsigned knob_level){return knob_level*globals.out_level/100u;}
#define FROST_GLOBALS_RETRY_MS 5000u
static void globals_service(uint32_t now)
{
    if(store_job_failed==FROST_GLB_FIRM){store_job_failed=0;globals_due=1;globals_next=now+FROST_GLOBALS_RETRY_MS;}
    if(!globals_due || store_job.step || (int32_t)(now-globals_next)<0)return;
    globals_due=0;
    if(!globals_write(now)){globals_due=1;globals_next=now+FROST_GLOBALS_RETRY_MS;}
}
/* Factory reset: erase the whole storage area (presets, AMP models, IRs, settings). */
static void globals_factory_erase(void)
{
    unsigned s;
    while(store_job.step)store_job_tick();
    store_job_failed=0;
    for(s=0;s<FROST_FILES_SECTORS;++s)if(!store_sector_blank(s))(void)frost_flash_erase(FROST_FILES_BASE+s*FROST_FILES_SECTOR);
    gp5_uart0_rx_err_clear();gp5_uart0_rx_int_clear();++files_epoch;
    globals_defaults(&globals);globals_instrument_kept=0;
    globals_kept_rec=0;   /* and the factory presets come again (factory_store.h) */
}

/* ---- DSP sync (reconcile) ---- */
enum { GLB_IDLE, GLB_SENT };
typedef struct {
    unsigned state,awaiting,known,retries;
    unsigned eq_known;int dsp_eq[3];
    int dsp_gain_ddb;unsigned dsp_cab,dsp_mode;
    uint32_t next_check;uint8_t saved[FROST_GLOBAL_REQUEST_BYTES];
} FrostGlobalClient;
static void global_client_init(FrostGlobalClient *c,uint32_t now)
{c->eq_known=0;c->dsp_eq[0]=c->dsp_eq[1]=c->dsp_eq[2]=0;c->state=c->awaiting=c->known=c->retries=0;c->dsp_gain_ddb=0;c->dsp_cab=c->dsp_mode=0;c->next_check=now;}
static int global_client_base_wanted(const FrostGlobalClient *c)
{return !c->known || c->dsp_gain_ddb!=globals.in_gain_db*10 || c->dsp_cab!=globals.cab_override || c->dsp_mode!=global_output_flags();}
static int global_client_wanted(const FrostGlobalClient *c)
{return global_client_base_wanted(c) || !c->eq_known || c->dsp_eq[0]!=globals.eq_db[0] || c->dsp_eq[1]!=globals.eq_db[1] || c->dsp_eq[2]!=globals.eq_db[2];}
static int global_client_due(const FrostGlobalClient *c,const FrostEditor *e,uint32_t now)
{
    /* Bypass must not starve behind a continuous expression stream. It may
     * precede unsent parameter edits, never an immutable in-flight retry or route. */
    unsigned bypass_changed=midi_bypass!=((c->dsp_mode&FROST_GLOBAL_BYPASS)!=0);
    unsigned idle=!editor_pending(e) || (bypass_changed && !e->saved_len && !e->awaiting && !e->route_state);
    return c->state!=GLB_IDLE || (editor_editable(e) && idle && (int32_t)(now-c->next_check)>=0 && global_client_wanted(c));
}
static unsigned global_client_next(FrostGlobalClient *c,FrostEditor *e,uint8_t *p,uint32_t now)
{
    unsigned i;uint32_t token;
    if(c->awaiting)return 0;
    if(c->state==GLB_IDLE){
        if(!global_client_wanted(c))return 0;
        if(!(token=editor_token(e)))return 0;
        if(global_client_base_wanted(c)){
        editor_header(c->saved,FROST_GLOBAL_COMMAND,FROST_GLOBAL_REQUEST_BYTES,token);
        frost_wire_put32(c->saved+12,FROST_GLOBAL_SET);frost_wire_put32(c->saved+16,(uint32_t)(globals.in_gain_db*10));
        frost_wire_put32(c->saved+20,globals.cab_override);frost_wire_put32(c->saved+24,global_output_flags());
        }else{
            editor_header(c->saved,FROST_GLOBAL_EQ_COMMAND,FROST_GLOBAL_REQUEST_BYTES,token);
            frost_wire_put32(c->saved+12,FROST_GLOBAL_SET);
            for(i=0;i<3u;++i)frost_wire_put32(c->saved+16+4*i,(uint32_t)globals.eq_db[i]);
        }
        c->state=GLB_SENT;c->retries=0;
    }else if(++c->retries>4u){c->state=GLB_IDLE;c->known=c->eq_known=0;c->next_check=now+1000u;return 0;}
    for(i=0;i<FROST_GLOBAL_REQUEST_BYTES;++i)p[i]=c->saved[i];
    return FROST_GLOBAL_REQUEST_BYTES;
}
static int global_client_reply(FrostGlobalClient *c,const uint8_t *p,unsigned n,uint32_t now)
{
    uint32_t status;
    c->awaiting=0;
    if(!p || n!=FROST_GLOBAL_REPLY_BYTES || p[0]!=c->saved[0] || p[1]!=0x7f || p[2]!=n || p[3] ||
       frost_wire_get32(p+4)!=1u || frost_wire_get32(p+8)!=frost_wire_get32(c->saved+8))return 0;   /* resend */
    status=frost_wire_get32(p+12);c->state=GLB_IDLE;
    if(c->saved[0]==0x50){
        c->eq_known=status==FROST_SLOT_APPLIED;
        if(c->eq_known)for(unsigned i=0;i<3u;++i)c->dsp_eq[i]=(int)(int32_t)frost_wire_get32(p+16+4*i);
        c->next_check=now+(c->eq_known?0u:1000u);return c->eq_known;
    }
    c->known=1;
    c->dsp_gain_ddb=(int)(int32_t)frost_wire_get32(p+16);c->dsp_cab=frost_wire_get32(p+20);c->dsp_mode=frost_wire_get32(p+24);
    if(status!=FROST_SLOT_APPLIED){c->known=status==FROST_SLOT_BUSY;c->next_check=now+(status==FROST_SLOT_BUSY?100u:1000u);if(status!=FROST_SLOT_BUSY)c->known=0;return 0;}
    c->next_check=now;return 1;
}
#endif
