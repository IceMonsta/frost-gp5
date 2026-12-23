#ifndef FROST_IR_LINK_H
#define FROST_IR_LINK_H
/* The controller's half of the audio link (docs/Build%20Firmware.md,
 * firmware/protocol/ir_link_wire.h). The SPI slave + DMA driver is a port of
 * OpenGP5 0.5.5 platform/nds32/hal/spis.c (MIT, THIRD_PARTY_NOTICES.md); the
 * exchange handler follows its audio_link.c, with two Frost changes:
 *  - it re-arms with the buffer it is about to fill and writes the TAG word
 *    last, so a late fill is refused by the DSP instead of shifting the frame;
 *  - the work (the NAM and the cabinet, nam_audio.h) runs here. irl_start() orders the interrupts (0 = highest): tick and USB
 *    0, DSP UART link 1 (short: it drains a FIFO that overruns at 460800 baud
 *    if it waits behind this work), this handler FROST_IRL_PRIORITY (2), and
 *    Bluetooth 3. Issue #11: with this handler at 3 below Bluetooth (2), a BLE
 *    event could hold it for most of a block (worst 341k cycles measured); the
 *    next exchange then came before the re-arm, the slave captured mid-frame
 *    and stayed shifted until the DSP's resync (~140 ms of silent cab, 5-7
 *    times a second). Bluetooth now waits at most this work (~0.26 ms); its
 *    driver already compensates (gp5_link_t_in/out, media_io.c).
 * A host build (FROST_IRL_HOST) replaces the registers with a simulated slave. */
#include <stdint.h>
#include "firmware/protocol/ir_link_wire.h"
#include <stddef.h>
#define FROST_IRL_WORDS 264u
#define FROST_IRL_BYTES (4u+FROST_IRL_WORDS*4u+FROST_IRL_PAD)
#define FROST_IRL_W_TAG 65u
#define IRL_BUFW (((FROST_IRL_BYTES+31u)/32u)*8u+8u)   /* whole cache lines + search slack */
#ifndef FROST_IRL_PRIORITY
#define FROST_IRL_PRIORITY 3u   /* 0 = highest .. 3 = lowest; see the order in irl_start() */
#endif
typedef struct {
    volatile uint32_t loud;
    volatile uint32_t blocks,refused,lost,cycles,worst,remote,streams,failed,started,dsp;
    volatile uint32_t notdone,waiting_max,disables;   /* 31y11 diagnostics (7E 13) */   /* dsp: DSP link cycles (window max) */
    unsigned cur,waiting;
} FrostIrLink;
static FrostIrLink irl;
static int32_t irl_rx[2][IRL_BUFW] __attribute__((aligned(32)));
static int32_t irl_tx[2][IRL_BUFW] __attribute__((aligned(32)));
static int32_t irl_in[FROST_IRL_WORDS];

#ifdef FROST_IRL_HOST
/* Host model: the test drives irl_exchange_done() itself. */
static unsigned irl_host_armed;
#ifdef FROST_USB_AUDIO
static unsigned irl_host_dma_error;
static int irl_spis_error(void){return irl_host_dma_error!=0;}
static void irl_spis_clear_errors(void){irl_host_dma_error=0;}
#endif
static void irl_spis_init(void){irl_host_armed=0;
#ifdef FROST_USB_AUDIO
irl_spis_clear_errors();
#endif
}
static void irl_spis_start(const void *tx,void *rx,uint32_t n){(void)tx;(void)rx;(void)n;irl_host_armed=1;
#ifdef TS_ARM
TS_ARM(tx,n);
#endif
}
static int irl_spis_done(void){return 1;}
static void irl_spis_release(void){irl_host_armed=0;}
#define IRL_LINES_INVAL(p) ((void)(p))
#define IRL_LINES_WB(p,n) ((void)(p),(void)(n))
#define IRL_CYCLES() 0u
#else
#include <nds32_intrinsic.h>
#include "start/irq.h"
#define IRL_SPIS      0x40004000u
#define IRL_SPIS_CTRL (IRL_SPIS+0x00u)
#define IRL_SPIS_CLR  (IRL_SPIS+0x08u)
#define IRL_SPIS_TXD  (IRL_SPIS+0x0Cu)
#define IRL_SPIS_RXD  (IRL_SPIS+0x10u)
#define IRL_DMA       0x4000D000u
#define IRL_CH(n)     (IRL_DMA+0x20u*(n))
#define IRL_DMA_EN    (IRL_DMA+0x100u)
#define IRL_CH_RX     4u
#define IRL_CH_TX     5u
#define IRL_PIN_MUX   0x400100F0u
#define IRL_W(a)      (*(volatile uint32_t *)(a))
#define IRL_IRQ       13u                                   /* DMA channel 4 (receive) done */
static uint32_t irl_mux_before;static int irl_mux_saved;
#ifdef FROST_USB_AUDIO
/* OpenGP5 1.0 spis.c: done+error (status 5) stops receive DMA. Clear all
 * three W1C flags, including error, rather than repeatedly rearming it. */
static int irl_spis_error(void)
{return ((IRL_W(IRL_CH(IRL_CH_RX)+0x1Cu)|IRL_W(IRL_CH(IRL_CH_TX)+0x1Cu))&4u)!=0;}
static void irl_spis_clear_errors(void)
{IRL_W(IRL_CH(IRL_CH_RX)+0x1Cu)=0x700u;IRL_W(IRL_CH(IRL_CH_TX)+0x1Cu)=0x700u;}
#endif
static void irl_spis_init(void)
{
    IRL_W(IRL_SPIS_CTRL)&=~0x60u;  /* stop the receiver before changing its DMA */
    IRL_W(IRL_DMA_EN)&=~((1u<<IRL_CH_RX)|(1u<<IRL_CH_TX));
    if(!irl_mux_saved){irl_mux_before=IRL_W(IRL_PIN_MUX);irl_mux_saved=1;}
    IRL_W(IRL_PIN_MUX)=(IRL_W(IRL_PIN_MUX)&0x0000FFFFu)|0x18120000u;
    IRL_W(IRL_SPIS_CTRL)=(IRL_W(IRL_SPIS_CTRL)&~0x7u)|0xC8u;
    IRL_W(IRL_CH(IRL_CH_RX)+0x00u)=0x00444000u;
    IRL_W(IRL_CH(IRL_CH_RX)+0x04u)=0;IRL_W(IRL_CH(IRL_CH_RX)+0x08u)=0;IRL_W(IRL_CH(IRL_CH_RX)+0x0Cu)=0;
    IRL_W(IRL_CH(IRL_CH_RX)+0x10u)=0x00010000u;
    IRL_W(IRL_CH(IRL_CH_RX)+0x14u)=IRL_SPIS_RXD;
    IRL_W(IRL_CH(IRL_CH_RX)+0x18u)=0;
    IRL_W(IRL_CH(IRL_CH_RX)+0x1Cu)=0x100u;
    IRL_W(IRL_CH(IRL_CH_TX)+0x00u)=0x00401021u;
    IRL_W(IRL_CH(IRL_CH_TX)+0x04u)=0;IRL_W(IRL_CH(IRL_CH_TX)+0x08u)=0;IRL_W(IRL_CH(IRL_CH_TX)+0x0Cu)=0;
    IRL_W(IRL_CH(IRL_CH_TX)+0x10u)=0x00010000u;
    IRL_W(IRL_CH(IRL_CH_TX)+0x14u)=0;
    IRL_W(IRL_CH(IRL_CH_TX)+0x18u)=IRL_SPIS_TXD;
    IRL_W(IRL_CH(IRL_CH_TX)+0x1Cu)=0x100u;
    IRL_W(IRL_SPIS_CLR)|=0xFu;
#ifdef FROST_USB_AUDIO
    irl_spis_clear_errors();
#endif
    IRL_W(IRL_DMA_EN)|=(1u<<IRL_CH_RX)|(1u<<IRL_CH_TX);
}
/* A channel only (re)starts when its enable bit goes 0 -> 1 (OpenGP5). */
static void irl_spis_start(const void *tx,void *rx,uint32_t n)
{
    IRL_W(IRL_SPIS_CLR)|=0x2u;IRL_W(IRL_SPIS_CLR)|=0x4u;
    IRL_W(IRL_DMA_EN)&=~(1u<<IRL_CH_TX);
    IRL_W(IRL_CH(IRL_CH_TX)+0x14u)=(uint32_t)tx;IRL_W(IRL_CH(IRL_CH_TX)+0x04u)=n;
    IRL_W(IRL_DMA_EN)&=~(1u<<IRL_CH_RX);
    IRL_W(IRL_CH(IRL_CH_RX)+0x18u)=(uint32_t)rx;IRL_W(IRL_CH(IRL_CH_RX)+0x04u)=n;
    IRL_W(IRL_DMA_EN)|=1u<<IRL_CH_TX;
    IRL_W(IRL_DMA_EN)|=1u<<IRL_CH_RX;
    IRL_W(IRL_SPIS_CTRL)|=0x40u;
    IRL_W(IRL_SPIS_CTRL)|=0x20u;
}
static int irl_spis_done(void)
{
    if(!(IRL_W(IRL_CH(IRL_CH_RX)+0x1Cu)&1u) || !(IRL_W(IRL_CH(IRL_CH_TX)+0x1Cu)&1u))return 0;
    IRL_W(IRL_SPIS_CTRL)&=~0x60u;
    IRL_W(IRL_SPIS_CLR)|=0x9u;
    IRL_W(IRL_CH(IRL_CH_RX)+0x1Cu)|=0x100u;
    IRL_W(IRL_CH(IRL_CH_TX)+0x1Cu)|=0x100u;
    return 1;
}
static void irl_spis_release(void)
{
    IRL_W(IRL_SPIS_CTRL)&=~0x60u;
    IRL_W(IRL_DMA_EN)&=~((1u<<IRL_CH_RX)|(1u<<IRL_CH_TX));
    if(irl_mux_saved)IRL_W(IRL_PIN_MUX)=irl_mux_before;
}
/* RAM is cached on this core and the DMA does not see the cache. */
#define IRL_LINES(p,n,op) do{uint32_t a_;for(a_=(uint32_t)(p);a_<(uint32_t)(p)+(n);a_+=32u)__nds32__cctlva_wbinval_one_lvl(op,(void *)a_);__nds32__dsb();}while(0)
#define IRL_LINES_INVAL(p) IRL_LINES(p,FROST_IRL_BYTES,NDS32_CCTL_L1D_VA_INVAL)
#define IRL_LINES_WB(p,n) IRL_LINES(p,n,NDS32_CCTL_L1D_VA_WB)
#define IRL_CYCLES() __nds32__mfsr(NDS32_SR_PFMC0)
#endif

/* The words after the DSP's sync word (copied to irl_in), or 0. */
static const int32_t *irl_find(const int32_t *raw)
{
    const uint8_t *r=(const uint8_t *)raw;uint8_t *d=(uint8_t *)irl_in;unsigned o,i;
    for(o=0;o<=FROST_IRL_PAD;++o)
        if(r[o]==(uint8_t)FROST_IRL_SYNC_D && r[o+1]==(uint8_t)(FROST_IRL_SYNC_D>>8) &&
           r[o+2]==(uint8_t)(FROST_IRL_SYNC_D>>16) && r[o+3]==(uint8_t)(FROST_IRL_SYNC_D>>24))break;
    if(o>FROST_IRL_PAD)return 0;
    if(!(o&3u))return raw+o/4u+1u;
    for(i=0;i<FROST_IRL_WORDS*4u;++i)d[i]=r[o+4u+i];
    return irl_in;
}
/* rx: the frame just received; tx: the frame for the next exchange (already
 * armed: everything but the tag may go out stale, the tag goes last). */
#ifdef FROST_USB_AUDIO
#include "usb_audio.h"
extern volatile uint8_t dsp_ctl_direct_off;
extern volatile uint32_t gp5_link_t_in,gp5_link_t_out;
volatile uint32_t gp5_link_blocks;
#endif
#include "nam_audio.h"
/* The exchange is complete: re-arm at once with the other pair, then fill it. */
void gp5_link_irq(void);
void gp5_link_irq(void)
{
    unsigned k=irl.cur,n=k^1u;
#ifdef FROST_USB_AUDIO
    gp5_link_t_in=IRL_CYCLES();
#endif
    if(!irl_spis_done()){
        /* Receive done before send: comes again. Bounded: a storm would starve
         * the main loop (and its re-arm). 31y10 used 100000 and never reset the
         * count, so after one failure every later re-arm died at once. */
        ++irl.notdone;
        if(++irl.waiting>irl.waiting_max)irl.waiting_max=irl.waiting;
        if(irl.waiting>2000u){
#ifndef FROST_IRL_HOST
            gp5_irq_disable(IRL_IRQ);
#endif
            irl.failed=1;++irl.disables;
        }
        return;
    }
    irl.waiting=0;irl.cur=n;
    /* The NAM takes most of a block and an exchange most of the rest, so the reply goes into the pair just freed and
     * out one exchange later; writing it into the armed one was too late from the first block with sound (2026-12-22). */
    irl_spis_start(irl_tx[n],irl_rx[n],FROST_IRL_BYTES);
    IRL_LINES_INVAL(irl_rx[k]);
    irl_tx[k][0]=(int32_t)FROST_IRL_SYNC_N;
    irl_work(irl_rx[k],irl_tx[k]);
#ifdef FROST_USB_AUDIO
    gp5_link_t_out=IRL_CYCLES();
    ++gp5_link_blocks;                      /* the flash driver works between two of these */
#endif
}
static void irl_start(void)
{
    unsigned i;
    for(i=0;i<IRL_BUFW;++i){irl_rx[0][i]=irl_rx[1][i]=0;irl_tx[0][i]=irl_tx[1][i]=0;}
    irl_tx[0][0]=irl_tx[1][0]=(int32_t)FROST_IRL_SYNC_N;irl_tx[0][1+FROST_IRL_W_TAG]=irl_tx[1][1+FROST_IRL_W_TAG]=-1;
    irl.blocks=irl.refused=irl.lost=irl.cycles=irl.worst=irl.remote=irl.streams=irl.failed=0;irl.cur=0;irl.waiting=0;
#ifndef FROST_IRL_HOST
    __nds32__mtsr(1u,NDS32_SR_PFM_CTL);__nds32__isb();      /* performance counter 0 counts cycles */
    IRL_LINES(irl_rx[0],sizeof irl_rx,NDS32_CCTL_L1D_VA_WBINVAL);IRL_LINES_WB(irl_tx[0],sizeof irl_tx);
#endif
    irl_spis_init();
    irl.started=1;
#ifndef FROST_IRL_HOST
    /* After the platform's own set-up (gp5_bt_start, dsp_link_init run before fw_init). */
    gp5_irq_priority(GP5_IRQ_UART0,1u);
#ifdef FROST_USB_AUDIO
    gp5_irq_priority(18,2u);gp5_irq_priority(19,2u);   /* Bluetooth (bt/ble.c sets 2) */
#endif
    gp5_irq_priority(IRL_IRQ,FROST_IRL_PRIORITY);
#endif
    irl_spis_start(irl_tx[0],irl_rx[0],FROST_IRL_BYTES);
#ifndef FROST_IRL_HOST
    gp5_irq_enable(IRL_IRQ);
#endif
}
/* Before the factory-loader hand-over: no more interrupts, slave released. */
void frost_irl_stop(void);
void frost_irl_stop(void)
{
#ifndef FROST_IRL_HOST
    gp5_irq_disable(IRL_IRQ);
#endif
    irl_spis_release();irl.started=0;
}
int frost_irl_running(void);
int frost_irl_running(void){return (int)irl.started;}
/* Acknowledged main-loop hand-off. Never called from the audio IRQ. A failed
 * pause must not permit a flash write while the master is still clocking. */
#ifdef FROST_IRL_HOST
static unsigned irl_host_pause_fail,irl_host_resume_fail,irl_host_controls,irl_host_pause_misses;   /* misses: transient (32q) */
static int irl_master_control(unsigned op)
{
    ++irl_host_controls;
    if(op==FROST_IRL_FLASH_PAUSE && irl_host_pause_misses){--irl_host_pause_misses;return 0;}
    if((op==FROST_IRL_FLASH_PAUSE && irl_host_pause_fail) ||
       (op==FROST_IRL_FLASH_RESUME && irl_host_resume_fail))return 0;
    frost_irl_flash_control(op);
    return FROST_IRL->quiet==(op==FROST_IRL_FLASH_PAUSE?2u:0u);
}
#else
unsigned dsp_link_raw(const uint8_t *,unsigned,uint8_t *,unsigned,unsigned,uint8_t *);
static int irl_master_control(unsigned op)
{
    uint8_t q[12]={0x4e,0x7f,12,0,1,0,0,0,0,0,0,0},r[76],status=0;unsigned n;
    q[8]=(uint8_t)op;
    n=dsp_link_raw(q,sizeof q,r,sizeof r,50,&status);
    return status==1 && n==sizeof r && r[0]==0x4e && r[1]==0x7f && r[2]==sizeof r && !r[3] &&
        r[4]==1 && !r[5] && !r[6] && !r[7] && r[8]==(op==FROST_IRL_FLASH_PAUSE?2u:0u) && !r[9] && !r[10] && !r[11];
}
#endif
/* Main loop, about every 10 ms: a link that went quiet for 20 ms (no DSP
 * exchanges, e.g. after a flash erase stalled this processor mid-exchange) is
 * re-armed from scratch so the next exchange starts aligned. */
static uint32_t irl_seen_blocks,irl_quiet_since,irl_local_pending,irl_local_rearms;
static void __attribute__((unused)) irl_poll(uint32_t now)
{
    if(!irl.started)return;
    /* Malformed completed frames are progress too. Do not re-arm mid-clock;
     * let the master's quiet interval provide a clean resync boundary. */
    if(irl.blocks+irl.refused!=irl_seen_blocks){irl_seen_blocks=irl.blocks+irl.refused;irl_quiet_since=now;irl_local_pending=0;return;}
    if((int32_t)(now-irl_quiet_since)>=20){
        /* 2026-12-01: quiet is normally the DSP's own resync pause (41 ms), so the wire stays idle
         * for a while yet: re-arm locally, without the two DSP commands (cold, ~40k cycles each on
         * the DSP; on a heavy chain they made the next block late and broke the link again). Only
         * if no frame follows that re-arm use the acknowledged pause/resume below. */
        if(!irl_local_pending
#ifdef FROST_USB_AUDIO
           && !irl_spis_error()
#endif
          ){
            irl_local_pending=1;++irl_local_rearms;irl_quiet_since=now;
#ifndef FROST_IRL_HOST
            gp5_irq_disable(IRL_IRQ);
#endif
            irl_spis_init();irl.cur=0;irl.waiting=0;irl.failed=0;irl_spis_start(irl_tx[0],irl_rx[0],FROST_IRL_BYTES);++irl.lost;
#ifndef FROST_IRL_HOST
            gp5_irq_enable(IRL_IRQ);
#endif
            return;
        }
        irl_local_pending=0;
#ifdef FROST_USB_AUDIO
        /* Clear a latched DMA error in place first. An unconditional re-arm
         * repeatedly hit the same error on the physical USB/BLE build. */
        if(irl_spis_error()){irl_spis_clear_errors();irl_quiet_since=now;return;}
#endif
        /* A local re-arm can land in the master's next frame. Establish an
         * acknowledged quiet wire instead of endlessly restarting mid-frame. */
        irl_quiet_since=now;
        if(!irl_master_control(FROST_IRL_FLASH_PAUSE))return;
#ifndef FROST_IRL_HOST
        gp5_irq_disable(IRL_IRQ);
#endif
        irl_spis_init();irl.cur=0;irl.waiting=0;irl.failed=0;irl_spis_start(irl_tx[0],irl_rx[0],FROST_IRL_BYTES);++irl.lost;irl_quiet_since=now;
#ifndef FROST_IRL_HOST
        gp5_irq_enable(IRL_IRQ);
#endif
        (void)irl_master_control(FROST_IRL_FLASH_RESUME);
    }
}
/* 7E 13: read-only link status for the computer (tools/probe_ir_link.py). */
static unsigned __attribute__((unused)) irl_host_status(uint8_t *pl,unsigned max)
{
    uint32_t v[17];unsigned i,b;
    if(max<2u+4u*17u)return 0;
    v[0]=irl.started;v[1]=irl.blocks;v[2]=irl.refused;v[3]=irl.lost;v[4]=irl.failed;v[5]=irl.waiting;v[6]=irl.waiting_max;
    v[7]=irl.notdone;v[8]=(irl.disables&0xffu)|((irl_local_rearms&0xffu)<<8);   /* local re-arms: 2026-12-01 */v[9]=irl.cur;v[10]=irl.cycles;v[11]=irl.worst;v[12]=irl.remote;v[13]=irl.dsp;
#ifdef FROST_IRL_HOST
    v[14]=v[15]=v[16]=0;
#else
    v[14]=IRL_W(IRL_CH(IRL_CH_RX)+0x1Cu);v[15]=IRL_W(IRL_CH(IRL_CH_TX)+0x1Cu);v[16]=IRL_W(IRL_SPIS_CTRL)|(IRL_W(IRL_DMA_EN)<<16);
#endif
    pl[0]=0x7e;pl[1]=0x13;
    for(i=0;i<17;++i)for(b=0;b<4;++b)pl[2+4*i+b]=(uint8_t)(v[i]>>(8*b));
    return 2u+4u*17u;
}
/* 1 while the DSP runs its IR blocks here and has sent a frame lately. */
static int __attribute__((unused)) irl_active(void){return irl.started && irl.remote && irl.blocks>0u;}
#endif
