#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FROST_IRL_HOST 1
#define FROST_USB_AUDIO 1
volatile uint8_t dsp_ctl_direct_off;volatile uint32_t gp5_link_t_in,gp5_link_t_out;
static uint8_t ts_ir[2][4096];         /* two IR files: a single tap, and a cabinet */
static uint32_t files_word(uint32_t a){uint32_t v;memcpy(&v,&ts_ir[0][0]+(a-0x1000),4);return v;}
static float ir_record_normal_scale(uint32_t a){(void)a;return 1.0f/32768.0f;}
static uint32_t ts_ms;uint32_t gp5_ms(void){return ts_ms;}
uint32_t ct_rec[64];static uint32_t ct_play;
void usb_audio_link_block(const int32_t *in,int32_t *out,uint32_t t){unsigned i;(void)t;memcpy(ct_rec,in,256);for(i=0;i<64;++i)out[200+i]=(int32_t)(ct_play+i);++ct_play;}
struct {int quiet;} ts_irl;
#define FROST_IRL (&ts_irl)
int ds_control(unsigned);              /* the DSP's side of the pause and resume command: its new state */
#define frost_irl_flash_control(x) (ts_irl.quiet=ds_control(x))
static int32_t ts_wire[2][300];static unsigned ts_at;
static void ts_arm(const void *tx,unsigned n){ts_at^=1u;memcpy(ts_wire[ts_at],tx,n);}   /* the handler works for most of a block: only what is there when the exchange is armed goes out */
#define TS_ARM ts_arm
#include "firmware/controller/ir_link.h"
void ct_files(const char *cap,const char *cab){FILE *h=fopen(cap,"rb");ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);static float c[516];h=fopen(cab,"rb");unsigned n=(unsigned)fread(c,4,516,h);fclose(h);if(n!=516)abort();
 int16_t *t=(int16_t *)(void *)(ts_ir[0]+20);t[40]=32767;t=(int16_t *)(void *)(ts_ir[1]+20);for(n=0;n<512;++n)t[n]=(int16_t)(c[4+n]*32767.0f);}          /* one tap at 40: 48 kHz place 43.54 */
void ct_init(void){nam_start();irl.cur=0;irl.waiting=0;irl_tx[0][0]=irl_tx[1][0]=(int32_t)FROST_IRL_SYNC_N;ts_arm(irl_tx[0],1060);}
/* one exchange: the frame armed goes out, shifted; then the handler */
void ct_exchange(const void *from_dsp,void *to_dsp,unsigned lag,unsigned lose)
{unsigned k=irl.cur;memset(to_dsp,0,1128);memcpy((uint8_t *)to_dsp+lag,ts_wire[ts_at],4+264*4);
 memset(irl_rx[k],0,sizeof irl_rx[k]);if(!lose)memcpy((uint8_t *)irl_rx[k]+lag,from_dsp,4+264*4);gp5_link_irq();}
void ct_service(unsigned model,unsigned cab,unsigned ir){nam_service(model,cab,ir?0x1000u*ir:0u,ir?0x9999u*ir:0u);}
/* the main loop's watch over a quiet wire */
void ct_watch(void){irl.started=1;irl_seen_blocks=irl.blocks+irl.refused;irl_quiet_since=ts_ms;irl_local_pending=0;irl_host_controls=0;irl_host_pause_fail=0;irl.lost=0;}
void ct_poll(unsigned ms){while(ms--){++ts_ms;irl_poll(ts_ms);}}
unsigned ct_watched(unsigned i){return i==0?irl.lost:i==1?irl_host_controls:irl_host_dma_error;}
void ct_fail(unsigned pause,unsigned dma){irl_host_pause_fail=pause;irl_host_dma_error=dma;}
void ct_ir_block(unsigned there,unsigned on){nam_ir_block=there;nam_ir_on=on;}
unsigned ct_stage(void){return nam_stage;}unsigned ct_warm(void){return nam_warm;}uint32_t ct_refused(void){return nam_refused;}
const float *ct_taps(void){return nam_taps;}
