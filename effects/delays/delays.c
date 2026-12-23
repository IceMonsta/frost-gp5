#include "delays.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
FROST_RING_VIEW_FN(dd3,FROST_DD3)   /* the tail delay's ring view (delay.h) */
#if FROST_RING_PARTS   /* the pedal: from here to the small module, this is module dm2_ring (see below) */
#define DM2_OVL FROST_OVL(dm2_ring)
#define frost_dm2_block frost_dm2_ring_block
#define frost_dm2_sample frost_dm2_ring_sample
#define frost_ring_view_dm2 frost_ring_view_dm2_ring
#else
#define DM2_OVL FROST_OVL(dm2)
#endif
#if FROST_RING_PARTS
FROST_RING_VIEW_FN(dm2_ring,FROST_DM2)   /* the tail delay's ring view (delay.h) */
#else
FROST_RING_VIEW_FN(dm2,FROST_DM2)   /* the tail delay's ring view (delay.h) */
#endif
void frost_dd3_reset(FrostDD3 *s)
{
    s->distance=s->hold_length=s->hold_position=0.0f;s->lp[0]=s->lp[1]=0.0f;s->holding=0;
    if(s->ring){s->ring->position=s->ring->valid=0;s->ring->distance=0.0f;frost_dr_reset(&s->ring->rate);}
}
FROST_HOT FROST_NOINLINE static float dd3_tap(const FrostDelay *m,float distance)
{
    unsigned d=(unsigned)distance,i,j;float f=distance-(float)d,a;
    if(d+1u>m->valid || d+1u>=FROST_DELAY_PCM)return 0.0f;
    i=m->position>=d?m->position-d:m->position+FROST_DELAY_PCM-d;j=i?i-1u:FROST_DELAY_PCM-1u;
    a=frost_unpcm16(m->line.pcm[i]);return a+f*(frost_unpcm16(m->line.pcm[j])-a);
}
#ifdef FROST_OVERLAYS
/* 2026-12-20: layout placeholders. The per-sample entry is now a one-sample block (the ring view of a tail delay
 * lives in the block), so nothing calls this LARGE copy; its bytes stay so that no later LARGE function moves. */
FROST_LARGE_ONLY float frost_ovl_dd3_tap(const FrostDelay *m,float d);
FROST_LARGE_ONLY float frost_ovl_dd3_tap(const FrostDelay *m,float d){return dd3_tap(m,d);}
__attribute__((used)) static float (*volatile frost_far_dd3_tap)(const FrostDelay *,float)=frost_ovl_dd3_tap;
#else
__attribute__((used)) static float (*volatile frost_far_dd3_tap)(const FrostDelay *,float)=dd3_tap;   /* host: keeps dd3_tap referenced */
#endif
/* DD-3-style digital delay: 13..800 ms (manual: 12.5..800 ms, S/M/L ranges
 * folded into one ms control), F.BACK up to 0.97, ~7 kHz delay-path
 * bandwidth, direct sound always at unity with E.LEVEL echo level.
 * HOLD freezes the recording and loops the last TIME window (the manual's
 * HOLD mode, 200..800 ms there; any TIME here) with a 3 ms seam fade; the
 * live signal still passes. Releasing HOLD resumes normal delay. The FOOT
 * parameter selects whether the controller footswitch toggles bypass or acts
 * as a momentary HOLD for this block (documented controller mode).
 * Nine slots (2026-12-01): the echo path (ring, glide, HOLD, 7 kHz low-passes) runs
 * at 24,000 Hz (frost_dr_*, delay.h); the dry signal and the mix stay at 48,000 Hz.
 * Distances are in half-rate samples; echoes come 0.09 ms late (resampling), repeats stay exact. */
#define DD3_SEAM_H 70.0f   /* 3 ms at the half rate */
/* Time changes glide exponentially (~0.2 s to settle, at least 0.25 sample per sample), giving the
 * pitch-bend of a moving delay clock without the multi-second crawl of a fixed slew on large jumps.
 * First call snaps. Half-rate samples (DD-3 and DM-2). */
static inline __attribute__((always_inline)) float dd3_glide_h(float distance,float desired)
{
    float d=desired-distance,step=d*0.00179457607f;   /* the same ~0.2 s at half the steps */
    if(distance==0.0f)return desired;
    if(step<0.25f && step>-0.25f)step=d>0.25f?0.25f:d< -0.25f?-0.25f:d;   /* slew ratio: unchanged */
    return distance+step;
}
/* The ring read, inlined into the block entry. */
static inline __attribute__((always_inline)) float dd3_tap_local(const FrostRingRun *m,float distance)
{
    unsigned d=(unsigned)distance,i,j;float f=distance-(float)d,a;
    if(d+1u>m->valid || d+1u>=m->len)return 0.0f;
    i=m->pos>=d?m->pos-d:m->pos+m->len-d;j=i?i-1u:m->len-1u;
    a=frost_unpcm16(m->pcm[i]);return a+f*(frost_unpcm16(m->pcm[j])-a);
}
/* desired: TIME in half-rate samples (clamped); fb: (0.97 F.BACK) / 100; hold: HOLD on. */
static inline __attribute__((always_inline)) float dd3_echo_h(FrostDD3 *s,FrostRingRun *m,float u,float desired,float fb,unsigned hold)
{
    float echo,a=FROST_DR_POLE(frost_onepole(7000.0f));
    s->distance=dd3_glide_h(s->distance,desired);
    if(hold){
        float g;
        if(!s->holding){s->holding=1;s->hold_length=s->distance<1200.0f?1200.0f:s->distance;s->hold_position=0.0f;
            if(s->hold_length>(float)m->valid-2.0f)s->hold_length=(float)m->valid-2.0f;}
        if(s->hold_length<2.0f)return 0.0f;
        echo=dd3_tap_local(m,s->hold_length-s->hold_position+1.0f);
        g=frost_clampf(s->hold_position*(1.0f/DD3_SEAM_H),0.0f,1.0f);
        if(s->hold_length-s->hold_position<DD3_SEAM_H)g*= (s->hold_length-s->hold_position)*(1.0f/DD3_SEAM_H);
        if(++s->hold_position>=s->hold_length)s->hold_position=0.0f;
        return frost_lp(&s->lp[1],frost_lp(&s->lp[0],echo*g,a),a);
    }
    s->holding=0;
    echo=frost_lp(&s->lp[1],frost_lp(&s->lp[0],dd3_tap_local(m,s->distance),a),a);
    m->pcm[m->pos]=frost_pcm16(u+fb*echo);
    if(++m->pos==m->len)m->pos=0;
    if(m->valid<m->len)++m->valid;
    return echo;
}
static inline __attribute__((always_inline)) float dd3_desired(const float *p,float most)
{float desired=p[2]*FROST_HALF_KHZ;if(desired>most)desired=most;if(desired<1.0f)desired=1.0f;return desired;}
/* 9-slot work: a settled block in one call, knob values once, the ring read inlined. The per-sample entry is a
 * one-sample block (bit-identical). 2026-12-20: beside a ring owner (frost_ring_owner) the echo path runs in the
 * ring's free end, TIME capped by the room; with no ring and no owner it passes dry. */
FrostBlockFn frost_dd3_block_kernel;   /* VARS layout placeholder (see frost_ts_block_kernel) */
FROST_HOT FROST_NOINLINE FROST_OVL(dd3) void frost_dd3_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostDD3 *s=(FrostDD3 *)state;FrostDelay *m=s->ring;unsigned i,hold=p[3]>0.5f,tail=0;FrostDelayRate *rate;FrostRingRun r;float most=19200.0f;
    const float fb=0.97f*p[1]*0.01f,el=1.2f*p[0]*0.01f;(void)p_start;
    if(m){r.pcm=m->line.pcm;r.pos=m->position;r.valid=m->valid;r.len=FROST_DELAY_PCM;rate=&m->rate;}
    else if(frost_ring_owner){   /* the tail delay beside a ring owner (delay.h) */
        r.pcm=frost_ring_view_dd3(&s->v,s->distance==0.0f,&r.len);r.pos=s->v.pos;r.valid=s->v.valid;rate=&s->v.rate;tail=1;
        most=(float)frost_ring_tail_most(FROST_DD3,r.len);
    }else{for(i=0;i<n;++i)y[i]=x[i];return;}
    {const float desired=dd3_desired(p,most);
     for(i=0;i<n;++i){
        float u=0.0f,echo=0.0f;unsigned odd=frost_dr_in(rate,x[i],&u);
        if(odd)echo=dd3_echo_h(s,&r,u,desired,fb,hold);
        y[i]=frost_rail(x[i]+el*frost_dr_out(rate->a,echo,odd),8.0f);
     }}
    if(tail){s->v.pos=r.pos;s->v.valid=r.valid;}else{m->position=r.pos;m->valid=r.valid;}
}
FROST_HOT FROST_NOINLINE FROST_OVL(dd3) float frost_dd3_sample(FrostDD3 *s,float x,const float *p)
{float y;frost_dd3_block(s,&x,&y,1u,p,0);return y;}
void frost_dm2_reset(FrostDM2 *s)
{
    s->distance=s->hp=s->phase=0.0f;s->lp[0]=s->lp[1]=0.0f;
    if(s->ring){s->ring->position=s->ring->valid=0;s->ring->distance=0.0f;}
}
#ifdef FROST_OVERLAYS
/* Layout placeholders (2026-12-12): the full-rate ring read dm2_tap sat in the boot-adjacent region. The
 * half-rate kernel below does not call it; its bytes stay so that no other function moves. */
FROST_HOT FROST_NOINLINE static float dm2_tap(const FrostDelay *m,unsigned d)
{
    union {uint32_t u;float f;} v;unsigned i;if(d>m->valid || d>=FROST_DELAY_SAMPLES)return 0.0f;
    i=m->position>=d?m->position-d:m->position+FROST_DELAY_SAMPLES-d;v.u=m->line.half[i];return v.f;
}
FROST_LARGE_ONLY float frost_ovl_dm2_tap(const FrostDelay *m,unsigned d);
FROST_LARGE_ONLY float frost_ovl_dm2_tap(const FrostDelay *m,unsigned d){return dm2_tap(m,d);}
__attribute__((used)) static float (*volatile frost_far_dm2_tap)(const FrostDelay *,unsigned)=frost_ovl_dm2_tap;
#endif
/* DM-2-style analog (BBD) delay: REPEAT RATE 20..300 ms. A 4096-stage BBD's
 * clock falls as delay rises, so repeat bandwidth narrows with time: modeled
 * as a two-pole low-pass at 0.45 x half the implied clock, 1.5..4.5 kHz. The
 * repeats recirculate through that filter, an 80 Hz high-pass and a soft
 * compander/BBD saturation (stable even when INTENS runs past unity), with a
 * slight clock wobble. Changing RATE bends pitch like a BBD clock sweep.
 * ECHO is the echo level, INTENS the regeneration; direct sound at unity.
 * 2026-12-12: the echo path (ring, glide, filters) runs at 24,000 Hz (frost_dr_*, delay.h); the dry signal
 * and the mix stay at 48,000 Hz. The ring is 8,192 binary16 words (a mask instead of wrap tests; 300 ms is
 * 6,615).
 * The clock wobble (a 16-step line between LFO points) and the filter's divide run every DM2_TICK
 * half-rate samples, counted by the ring position, so any chunking gives the same output. */
#define DM2_RING 8192u
#define DM2_TICK 16u
#define DM2_BRIGHT 1.025f    /* cutoff factor: the treble the half-rate linear read takes at each repeat */
#define DM2_MAKEUP 1.0057f   /* passband loss of the mapped 80 Hz high-pass; without it INTENS 100 no longer self-oscillates */
FROST_HOT FROST_NOINLINE DM2_OVL void frost_dm2_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostDM2 *s=(FrostDM2 *)state;FrostDelay *m=s->ring;uint16_t *line;unsigned i,mask=DM2_RING-1u;
    const float regen=1.05f*p[2]*0.01f,level=1.1f*p[1]*0.01f,hpa=FROST_DR_POLE(frost_onepole(80.0f));
    float desired=p[0]*FROST_HALF_KHZ,distance=s->distance,l0=s->lp[0],l1=s->lp[1],hp=s->hp,pole=s->pole,wob=s->wob,dwob=s->dwob;
    unsigned pos,valid;FrostDelayRate r,*rate;
    (void)p_start;
    if(m){line=m->line.half;pos=m->position;valid=m->valid;rate=&m->rate;}
    else if(frost_ring_owner){   /* 2026-12-20: a tail delay beside a ring owner (delay.h) */
        unsigned len;line=(uint16_t *)(void *)frost_ring_view_dm2(&s->v,distance==0.0f,&len);
        mask=len-1u;pos=s->v.pos;valid=s->v.valid;rate=&s->v.rate;
        {const float most=(float)frost_ring_tail_most(FROST_DM2,len);if(desired>most)desired=most;}
        if(!len){for(i=0;i<n;++i)y[i]=x[i];return;}
    }else{for(i=0;i<n;++i)y[i]=x[i];return;}
    /* First call after a reset: the resampler state is not frost_dm2_reset's (resident code, kept as it is). */
    if(distance==0.0f){distance=desired;frost_dr_reset(rate);}
    r=*rate;
    for(i=0;i<n;++i){
        const float xi=x[i];float u=0.0f,echo=0.0f;const unsigned odd=frost_dr_in(&r,xi,&u);
        if(odd){
            float read,f,a,b;unsigned d;
            if(distance!=desired)distance=dd3_glide_h(distance,desired);
            if(!(pos&(DM2_TICK-1u))){
                const float fc=DM2_BRIGHT*frost_clampf(0.45f*0.5f*2048.0f*FROST_HALF_FS/distance,1500.0f,4500.0f),one=frost_onepole(fc);
                pole=FROST_DR_POLE(one);
                wob=0.0015f*frost_sin01(s->phase);s->phase=frost_phase_advance(s->phase,0.6f*2.0f*(float)DM2_TICK);
                dwob=(0.0015f*frost_sin01(s->phase)-wob)*(1.0f/(float)DM2_TICK);
            }
            read=distance+distance*wob;wob+=dwob;
            d=(unsigned)read;f=read-(float)d;
            a=d>valid?0.0f:frost_half_load_inl(line[(pos-d)&mask]);
            b=d>=valid?0.0f:frost_half_load_inl(line[(pos-d-1u)&mask]);
            l0+=pole*(a+f*(b-a)-l0);l1+=pole*(l0-l1);
            hp+=hpa*(l1-hp);echo=DM2_MAKEUP*(l1-hp);
            a=echo;   /* frost_soft_clip */
            if(a>3.0f)a=1.0f;else if(a< -3.0f)a=-1.0f;else{b=a*a;a=a*(27.0f+b)/(27.0f+9.0f*b);}
            line[pos]=frost_half_store_inl(frost_rail(u+regen*a,4.0f));
            pos=(pos+1u)&mask;if(valid<mask)++valid;
        }
        y[i]=frost_rail(xi+level*frost_dr_out(r.a,echo,odd),8.0f);
    }
    s->distance=distance;s->lp[0]=l0;s->lp[1]=l1;s->hp=hp;s->pole=pole;s->wob=wob;s->dwob=dwob;
    if(m){m->position=pos;m->valid=valid;}else{s->v.pos=pos;s->v.valid=valid;}
    *rate=r;
}
FROST_HOT FROST_NOINLINE DM2_OVL float frost_dm2_sample(FrostDM2 *s,float x,const float *p)
{float y;frost_dm2_block(s,&x,&y,1u,p,0);return y;}

#undef DM2_OVL
#undef frost_dm2_block
#undef frost_dm2_sample
#undef frost_ring_view_dm2

/* 2026-12-20 (ring parts, effects/delay/delay.h FROST_RING_PARTS): on the pedal the code above is the ring part
 * (module dm2_ring), loaded only while a tail delay shares the ring with an owner; the small module dm2 below is
 * main's code before tail delays, text unchanged but for the names in brackets [], so its size stays
 * main's whatever the compiler. Host builds have only the code above (tests/test_ring_parts.py compares the two). */
#if FROST_RING_PARTS
FROST_HOT FROST_NOINLINE FROST_OVL(dm2) void frost_dm2_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostDM2 *s=(FrostDM2 *)state;FrostDelay *m=s->ring;uint16_t *line=m->line.half;unsigned i;
    const float desired=p[0]*FROST_HALF_KHZ,regen=1.05f*p[2]*0.01f,level=1.1f*p[1]*0.01f,hpa=FROST_DR_POLE(frost_onepole(80.0f));
    float distance=s->distance,l0=s->lp[0],l1=s->lp[1],hp=s->hp,pole=s->pole,wob=s->wob,dwob=s->dwob;
    unsigned pos=m->position,valid=m->valid;FrostDelayRate r;
    (void)p_start;
    /* First call after a reset: the resampler state is not frost_dm2_reset's (resident code, kept as it is). */
    if(distance==0.0f){distance=desired;frost_dr_reset(&m->rate);}
    r=m->rate;
    for(i=0;i<n;++i){
        const float xi=x[i];float u=0.0f,echo=0.0f;const unsigned odd=frost_dr_in(&r,xi,&u);
        if(odd){
            float read,f,a,b;unsigned d;
            if(distance!=desired)distance=dd3_glide_h(distance,desired);
            if(!(pos&(DM2_TICK-1u))){
                const float fc=DM2_BRIGHT*frost_clampf(0.45f*0.5f*2048.0f*FROST_HALF_FS/distance,1500.0f,4500.0f),one=frost_onepole(fc);
                pole=FROST_DR_POLE(one);
                wob=0.0015f*frost_sin01(s->phase);s->phase=frost_phase_advance(s->phase,0.6f*2.0f*(float)DM2_TICK);
                dwob=(0.0015f*frost_sin01(s->phase)-wob)*(1.0f/(float)DM2_TICK);
            }
            read=distance+distance*wob;wob+=dwob;
            d=(unsigned)read;f=read-(float)d;
            a=d>valid?0.0f:frost_half_load_inl(line[(pos-d)&(DM2_RING-1u)]);
            b=d>=valid?0.0f:frost_half_load_inl(line[(pos-d-1u)&(DM2_RING-1u)]);
            l0+=pole*(a+f*(b-a)-l0);l1+=pole*(l0-l1);
            hp+=hpa*(l1-hp);echo=DM2_MAKEUP*(l1-hp);
            a=echo;   /* frost_soft_clip */
            if(a>3.0f)a=1.0f;else if(a< -3.0f)a=-1.0f;else{b=a*a;a=a*(27.0f+b)/(27.0f+9.0f*b);}
            line[pos]=frost_half_store_inl(frost_rail(u+regen*a,4.0f));
            pos=(pos+1u)&(DM2_RING-1u);if(valid<DM2_RING-1u)++valid;
        }
        y[i]=frost_rail(xi+level*frost_dr_out(r.a,echo,odd),8.0f);
    }
    s->distance=distance;s->lp[0]=l0;s->lp[1]=l1;s->hp=hp;s->pole=pole;s->wob=wob;s->dwob=dwob;
    m->position=pos;m->valid=valid;m->rate=r;
}
FROST_HOT FROST_NOINLINE FROST_OVL(dm2) float frost_dm2_sample(FrostDM2 *s,float x,const float *p)
{float y;frost_dm2_block(s,&x,&y,1u,p,0);return y;}

#endif
#include "../../engine/overlay_far_off.h"
#ifdef FROST_OVERLAYS
#undef dd3_tap
#endif
