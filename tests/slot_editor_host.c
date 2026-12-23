#include <stdint.h>
#include "gp5_firmware.h"
#include "engine/metadata.h"
static uint32_t GP5_CYCLES_LAST,GP5_CYCLES_WORST,GP5_LATE_BLOCKS;
#define GP5_BLOCK 64u
#define GP5_FULL_SCALE 2147483648.0f
static uint8_t response[128];static unsigned response_bytes,reply_count;
static uint32_t gp5_get32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void gp5_ack(void){response_bytes=0;++reply_count;}
static void gp5_reply(const uint8_t *p,uint32_t n){unsigned i;response_bytes=n;++reply_count;for(i=0;i<n && i<128;++i)response[i]=p[i];}
#ifdef FROST_HOST_FAST_CONTROL
#define FROST_CONTROL_SCHEDULER 1
static void send_frame(const uint8_t *p,unsigned n){gp5_reply(p,n);}
#endif
/* 32h: stand-in for the pedal's overlay-pool admission (frost_ovl_fits, ARM
 * only): a route or preset containing host_full_type does not fit. */
static unsigned host_full_type=255u;
static int host_route_admit(const unsigned *t){unsigned i;for(i=0;i<FROST_SLOT_COUNT;++i)if(host_full_type!=255u && t[i]==host_full_type)return 0;return 1;}
#define FROST_ROUTE_ADMIT(t) host_route_admit(t)
/* 32i: the real load table and estimate; the budget is a variable so other
 * tests keep their chains (default: unlimited). */
static uint32_t host_load_budget=UINT32_MAX;
#define FROST_LOAD_ADMIT 1
#define FROST_LOAD_BUDGET_CYCLES host_load_budget
#define fw_init dsp_init
#include "../firmware/dsp/firmware.h"
#undef fw_init
#ifdef FROST_TEST_USB_MONITOR
#define FROST_USB_AUDIO 1
static unsigned host_direct=1,host_bluetooth=1;
void gp5_bt_set_enabled(int on){host_bluetooth=on!=0;}
void gp5_usb_audio_set_direct(int on){host_direct=on!=0;}
int gp5_usb_audio_direct(void){return (int)host_direct;}
#endif
static uint32_t now;
static uint16_t pixels[160*80];static unsigned bad_blit;
uint32_t gp5_ms(void){return now;}
void gp5_text(unsigned row,const char *s){(void)row;(void)s;bad_blit=1;}
void gp5_blit(unsigned x,unsigned y,unsigned w,unsigned h,const uint16_t *p)
{unsigned i,j;if(x+w>160 || y+h>80){bad_blit=1;return;}for(j=0;j<h;++j)for(i=0;i<w;++i)pixels[(y+j)*160+x+i]=p[j*w+i];}
/* Controller flash files run A, simulated (flash_files.h reads it memory-mapped). */
static uint8_t host_files[33u*4096u];static unsigned host_rx_resets,host_flash_ops,host_flash_cut,host_flash_cut_bytes;
/* Power-cut injection: after host_flash_cut operations (0 = never) flash stops changing;
 * the cutting operation applies only its first host_flash_cut_bytes bytes. */
#ifndef FROST_FILE_AT   /* tests/native_frost/web.c has more flash */
static uint8_t host_captures[0xdc000];   /* 0x060000: the captures' place, erased */
#define HOST_CAPTURES sizeof host_captures
#define FROST_FILE_AT(a) ((const volatile uint8_t *)((a)<0x13c000u?host_captures+((a)-0x060000u):host_files+((a)-0x13f000u)))
#define HOST_FLASH_REFUSED(a,n) (((a)<0x060000u || (a)>=0x13c000u || (n)>0x13c000u-(a)) && ((a)<0x13f000u || (a)>=0x160000u || (n)>0x160000u-(a)))
#endif
int gp5_flash_erase(uint32_t a)
{unsigned i,n=4096u;if(HOST_FLASH_REFUSED(a,n) || (a&4095u))return -1;
 if(host_flash_cut){if(host_flash_ops>=host_flash_cut)return 0;if(host_flash_ops+1u==host_flash_cut)n=host_flash_cut_bytes<n?host_flash_cut_bytes:n;}
 for(i=0;i<n;++i)((uint8_t *)FROST_FILE_AT(a))[i]=0xff;++host_flash_ops;return 0;}
int gp5_flash_program(uint32_t a,const uint32_t *src,unsigned n)
{unsigned i;const uint8_t *b=(const uint8_t *)src;if(HOST_FLASH_REFUSED(a,n) || (n&3u) || (a&3u))return -1;
 if(host_flash_cut){if(host_flash_ops>=host_flash_cut)return 0;if(host_flash_ops+1u==host_flash_cut && host_flash_cut_bytes<n)n=host_flash_cut_bytes&~3u;}
 for(i=0;i<n;++i)((uint8_t *)FROST_FILE_AT(a))[i]&=b[i];++host_flash_ops;return 0;}
void gp5_uart0_rx_err_clear(void){++host_rx_resets;}
void gp5_uart0_rx_int_clear(void){}
static unsigned host_backlight=100;void gp5_backlight_duty(unsigned percent){host_backlight=percent;}
#ifndef FROST_HOST_STORE   /* tests/native_frost has stored captures and cabs, or the real store */
#include "empty_store.h"
/* The background calls finish at once here; tests/native_frost/flash_pieces.h runs them piece by piece. */
int gp5_flash_erase_begin(uint32_t a,uint32_t budget){(void)budget;return gp5_flash_erase(a);}
int gp5_flash_program_begin(uint32_t a,const uint32_t *src,unsigned n,uint32_t budget){(void)budget;return (a&255u)+n>256u?-1:gp5_flash_program(a,src,n);}
int gp5_flash_service(uint32_t budget){(void)budget;return 0;}
#endif
#define FROST_SLOT_EDITOR 1
#include "../firmware/controller/firmware.c"
static unsigned drop_count,drop_mode,wire_calls,mutations,poison,busy_reads;
static unsigned dsp_link_raw(const uint8_t *p,unsigned n,uint8_t *out,unsigned max,unsigned wait,uint8_t *status)
{
    unsigned i,cmd=(unsigned)p[0]|((unsigned)p[1]<<8),mutation=cmd==FROST_ROUTE_WRITE_COMMAND ||
        (cmd==FROST_SLOT_COMMAND && frost_wire_get32(p+12)!=FROST_SLOT_GET) ||
        (cmd==FROST_PRESET_COMMAND && frost_wire_get32(p+12)!=FROST_PRESET_STATUS) ||
        (cmd==FROST_QUICK_COMMAND && n>12u) ||
        (cmd==FROST_POLICY_COMMAND && frost_wire_get32(p+12)==FROST_POLICY_SET);
    unsigned affected=mutation || cmd==FROST_QUICK_COMMAND || cmd==FROST_IR_COMMAND || cmd==FROST_PRESET_READ_COMMAND || cmd==FROST_POLICY_COMMAND;
    (void)wait;++wire_calls;if(mutation)++mutations;
#ifdef FROST_HOST_REQUEST_HOOK
    if(FROST_HOST_REQUEST_HOOK(p,n)){*status=0x14;return 0;}
#endif
    if(affected && drop_count && drop_mode==3){--drop_count;*status=0;return 0;}
    response_bytes=0;fw_command(cmd,p,n);
    if(poison && !mutation){
        if(poison==1 && cmd==FROST_ROUTE_STATUS_COMMAND){response[39]=response[38];poison=0;}
        else if(poison==2 && cmd==FROST_SLOT_COMMAND){response[32]^=1;poison=0;}
        else if(poison==3 && cmd==FROST_SLOT_COMMAND){frost_wire_put32(response+36,0x7fc00000u);poison=0;}
    }
    /* 32q: the next `busy_reads` preset read-back replies say BUSY (a chain transition). */
    if(busy_reads && cmd==FROST_PRESET_READ_COMMAND && response_bytes>=16){frost_wire_put32(response+12,FROST_SLOT_BUSY);--busy_reads;}
    if(affected && drop_count){--drop_count;
        if(drop_mode==1){*status=0;return 0;}
        if(drop_mode==2 && response_bytes>=12)response[8]^=0x40;
    }
    for(i=0;i<response_bytes && i<max;++i)out[i]=response[i];*status=1;return response_bytes;
}
static uint32_t fx_next,fx_startup_acked;
#define DSP_CTL_DONE 1
#if defined(_WIN32)
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
API void ge_init(void){unsigned k;++files_epoch;files_host_written=0;files_host_write_ms=0;for(k=0;k<sizeof(host_files);++k)host_files[k]=0xff;
#ifdef HOST_CAPTURES
 for(k=0;k<HOST_CAPTURES;++k)host_captures[k]=0xff;
#ifndef FROST_HOST_STORE
 for(k=0;k<sizeof host_store_names;++k)((char *)host_store_names)[k]=0;
#endif
#endif
 host_rx_resets=host_flash_ops=host_flash_cut=host_flash_cut_bytes=0;now=1000;bad_blit=drop_count=drop_mode=wire_calls=mutations=poison=0;fx_next=fx_startup_acked=0;dsp_init();fw_init();fw_dsp_ready();}
API void ge_tick(void){unsigned dsp_ctl_step=DSP_CTL_DONE;
#include "../firmware/controller/slot_transport.inc"
}
API void ge_audio(unsigned blocks){int32_t x[64]={0},l[64],r[64];while(blocks--)fw_process(x,l,r);}
API void ge_advance(unsigned ms){now+=ms;}
API void ge_site_command(void){fw_site_command();}   /* a website command, as bank_host.inc marks it */
/* 20 ms of the main loop: many passes, each with one step of the background writer (tests/native_frost steps it singly). */
#ifndef HOST_WRITER_PASSES
#define HOST_WRITER_PASSES 32u
#endif
API void ge_pump(unsigned n){unsigned k;while(n--){ge_tick();for(k=0;k<HOST_WRITER_PASSES;++k)save_service(now);ge_audio(1);now+=20;}}
/* settled: the editor in step with the DSP and no save still being written in the background */
API unsigned ge_ready(void){return fw_editor_ready() && !save_running() && !store_job.step;}
API unsigned ge_expression(void){return frost_expression_q;}
API float ge_input_volume(void){return frost_expr_volume.target*frost_expr_volume.target;}   /* expression pedal input volume on the DSP */
API float ge_input_gain(void){return frost_in_gain;}
/* The DSP side alone: an expression volume command (kind 2) as the controller sends it. */
API void ge_dsp_expression_volume(unsigned v){uint8_t q[12]={0x52,0x7f,12,0,2,0,0,0,(uint8_t)v,0,0,0};(void)fw_command(FROST_EXPRESSION_COMMAND,q,12);}
API int ge_enable(unsigned slot,unsigned on){return editor_queue_enable(&editor,slot,on);}
API void ge_midi(unsigned cin,unsigned status,unsigned d1,unsigned d2){uint8_t p[4]={(uint8_t)cin,(uint8_t)status,(uint8_t)d1,(uint8_t)d2};fw_midi_event(p);}
API unsigned ge_midi_bypass(void){return midi_bypass;}
API unsigned ge_midi_volume(void){return midi_volume;}
API unsigned ge_midi_tempo(void){return midi_tempo;}
API unsigned ge_midi_pending(void){return midi_preset;}
API int ge_midi_editable(void){return midi_editable();}
API void ge_host_wrote_flash(void){files_host_written=1;files_host_write_ms=now;}   /* as after a USB file write: busy for the store guard */
API unsigned ge_dsp_global_flags(void){return frost_global_mode;}
/* AUDIO -> INSTRUMENT: saved choice and its label; set: the choice without the menu (the INSTR new effects start with). */
API unsigned ge_bass_input(void){return globals.bass_input;}
API const char *ge_bass_input_label(void){static char text[24];settings_value(SET_INSTRUMENT,text);return text;}
API void ge_set_bass_input(unsigned v){globals.bass_input=v;}
API float ge_bypass_sample(unsigned on,float dry,float wet){float d[64],w[64];unsigned i;frost_global_mode=on?2u:0u;for(i=0;i<64u;++i){d[i]=dry;w[i]=wet;}frost_bypass_blend(d,w);return w[63];}
API unsigned ge_editable(void){return editor_editable(&editor);}
API unsigned ge_selected(void){return selected;}
API unsigned ge_view(void){return view;}
API unsigned ge_parameter(void){return parameter;}
API unsigned ge_type(unsigned slot){return editor.types[slot];}
API unsigned ge_order(unsigned i){return editor.order[i];}
API unsigned ge_actual_order(unsigned i){return frost_chain.order[i];}
API void ge_busy_reads(unsigned n){busy_reads=n;}
API unsigned ge_tap_mode(void){return tap_mode;}
API unsigned ge_now(void){return now;}
API unsigned ge_led(void){return fw_active();}
API unsigned ge_led_choice(unsigned off){return off?globals.led_off:globals.led_on;}
API unsigned ge_chain_size(void){return globals.chain_size;}
API void ge_tap_note(unsigned n){globals.tap_note=n;}
API void ge_tempo_light(unsigned n){globals.tempo_light=n;}
API void ge_tap_tempo(unsigned n){globals.tap_tempo=n;}
API unsigned ge_tap_tempo_on(void){return tap_tempo_on();}
API void ge_tap_target(unsigned n){globals.tap_target=n;}
API unsigned ge_tap_target_on(void){return tap_target_now();}
API unsigned ge_tap_note_value(void){return tap_note_now();}
API unsigned ge_tap_saved(void){return globals.tap_tempo*100u+globals.tap_note*10u+globals.tap_target;}
API unsigned ge_tap_settings(void){return globals.tap_note*10u+globals.tempo_light;}
API void ge_select(unsigned slot){selected=slot;++generation;}
API const char *ge_store_name(unsigned i){static char out[17];store_preset_name(i,out);return out;}
API unsigned ge_enabled(unsigned slot){return editor.desired_enabled[slot];}
API int ge_value(unsigned slot,unsigned p){return editor_integer(&editor,slot,p);}
/* Existing transport/preset tests use the original scaled DSP domain. Keep it
 * explicit and separate from the actual human-facing knob API above/below. */
static unsigned ge_dsp_scale(unsigned slot,unsigned p)
{unsigned type=editor.types[slot];return type==FROST_GATE?1000000u:type==FROST_DELAY && p==0?1u:1000u;}
API int ge_value_raw(unsigned slot,unsigned p)
{float x=editor_float(editor.desired[slot][p])*(float)ge_dsp_scale(slot,p);return (int)(x>=0.0f?x+.5f:x-.5f);}
API unsigned ge_raw(unsigned slot,unsigned p){return editor.desired[slot][p];}
API unsigned ge_actual_type(unsigned slot){return frost_chain.slots[slot].type;}
API unsigned ge_actual_enabled(unsigned slot){return (unsigned)frost_chain.slots[slot].wet_target;}
API float ge_actual_value(unsigned slot,unsigned p){return frost_chain.slots[slot].target[p];}
API unsigned ge_revision(void){return editor.revision;}
API unsigned ge_actual_revision(void){return slot_protocol.revision;}
API unsigned ge_error(void){return editor.error;}
API unsigned ge_clash(void){return editor.clash;}   /* error 6: the block that holds the memory */
API unsigned ge_refusals(void){return editor.refusals;}
API unsigned ge_tail_cap(unsigned slot){return tail_cap_ms(slot);}   /* 2026-12-20: a tail delay's TIME cap in ms (0: none) */
API unsigned ge_route_state(void){return editor.route_state;}
API unsigned ge_calls(void){return wire_calls;}
API unsigned ge_mutations(void){return mutations;}
API unsigned ge_faults(void){return frost_chain.faults;}
API void ge_turn(int n){fw_para_turn(n);}
API void ge_press(void){now+=50;fw_para_push();now+=40;fw_para_release();}   /* a short press: down then up */
API void ge_long_press(void){now+=50;fw_para_push();now+=800;(void)fw_draw(0,0);fw_para_release();}
API void ge_foot(void){now+=50;fw_foot();if(!foot_held){now+=40;fw_foot_release();}}   /* a tap; hold-to-play modes stay held */
API void ge_foot_hold(void){now+=50;fw_foot();now+=800;(void)fw_draw(0,0);now+=40;fw_foot_release();}
API void ge_foot_release(void){now+=50;fw_foot_release();}
API void ge_foot_edge(unsigned down,unsigned ms){now+=ms;if(down)fw_foot();else fw_foot_release();}   /* raw switch edge after ms */
API unsigned ge_pick_category(void){return pick_category;}
API unsigned ge_pick_model(void){return pick_model;}
API unsigned ge_human_count(unsigned type){const FrostControlEffect *d=frost_control_find(type);return d?d->count:0;}
API unsigned ge_row_kind(unsigned row){return row_kind(frost_control_find(editor.types[selected]),row,0);}
API unsigned ge_row_total(void){return row_total(frost_control_find(editor.types[selected]));}
API unsigned ge_dirty(unsigned slot){return editor.dirty[slot];}
API void ge_drop(unsigned count,unsigned mode){drop_count=count;drop_mode=mode;}
API void ge_poison(unsigned mode){poison=mode;}
API void ge_reconnect(void){fw_dsp_ready();}
API void ge_dsp_reset(void){dsp_init();fw_dsp_ready();}
API unsigned ge_client_bytes(void){return sizeof(FrostEditor);}
API unsigned ge_paint(void){unsigned i;for(i=0;i<11;++i)if(!fw_draw(0,0))return bad_blit;return 2;}
API unsigned ge_pixel(unsigned i){return i<12800?pixels[i]:0;}
API int ge_queue(unsigned slot,unsigned p,int value){return editor_queue_parameter(&editor,slot,p,value);}
API int ge_queue_raw(unsigned slot,unsigned p,int value)
{if(slot>=FROST_SLOT_COUNT || p>=3)return 0;return editor_queue_raw(&editor,slot,p,editor_bits((float)value/(float)ge_dsp_scale(slot,p)));}
API int ge_human_meta(unsigned type,unsigned p,unsigned field)
{const FrostControlEffect *d=frost_control_find(type);const FrostControlParameter *c;
 if(!d || p>=d->count)return -999;c=&d->p[p];
 {int v[]={c->minimum,c->maximum,c->step,c->initial,c->scale};return field<5?v[field]:-999;}}
API float ge_to_dsp(unsigned type,unsigned p,int value){return frost_control_to_dsp(type,p,value);}
API int ge_from_dsp(unsigned type,unsigned p,float value){return frost_control_from_dsp(type,p,value);}
API const char *ge_human_name(unsigned type,unsigned p){return frost_control_find(type)->p[p].name;}
API float ge_dsp_meta(unsigned type,unsigned p,unsigned field)
{const FrostParameter *d=&frost_control_find(type)->dsp[p];return field==0?d->minimum:field==1?d->maximum:d->initial;}
API const char *ge_human_hint(unsigned type,unsigned p){return frost_control_hint(type,p);}
API const char *ge_human_text(unsigned slot,unsigned p)
{static char out[32];const FrostControlEffect *d=frost_control_find(editor.types[slot]);formatted(out,&d->p[p],editor_integer(&editor,slot,p));return out;}
API int ge_type_change(unsigned slot,unsigned type){uint8_t types[FROST_SLOT_COUNT],order[FROST_SLOT_COUNT];unsigned i;
    for(i=0;i<FROST_SLOT_COUNT;++i){types[i]=editor.types[i];order[i]=editor.order[i];}types[slot]=(uint8_t)type;
    return editor_queue_route(&editor,types,order,editor.pre);}
API int ge_wire(unsigned cmd,const uint8_t *p,unsigned n){response_bytes=0;return fw_command(cmd,p,n);}
/* beta.12: the website's reorder (7E 1F + one order byte per slot); returns its ok byte. */
API unsigned ge_web_order(const uint8_t *o,unsigned n)
{uint8_t q[2+FROST_SLOT_COUNT]={0x7e,0x1f},r[8]={0};unsigned i;if(n>FROST_SLOT_COUNT)return 255u;for(i=0;i<n;++i)q[2+i]=o[i];
 return fw_files_host(q,2+n,r,sizeof r)==3u?r[2]:255u;}
static uint8_t prepared[128];static unsigned prepared_bytes;
API unsigned ge_prepare(void){prepared_bytes=fw_editor_request(prepared);return prepared_bytes;}
API void ge_deliver(void){uint8_t r[48],status;unsigned n=dsp_link_raw(prepared,prepared_bytes,r,sizeof(r),100,&status);fw_editor_reply(status==1?r:0,status==1?n:0);}
API unsigned ge_prepared_word(unsigned i){return frost_wire_get32(prepared+4*i);}
API unsigned ge_preset_start(unsigned profile){return fw_preset_start(profile);}
API unsigned ge_preset_state(void){return preset_client.state;}
API unsigned ge_preset_error(void){return preset_client.error;}
API void ge_full_type(unsigned type){host_full_type=type;}
API void ge_load_budget(uint32_t cycles){host_load_budget=cycles;}
API uint32_t ge_load_default(void){return FROST_LOAD_BUDGET_DEFAULT;}
API uint32_t ge_load_estimate(const unsigned *types){return frost_load_estimate(types);}
API uint32_t ge_load_estimate_modes(const unsigned *types,const unsigned *modes){return frost_load_estimate_modes(types,modes)*100u;}
API uint32_t ge_load_chain(void){unsigned i,t[FROST_SLOT_COUNT];for(i=0;i<FROST_SLOT_COUNT;++i)t[i]=frost_chain.slots[i].type;return frost_load_estimate(t);}
API unsigned ge_popup(void){return popup_kind;}
API const char *ge_message(void){const char *m=editor_message();return m?m:"";}
API unsigned ge_preset_next(void){return preset_client.next;}
API unsigned ge_preset_bytes(void){return sizeof(FrostPresetClient);}
API unsigned ge_bank_word(unsigned profile,unsigned i){return frost_bank_word(profile,i);}
API unsigned ge_bank_count(void){return FROST_BANK_COUNT;}
API unsigned ge_bank_choice(void){return preset_choice;}
API const char *ge_bank_name(unsigned profile){return frost_bank_name(profile);}
static char bank_label[24];
API const char *ge_bank_label(unsigned profile){frost_bank_label(profile,bank_label);return bank_label;}
API unsigned ge_transfer_state(void){return preset_transfer.state;}
API unsigned ge_transfer_next(void){return preset_transfer.next;}
API unsigned ge_commands(void){return commands;}
API unsigned ge_transition(void){return frost_chain.transition;}
API unsigned ge_policy(unsigned slot){return frost_chain.slots[slot].bypass_policy;}
API unsigned ge_ir_taps(unsigned slot){return frost_chain.slots[slot].state.ir->taps;}
API float ge_ir_coefficient(unsigned slot,unsigned i){return frost_chain.slots[slot].state.ir->coefficients[i];}
API unsigned ge_token(void){return editor.token;}
API void ge_set_token(unsigned token){editor.token=token;}
API int ge_reply(const uint8_t *p,unsigned n){return fw_editor_reply(p,n);}
API unsigned ge_ram_save(unsigned profile){return fw_ram_save(profile);}
API unsigned ge_ram_valid(unsigned profile){return ram_bank_valid(profile);}
API unsigned ge_ram_word(unsigned profile,unsigned index){return ram_bank_word(profile,index);}
API unsigned ge_capture_state(void){return capture_client.state;}
API unsigned ge_capture_error(void){return capture_client.error;}
API unsigned ge_capture_bytes(void){return sizeof(FrostCaptureClient);}
API unsigned ge_ram_bytes(void){return sizeof(FrostRamBank);}
API unsigned ge_changed(void){return changed;}
API unsigned ge_pre(void){return editor.pre;}
API unsigned ge_actual_pre(void){return frost_chain.pre_count;}
API unsigned ge_choice(void){return choice;}
API unsigned ge_suspended(unsigned slot){return frost_chain.slots[slot].suspended;}
API unsigned ge_response_bytes(void){return response_bytes;}
API unsigned ge_response_byte(unsigned i){return i<response_bytes?response[i]:0;}
API int ge_muted(void){int32_t x[64]={0},l[64],r[64];unsigned i,before=reply_count;fw_process(x,l,r);for(i=0;i<64;++i)if(l[i] || r[i])return 0;return before==reply_count && frost_bench_mute && fw_level()==0;}
/* The computer's access to the stored files (flash_files.h). */
API unsigned ge_host(const uint8_t *q,unsigned n,uint8_t *out)
{static uint8_t pl[100];unsigned r,i;pl[0]=0x7e;pl[1]=n>=2?q[1]:0;r=fw_files_host(q,n,pl,sizeof pl);for(i=0;i<r && i<100;++i)out[i]=pl[i];return r;}
API unsigned ge_files_byte(unsigned off){return off<sizeof(host_files)?host_files[off]:0;}
/* 9-slot work: carry a whole simulated flash between builds with different slot counts. */
API unsigned ge_files_size(void){return sizeof(host_files);}
API void ge_files_get(uint8_t *out){unsigned k;for(k=0;k<sizeof(host_files);++k)out[k]=host_files[k];}
API void ge_files_set(const uint8_t *in){unsigned k;for(k=0;k<sizeof(host_files);++k)host_files[k]=in[k];++files_epoch;}
API unsigned ge_slot_count(void){return FROST_SLOT_COUNT;}
/* The background writer runs until nothing is left to write (or a cut flash stops changing). */
static void host_write_now(void){unsigned k;for(k=0;k<100u && (globals_due || store_job.step);++k){if(globals_due && !store_job.step && (int32_t)(now-globals_next)<0)now=globals_next;save_service(now);}}
API unsigned ge_make_ir_group(unsigned g){char name[8];unsigned k;name[0]='i';name[1]='r';name[2]='-';name[3]=(char)('0'+g/10u);name[4]=(char)('0'+g%10u);name[5]=name[6]=name[7]=0;
 for(k=0;k<3u*FROST_IR_RECORD_BYTES;++k)store_buf[k]=(uint8_t)k;k=(unsigned)store_write_group(FROST_IR_FIRM,name,3u*FROST_IR_RECORD_BYTES);host_write_now();return k;}
#if FROST_SLOT_COUNT>6u
API int ge_convert_record(const uint8_t *src,uint8_t *dst){return store_convert_record(src,dst);}
#endif
API unsigned ge_ir_slots(void){return FROST_IR_SLOTS;}
API unsigned ge_file_exists(unsigned ir,unsigned g){char name[8];
 if(ir){name[0]='i';name[1]='r';name[2]='-';name[3]=(char)('0'+g/10u);name[4]=(char)('0'+g%10u);name[5]=name[6]=name[7]=0;return files_find(FROST_IR_FIRM,name)!=0;}
 store_group_name(name,'p','s',(char)(g>=200u?'x':g>=100u?'n':'t'),g%100u);return files_find(FROST_PST_FIRM,name)!=0;}
API unsigned ge_rx_resets(void){return host_rx_resets;}
API unsigned ge_flash_ops(void){return host_flash_ops;}
/* Stage 2 stored presets (preset_store.h). */
API unsigned ge_store_preset(unsigned i){return store_preset(i)!=0;}
API const char *ge_preset_label(unsigned i){static char out[24];preset_label(i,out);return out;}
API unsigned ge_flash_save(unsigned i){return fw_flash_save(i);}
API unsigned ge_flash_load(unsigned i){return fw_flash_load(i);}
API int ge_record_words(const uint8_t *rec,uint32_t *w){return store_record_to_words(rec,w);}   /* what a stored record plays as */
API unsigned ge_preset_record(unsigned i,uint8_t *out){uint32_t r=store_preset(i);unsigned k;if(!r)return 0;for(k=0;k<FROST_PST_BYTES;++k)out[k]=FROST_FILE_AT(r)[k];return FROST_PST_BYTES;}
API unsigned ge_preset_choice(void){return preset_choice;}
API unsigned ge_preset_action(void){return preset_action;}
API void ge_host_wrote(void){files_host_written=1;files_host_write_ms=now;}   /* as a USB flash write just now, without touching flash */
API unsigned ge_name_pick(void){return name_pick;}
API const char *ge_name_text(void){return name_text;}
/* power cycle: controller and DSP restart, controller flash kept */
API void ge_reboot(void){dsp_init();fw_init();fw_dsp_ready();}
API void ge_flash_cut(unsigned ops,unsigned bytes){host_flash_ops=0;host_flash_cut=ops;host_flash_cut_bytes=bytes;}
/* Stage 2b global settings */
API unsigned ge_backlight(void){return host_backlight;}
API unsigned ge_level(void){return fw_level();}
API int ge_global(unsigned field){int v[]={globals.in_gain_db,(int)globals.out_level,(int)globals.out_mode,(int)globals.cab_override,(int)globals.brightness,(int)globals.home,(int)globals.last_preset};return field<7?v[field]:0;}
API int ge_dsp_global(unsigned field){int v[]={(int)(frost_in_gain_target*1000.0f+0.5f),(int)frost_ir_bypass,(int)frost_global_mode,frost_global_gain_ddb};return field<4?v[field]:0;}
API unsigned ge_settings_row(void){return settings_row;}
API const char *ge_firmware_text(void){static char s[24];settings_value(SET_VERSION,s);return s;}
API const char *ge_out_mode_text(void){static char s[24];settings_value(SET_OUT_MODE,s);return s;}
API unsigned ge_current_preset(void){return current_preset;}
API void ge_tick_draw(void){(void)fw_draw(0,0);}
/* Stage 2c tuner */
API int ge_tuner(unsigned field)
{int v[]={(int)tuner_client.have,tuner_client.note,(int)(tuner_client.cents*100.0f),(int)frost_tuner.active,(int)globals.tuner_ref,(int)(tuner_client.freq*100.0f),(int)tuner_client.dsp_active};return field<7?v[field]:0;}
/* Tuner exit (test_tuner_exit.py): nonzero words left in the delay ring the tuner borrows, and whether a block
 * without a workspace (its whole state in the slot) is exactly as its reset leaves it. */
API unsigned ge_ring_words(void){const uint32_t *w=(const uint32_t *)(const void *)frost_delay_workspace.line.pcm;unsigned i,n=0;for(i=0;i<(unsigned)(sizeof(frost_delay_workspace.line)/4u);++i)n+=w[i]!=0u;return n;}
API int ge_state_fresh(unsigned slot)
{FrostInstance copy=frost_chain.slots[slot];if(frost_type_workspace(copy.type)!=FROST_WORKSPACE_NONE)return -1;frost_instance_reset_history(&copy);return memcmp(&copy.state,&frost_chain.slots[slot].state,sizeof copy.state)==0;}
API unsigned ge_out_peak(unsigned blocks){int32_t x[64]={0},l[64],r[64];unsigned k,pk=0;while(blocks--){fw_process(x,l,r);for(k=0;k<64;++k){unsigned a=(unsigned)(l[k]<0?-l[k]:l[k]);if(a>pk)pk=a;}}return pk;}

API unsigned ge_set_order(void){return set_order;}
API unsigned ge_set_part(void){return set_part;}
API unsigned ge_set_count(void){setlist_refresh();return set_count;}
API unsigned ge_set_loaded(void){return set_loaded;}
API unsigned ge_set_error(void){return set_error;}
API unsigned ge_set_hold(void){return globals.foot_hold;}
API int ge_set_global(unsigned field,unsigned value){int ok;if(field==0)globals.home=value;else globals.foot_hold=value;ok=globals_save(now);host_write_now();return ok;}
API const char *ge_song_name(void){static char out[17];uint32_t s=setlist_song(set_order);setlist_name(s?s+2u:0,out);return out;}
API const char *ge_part_name(void){static char out[17];setlist_name(setlist_part(set_order,set_part),out);return out;}

API int ge_global_eq(unsigned band){return band<3?globals.eq_db[band]:0;}
API int ge_dsp_eq(unsigned band){return band<3?frost_global_eq.db[band]:0;}
API unsigned ge_settings_back_row(void){return SET_BACK;}
API unsigned ge_settings_menu(void){return settings_menu;}
API unsigned ge_settings_pos(void){return settings_pos;}
API unsigned ge_settings_count(void){return settings_count(settings_menu);}

API unsigned ge_ctl_mask(void){ctl_sync();return ctl_mask;}
API void ge_set_ctl_mask(unsigned m){unsigned i;ctl_mask=m&((1u<<FROST_SLOT_COUNT)-1u);for(i=0;i<FROST_SLOT_COUNT;++i)ctl_types[i]=editor.types[i];}
API unsigned ge_ctl_mode(void){return globals.footswitch_ctl;}

API const char *ge_firmware_name(void){static char s[24];settings_value(SET_FIRMWARE,s);return s;}

#ifdef FROST_TEST_USB_MONITOR
API unsigned ge_bluetooth_saved(void){return globals.bluetooth;}
API void ge_usb_rec_record(unsigned encoded);
API unsigned ge_bluetooth_now(void){return host_bluetooth;}
API unsigned ge_monitor_saved(void){return globals.direct_monitor;}
API unsigned ge_monitor_now(void){return direct_monitor_now();}
API void ge_monitor_override(unsigned on){gp5_usb_audio_set_direct((int)on);}
API const char *ge_monitor_label(void){static char text[24];settings_value(SET_DIRECT_MONITOR,text);return text;}
API unsigned ge_usb_rec(void){return globals.usb_rec;}
API const char *ge_usb_rec_label(void){static char text[24];settings_value(SET_USB_REC,text);return text;}
/* Simulate an older or corrupt-field record with a valid CRC. */
static void ge_media_record(unsigned offset,unsigned encoded)
{
    uint32_t d;uint8_t *p;
    (void)globals_save(now);host_write_now();d=globals_record();if(!d)return;
    p=host_files+d-0x13f000u;p[offset]=(uint8_t)encoded;
    frost_wire_put32(p+60,store_crc_ram(p,60));
}
API void ge_monitor_record(unsigned encoded){ge_media_record(22,encoded);}
API void ge_bluetooth_record(unsigned encoded){ge_media_record(23,encoded);}
API void ge_usb_rec_record(unsigned encoded){ge_media_record(28,encoded);}
API void ge_bass_input_record(unsigned encoded){ge_media_record(31,encoded);}
API unsigned ge_glb_byte(unsigned offset){uint32_t d=globals_record();return d && offset<64u?host_files[d-0x13f000u+offset]:256u;}
#endif
/* Plant a named IR (index 0..FROST_IR_SLOTS-1) record in the simulated flash, keeping the
 * other records of its group; the name is the record's first 16 bytes, the record CRCs are valid. 1 = written. */
static unsigned plant_record(const char *firm_name,uint32_t firm,unsigned per,unsigned bytes,unsigned slot,const char *label)
{
    uint32_t d=store_group(firm,firm_name,per*bytes);unsigned k,r=slot*bytes;
    for(k=0;k<per*bytes;++k)store_buf[k]=d?FROST_FILE_AT(d)[k]:0;
    {unsigned z=0;for(k=0;k<16u;++k){if(!label[k])z=1;store_buf[r+k]=z?0:(uint8_t)label[k];}}
    for(k=16u;k<bytes-4u;++k)if(store_buf[r+k]==0 && !d)store_buf[r+k]=(uint8_t)(k*7u);
    if(firm==FROST_IR_FIRM){static const uint8_t level[4]={0,1,0,0x38};for(k=0;k<4u;++k)store_buf[r+16u+k]=level[k];}   /* 1/32767, a level a converter writes */
    {uint32_t c=store_crc_ram(store_buf+r,bytes-4u);for(k=0;k<4u;++k)store_buf[r+bytes-4u+k]=(uint8_t)(c>>(8u*k));}
    ++files_epoch;k=(unsigned)store_write_group(firm,firm_name,per*bytes);host_write_now();return k;
}
API unsigned ge_plant_ir(unsigned index,const char *label)
{char name[8]={'i','r','-',0,0,0,0,0};unsigned g=index/3u;name[3]=(char)('0'+g/10u);name[4]=(char)('0'+g%10u);
 return plant_record(name,FROST_IR_FIRM,3u,FROST_IR_RECORD_BYTES-0u,index%3u,label);}
#ifndef FROST_HOST_STORE
API void ge_plant_native(unsigned kind,unsigned slot,const char *label){unsigned k;for(k=0;k<16u && label[k];++k)host_store_names[kind][slot][k]=label[k];host_store_names[kind][slot][k]=0;}
#endif
API unsigned ge_ir_cab(unsigned slot){return ir_cabs[slot];}
#ifdef FROST_LINE_TEST
/* Line builds (tests/line_editor_host.c): a triangle wave into the real input path, peak of what
 * leaves the pedal (both sides, full scale 1.0). master=0: the chain's float output (wet plus
 * stereo side, before the master stage); master=1: the PCM after the master stage at unity. */
static float ge_wave_phase;
API float ge_play(unsigned blocks,float amp,float hz,unsigned master)
{
    int32_t x[64],l[64],r[64];uint32_t ol[64],or_[64];unsigned k;float pk=0.0f;
    while(blocks--){
        for(k=0;k<64u;++k){ge_wave_phase+=hz*(1.0f/44100.0f);if(ge_wave_phase>=1.0f)ge_wave_phase-=1.0f;
            x[k]=(int32_t)(amp*2147483520.0f*(ge_wave_phase<0.5f?4.0f*ge_wave_phase-1.0f:3.0f-4.0f*ge_wave_phase));}
        fw_process(x,l,r);
        if(master){
            fw_output_block(l,r,ol,or_,65536u);
            for(k=0;k<64u;++k){float a=(float)(int32_t)ol[k]*(1.0f/2147483648.0f),b=(float)(int32_t)or_[k]*(1.0f/2147483648.0f);
                a=a<0.0f?-a:a;b=b<0.0f?-b:b;if(a>pk)pk=a;if(b>pk)pk=b;}
        }else for(k=0;k<64u;++k){float a=frost_output_unpack(l[k]),b=frost_output_unpack(r[k]);a=a<0.0f?-a:a;b=b<0.0f?-b:b;
            if(!(a<=1e9f))a=1e9f;if(!(b<=1e9f))b=1e9f;if(a>pk)pk=a;if(b>pk)pk=b;}
    }
    return pk;
}
API unsigned ge_line_flags(void){return line_output.flags;}
API unsigned ge_line_gain(void){return line_output.gain;}
#endif
/* The tag the chain screen draws on a block (chain_view.h chain_slot_tag), from the editor's chain as render() shows it. */
API const char *ge_chain_tag(unsigned slot)
{
    FrostChainShow v;v.types=editor.types;v.enabled=editor.desired_enabled;v.order=editor.order;v.count=FROST_SLOT_COUNT;
    v.selected=selected;v.head=0;v.preset=0;v.dsp=0;v.only=0;return chain_slot_tag(&v,slot);
}
