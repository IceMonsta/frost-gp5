/* Experimental 48 kHz native NAM build: the DSP's half of the native NAM link.
 * The whole model runs on the controller: this side sends the block's input and plays the reply.
 * One exchange per block, started at the block's beginning with the frame the previous block prepared, so effects in
 * front of the NAM do not delay it. The reply is copied out before the next exchange may replace it.
 * RX, one TX buffer and the state use the old cab link's platform area; the other TX buffer is NAM memory. */
#include "firmware/protocol/ir_link_wire.h"
#define FROST_NAM_RAM __attribute__((section(".frost_large_workspaces.nam"),aligned(4)))
#define FROST_IRL_BOOT_BLOCKS 256u
#define FROST_IRL_RESYNC_BAD 8u
#define FROST_IRL_RESYNC_PAUSE 28u
#ifndef FROST_IRL_CLOCK
#define FROST_IRL_CLOCK() 0u
#endif
#include "firmware/native_link/pack20.h"
#define FROST_NAM_WORDS 264u           /* 6 + 40 packed, 32 mono recording words at 206; reply: sound, playback at 200 */
#define FROST_NAM_RECORD 206u
#define FROST_NAM_PLAY 200u
#define FROST_NAM_BYTES (4u+FROST_NAM_WORDS*4u+FROST_IRL_PAD)
#define FROST_NAM_BUFFER 1128u
#define FROST_NAM_SEND 0x334E5246u
#define FROST_NAM_CAB 0x374E5246u      /* no NAM in the chain: only the input, for the cabinet */
#define FROST_NAM_DRY 0x394E5246u      /* the NAM is off: its input, for the model's history and an IR block's cabinet */
#define FROST_NAM_RETURN 0x344E5246u
#define FROST_NAM_IDLE 0x384E5246u     /* a valid reply without sound: nothing to play, loading or warming up */
#define FROST_NAM_LAG 4u
typedef struct {
    float *hold;float usb_direct_gain;uint32_t usb_direct_off;
    float gain;uint32_t block,frame_ok,started,quiet,ready,rxoff,tx,filled,magic,crc,mode;
    uint32_t good_run,bad_run,t_begin,cyc_run,cyc_max,cyc_prev,cyc_blocks,sync_seen,magic_ok,last_lag,last_tag;
    uint32_t pause,bad_seq,resyncs,frames_ok,frames_bad,busy,ctl_cycles,switches,kick_min,kick_skips,kick_near,version[2];
    uint32_t loads,refused,sound,cab,nam;
} FrostIrlState;
#define FROST_MEDIA_RECORD ((uint32_t *)0x1001FE00u)
#define FROST_MEDIA_PLAY ((uint32_t *)0x1001FF00u)
#define FROST_NAM_RX 0x1001E800u
#define FROST_NAM_TX0 (FROST_NAM_RX+FROST_NAM_BUFFER)
#define FROST_IRL ((FrostIrlState *)(FROST_NAM_TX0+FROST_NAM_BUFFER))
#define FROST_IRL_SPI1 0x4000C000u
#define FROST_IRL_DMA0 0x40020000u
#define FROST_IRL_BUSY() (REG(FROST_IRL_DMA0+0x20u)&0x2u)
#define FROST_IRL_FINISH() (REG(FROST_IRL_SPI1+0x04u)|=0x1000u)
typedef char frost_nam_state_fits[(FROST_NAM_TX0+FROST_NAM_BUFFER+sizeof(FrostIrlState)<=0x1001F400u)?1:-1];
typedef char frost_nam_frame_fits[(FROST_NAM_BYTES<=FROST_NAM_BUFFER)?1:-1];
static uint32_t frost_nam_tx1[FROST_NAM_BUFFER/4u] FROST_NAM_RAM;
static inline __attribute__((always_inline)) uint32_t *frost_nam_tx(unsigned i){return i?frost_nam_tx1:(uint32_t *)FROST_NAM_TX0;}
/* Where this side's two layers were. Free; reserved so that the second overlay pool keeps its address. */
__attribute__((used)) static uint32_t frost_nam_free[1591] FROST_NAM_RAM;
/* 0x1001FC00: the platform's free 512 bytes. The returned sound. */
#define FROST_NAM_HOLD ((float *)0x1001FC00u)

void frost_nam_spi_init(void);
void frost_nam_spi_init(void)
{
    uint32_t a;
    for(a=FROST_NAM_RX;a<FROST_NAM_TX0+FROST_NAM_BUFFER;a+=4u)REG(a)=0;
    for(a=0;a<FROST_NAM_BUFFER/4u;++a)frost_nam_tx1[a]=0;
    frost_nam_tx(0)[0]=frost_nam_tx(1)[0]=FROST_IRL_SYNC_D;
    REG(FROST_IRL_DMA0+0x108u)=FROST_IRL_SPI1;REG(FROST_IRL_DMA0+0x10Cu)=FROST_NAM_RX;
    REG(FROST_IRL_DMA0+0x100u)=0x800200C0u;REG(FROST_IRL_DMA0+0x104u)=0x14D7u;REG(FROST_IRL_DMA0+0x228u)=0x23u;
    REG(FROST_IRL_DMA0+0x128u)=FROST_NAM_TX0;REG(FROST_IRL_DMA0+0x12Cu)=FROST_IRL_SPI1;
    REG(FROST_IRL_DMA0+0x120u)=0x80020090u;REG(FROST_IRL_DMA0+0x124u)=0x324Fu;REG(FROST_IRL_DMA0+0x224u)=0x22u;
    REG(FROST_IRL_DMA0+0x28u)=0xFFu;REG(FROST_IRL_DMA0+0x24u)=1u;
    REG(FROST_IRL_SPI1+0x04u)=0x000CC110u;REG(FROST_IRL_SPI1+0x10u)=0x000003EAu;
    REG(FROST_IRL_SPI1+0x08u)=FROST_NAM_BYTES;REG(FROST_IRL_SPI1+0x04u)=0x000CC110u;
}
void frost_nam_spi_quiet(void);
void frost_nam_spi_quiet(void)
{
    REG(FROST_IRL_DMA0+0x100u)&=~1u;REG(FROST_IRL_DMA0+0x120u)&=~1u;
    REG(FROST_IRL_DMA0+0x28u)=0xFFu;REG(FROST_IRL_SPI1+0x04u)=0x00021000u;
}
static inline __attribute__((always_inline)) void frost_nam_kick(const uint32_t *tx)
{
    __asm__ volatile("dmb" ::: "memory");
    REG(FROST_IRL_SPI1+0x04u)&=~0x1000u;REG(FROST_IRL_SPI1+0x08u)=FROST_NAM_BYTES;
    REG(FROST_IRL_DMA0+0x114u)=FROST_NAM_BYTES;REG(FROST_IRL_DMA0+0x108u)=FROST_IRL_SPI1;REG(FROST_IRL_DMA0+0x10Cu)=FROST_NAM_RX;
    REG(FROST_IRL_DMA0+0x100u)=0x800200C1u;REG(FROST_IRL_DMA0+0x134u)=FROST_NAM_BYTES;
    REG(FROST_IRL_DMA0+0x128u)=(uint32_t)(uintptr_t)tx;REG(FROST_IRL_DMA0+0x12Cu)=FROST_IRL_SPI1;
    REG(FROST_IRL_DMA0+0x120u)=0x80020091u;REG(FROST_IRL_DMA0+0x28u)=0xFFu;
}
static inline __attribute__((always_inline)) uint32_t frost_nam_ld(const uint8_t *p)
{typedef uint32_t __attribute__((aligned(1),may_alias)) U;return *(const U *)(const void *)p;}

/* The previous exchange's reply: sync, header, tag; then the sound and playback leave the receive buffer. */
void frost_nam_check(void);
FROST_AUDIO_RAM void frost_nam_check(void)
{
    FrostIrlState *s=FROST_IRL;const uint8_t *r=(const uint8_t *)FROST_NAM_RX;unsigned o;
    s->frame_ok=s->sound=0;s->magic=0;
    if(!s->started)return;
    FROST_IRL_FINISH();
    if(FROST_IRL_BUSY()){++s->busy;return;}
    __asm__ volatile("" ::: "memory");
    for(o=0;o<=FROST_IRL_PAD;++o)if(frost_nam_ld(r+o)==FROST_IRL_SYNC_N)break;
    if(o>FROST_IRL_PAD)return;
    ++s->sync_seen;s->last_lag=o;r+=o+4u;s->rxoff=o+4u;s->magic=frost_nam_ld(r);
    if(s->magic!=FROST_NAM_RETURN && s->magic!=FROST_NAM_IDLE){s->magic=0;return;}
    ++s->magic_ok;s->last_tag=frost_nam_ld(r+4u*65u);
    if(s->last_tag!=s->block-FROST_NAM_LAG)return;
    s->frame_ok=1;s->sound=s->magic==FROST_NAM_RETURN;s->ctl_cycles=frost_nam_ld(r+4u*68u);s->usb_direct_off=frost_nam_ld(r+4u*67u)==1u;s->cab=frost_nam_ld(r+4u*66u)!=1u;
    if(s->sound)for(o=0;o<64u;++o)s->hold[o]=(float)(int32_t)frost_nam_ld(r+4u+4u*o)*0x1p-31f;
    for(o=0;o<64u;++o)FROST_MEDIA_PLAY[o]=frost_nam_ld(r+4u*(FROST_NAM_PLAY+o));
}
static inline __attribute__((always_inline)) void frost_nam_in(const float *x,int32_t *q)
{unsigned i;for(i=0;i<64u;++i){float v=x[i]*2147483648.0f;q[i]=v>=2147483520.0f?2147483647:v<=-2147483648.0f?(int32_t)0x80000000:(int32_t)v;}}
static inline __attribute__((always_inline)) void frost_nam_out(FrostIrlState *s,float *y,unsigned on)
{   /* fades in and out over four blocks */
    unsigned i;float g=s->gain,d=on?1.0f/256.0f:-1.0f/256.0f;
    if(on && g==1.0f){for(i=0;i<64u;++i)y[i]=s->hold[i];return;}
    for(i=0;i<64u;++i){g+=d;if(g>1.0f)g=1.0f;if(g<0.0f)g=0.0f;y[i]=s->hold[i]*g;}
    s->gain=g;
}
/* The block's input into the frame of the next exchange, once a block. */
static inline __attribute__((always_inline)) void frost_nam_send(FrostIrlState *s,const float *x,uint32_t magic)
{
    int32_t q[64],*t=(int32_t *)(void *)(frost_nam_tx(s->tx)+1);unsigned sh;
    if(s->filled)return;
    frost_nam_in(x,q);sh=frost_native_shift20(q,1);frost_native_pack20(q,1,sh,t+6);t[5]=(int32_t)sh;t[0]=(int32_t)magic;s->filled=1;
}
/* The NAM block: the model and the cabinet run on the controller. y: the sound of four blocks ago. Returns 0 while the
 * NAM has no cab of its own (word 66 of the reply is 1). */
unsigned frost_nam_stream(const float *x,float *y,unsigned on);
FROST_AUDIO_RAM FROST_NOINLINE unsigned frost_nam_stream(const float *x,float *y,unsigned on)
{FrostIrlState *s=FROST_IRL;frost_nam_send(s,x,on?FROST_NAM_SEND:FROST_NAM_DRY);frost_nam_out(s,y,s->sound);s->nam=s->block;return s->cab;}
/* The IR block. After a NAM: the cabinet is in the NAM's sound already (effects/nam/nam.h). Alone: the controller only
 * convolves. */
const float *frost_irl_stream(FrostIR *ir,const float *x);
FROST_AUDIO_RAM const float *frost_irl_stream(FrostIR *ir,const float *x)
{FrostIrlState *s=FROST_IRL;(void)ir;if(s->nam==s->block)return frost_nam_pair.from?frost_nam_pair.from:x;frost_nam_send(s,x,FROST_NAM_CAB);frost_nam_out(s,s->hold,s->sound);return s->hold;}
extern unsigned (*frost_nam_fn)(const float *x,float *y,unsigned on);
void frost_irl_init(void);
void frost_irl_init(void)
{
    FrostIrlState *s=FROST_IRL;unsigned i;
    for(i=0;i<sizeof *s/4u;++i)((volatile uint32_t *)s)[i]=0;
    s->hold=FROST_NAM_HOLD;for(i=0;i<128u;++i)s->hold[i]=0.0f;
    for(i=0;i<64u;++i)FROST_MEDIA_RECORD[i]=FROST_MEDIA_PLAY[i]=0;
    s->usb_direct_gain=1.0f;s->ready=1u;s->kick_min=0xffffffffu;frost_nam_fn=frost_nam_stream;
    frost_nam_spi_init();
}
void frost_irl_block_begin(void);
FROST_AUDIO_RAM void frost_irl_block_begin(void)
{
    FrostIrlState *s=FROST_IRL;uint32_t *t=frost_nam_tx(s->tx);unsigned n;uint32_t t0=FROST_IRL_CLOCK();
    s->t_begin=t0;frost_ir_remote_cycles=0;++s->block;
    if(s->quiet || s->block<FROST_IRL_BOOT_BLOCKS)return;
    frost_nam_check();
    if(!s->pause && !FROST_IRL_BUSY()){
        if(!s->filled)t[1]=0x364E5246u;
        t[2]=s->block-1u;t[3]=0u;t[4]=frost_ir_remote&1u;t[5]=s->cyc_prev;
        for(n=0;n<32u;++n)t[1u+FROST_NAM_RECORD+n]=(FROST_MEDIA_RECORD[2u*n]&0xffffu)|FROST_MEDIA_RECORD[2u*n+1u]<<16;
        frost_nam_kick(t);s->started=1;s->tx^=1u;
    }
    s->filled=0;s->cyc_run=FROST_IRL_CLOCK()-t0;
}
void frost_irl_quiet(void);
void frost_irl_quiet(void){FROST_IRL->quiet=1;frost_nam_spi_quiet();}
void frost_irl_block_end(void);
FROST_AUDIO_RAM void frost_irl_block_end(void)
{
    FrostIrlState *s=FROST_IRL;uint32_t c=s->cyc_run+frost_ir_remote_cycles;
    if(s->quiet || s->block<FROST_IRL_BOOT_BLOCKS)return;
    if(c>s->cyc_max)s->cyc_max=c;
    if(++s->cyc_blocks>=750u){s->cyc_prev=s->cyc_max;s->cyc_max=0;s->cyc_blocks=0;}
    if(s->frame_ok){++s->frames_ok;++s->good_run;s->bad_run=0;s->bad_seq=0;}
    else{if(s->started)++s->frames_bad;++s->bad_run;s->good_run=0;
        if(s->started && !s->pause && !s->magic && ++s->bad_seq>=FROST_IRL_RESYNC_BAD){s->pause=FROST_IRL_RESYNC_PAUSE;s->bad_seq=0;++s->resyncs;frost_nam_spi_quiet();}}
    if(s->pause && !--s->pause){frost_nam_spi_init();s->started=s->frame_ok=0;s->bad_seq=0;}
}
void frost_irl_flash_control(uint32_t op);
void frost_irl_flash_control(uint32_t op)
{
    FrostIrlState *s=FROST_IRL;
    if(op==FROST_IRL_FLASH_PAUSE && !s->quiet){s->quiet=2;frost_nam_spi_quiet();}
    else if(op==FROST_IRL_FLASH_RESUME && s->quiet==2u){frost_nam_spi_init();s->started=s->frame_ok=s->bad_seq=s->pause=0;s->good_run=0;++s->resyncs;s->quiet=0;}
}
