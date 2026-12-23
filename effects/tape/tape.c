#include "tape.h"
#include <string.h>
#include "../common/filters.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
#if FROST_RING_PARTS   /* the pedal: from here to the small module, this is module tape_ring (see below) */
#define TAPE_OVL FROST_OVL(tape_ring)
#define frost_tape_block frost_tape_ring_block
#define frost_tape_sample frost_tape_ring_sample
#define frost_ring_view_tape frost_ring_view_tape_ring
#else
#define TAPE_OVL FROST_OVL(tape)
#endif
#if FROST_RING_PARTS
FROST_RING_VIEW_FN(tape_ring,FROST_TAPE)   /* the tail delay's ring view (delay.h) */
#else
FROST_RING_VIEW_FN(tape,FROST_TAPE)   /* the tail delay's ring view (delay.h) */
#endif

void frost_tape_reset(FrostTape *s)
{FrostDelay *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}}
/* Nine slots (2026-12-01): the echo path runs at 24,000 Hz (frost_dr_*, delay.h): distances
 * in half-rate samples (echoes 0.09 ms late from the resampling), glide, wow and flutter at the
 * same speed in seconds, the 7 kHz and 80 Hz filters mapped; dry and MIX at 48,000 Hz.
 * QUALITY STD (2026-12-10) runs the same echo once every two half-rate samples (12,000 Hz).
 * Flutter at 11.3 (was 12.6 = 9 x the wow's 1.4, which repeated the same wobble every cycle). */
#define TAPE_WOW 1.4f
#define TAPE_FLUTTER 11.3f
/* Knob-derived, once per block. desired: TIME in core samples; w: wow/flutter depth in core
 * samples; a: AGE pole (7 kHz .. 1.5 kHz) at the core rate; hpa: 80 Hz pole; fb: (0.95 F.BACK)
 * / 100; drive, idrive: tape compression and its inverse (no divide per sample). */
typedef struct { float desired,w,a,hpa,fb,drive,idrive,slew,slmax,maxd,wow,flut,ww,wf; unsigned poles; } TapeK;
/* One echo step at the core rate (HQ 24,000 Hz, STD 12,000 Hz): read, filter, record u. */
static inline __attribute__((always_inline)) float tape_echo(FrostTape *s,FrostRingRun *m,float u,const TapeK *k)
{
    float diff,read,echo=0.0f;unsigned d,i,j;
    if(!s->distance)s->distance=k->desired;
    diff=k->desired-s->distance;s->distance+=frost_clampf(diff*k->slew,-k->slmax,k->slmax);
    s->phase=frost_phase_advance(s->phase,k->wow);s->flutter=frost_phase_advance(s->flutter,k->flut);
    read=s->distance+k->w*(k->ww*frost_sin01(s->phase)+k->wf*frost_sin01(s->flutter));
    read=frost_clampf(read,1.0f,k->maxd);d=(unsigned)read;
    if(d<=m->valid){float older;
        i=m->pos>=d?m->pos-d:m->pos+m->len-d;j=i?i-1u:m->len-1u;
        echo=frost_unpcm16(m->pcm[i]);older=d+1u<=m->valid?frost_unpcm16(m->pcm[j]):0.0f;
        echo+=(read-(float)d)*(older-echo);}
    echo=frost_lp(&s->lp[0],echo,k->a);
    if(k->poles)echo=frost_lp(&s->lp[1],echo,k->a);
    echo=frost_hp(&s->hp,echo,k->hpa);
    /* Tape compression belongs to the recording path, including first repeat. */
    {float v=u+k->fb*echo;
        m->pcm[m->pos]=frost_pcm16(frost_soft_clip(v*k->drive)*k->idrive);}
    if(++m->pos==m->len)m->pos=0;if(m->valid<m->len)++m->valid;
    return echo;
}
#define TAPE_QPOLE(a) FROST_DR_POLE(FROST_DR_POLE(a))   /* a full-rate pole at quarter rate */
/* 9-slot work: one call per block with the knob-derived values computed once. The per-sample
 * entry is a one-sample block (bit-identical). */
FROST_HOT FROST_NOINLINE TAPE_OVL void frost_tape_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostTape *s=(FrostTape *)state;FrostDelay *m;unsigned i,tail=0;TapeK k;FrostRingRun r;FrostDelayRate *rate;float most=19200.0f;
    const unsigned std=p[7]>0.5f;          /* QUALITY: 0 HQ, 1 STD */
    const float mix=p[2]*0.01f,age=frost_onepole(7000.0f-55.0f*p[4]);
    (void)p_start;
    if(std!=s->q){FROST_FAR(frost_tape_reset)(s);s->q=std;}   /* QUALITY changed: a fresh, empty tape */
    m=s->ring;
    if(m){r.pcm=m->line.pcm;r.pos=m->position;r.valid=m->valid;r.len=FROST_DELAY_PCM;rate=&m->rate;}
    else if(frost_ring_owner){   /* 2026-12-20: a tail delay beside a ring owner (delay.h) */
        r.pcm=frost_ring_view_tape(&s->v,s->distance==0.0f,&r.len);r.pos=s->v.pos;r.valid=s->v.valid;rate=&s->v.rate;tail=1;
        most=(float)frost_ring_tail_most(FROST_TAPE,r.len);
    }else{for(i=0;i<n;++i)y[i]=x[i];return;}
    k.fb=0.95f*p[1]*0.01f;k.drive=1.0f+0.04f*p[5];k.idrive=1.0f/k.drive;
    if(!std){
        k.desired=p[0]*FROST_HALF_KHZ;k.w=0.005f*p[3];k.a=FROST_DR_POLE(age);k.hpa=FROST_DR_POLE(frost_onepole(80.0f));
        k.slew=0.00179457607f;k.slmax=2.0f;k.maxd=most;k.wow=TAPE_WOW;k.flut=TAPE_FLUTTER;k.ww=10.8843537f;k.wf=1.63265306f;k.poles=2u;
        if(k.desired>most)k.desired=most;
        for(i=0;i<n;++i){
            float u=0.0f,echo=0.0f,xi=x[i];unsigned odd=frost_dr_in(rate,xi,&u);
            if(odd)echo=tape_echo(s,&r,u,&k);
            echo=frost_dr_out(rate->a,echo,odd);
            y[i]=xi+(echo-xi)*mix;
        }
        if(tail){s->v.pos=r.pos;s->v.valid=r.valid;}else{m->position=r.pos;m->valid=r.valid;}
        return;
    }
    if(most>9600.0f)most=9600.0f;
    /* STD: distances, glide and wow in quarter-rate samples (the same milliseconds and Hz). */
    k.desired=p[0]*FROST_QUARTER_KHZ;k.w=0.005f*p[3];k.a=TAPE_QPOLE(age);k.hpa=TAPE_QPOLE(frost_onepole(80.0f));
    k.slew=0.00358943751f;k.slmax=2.0f;k.maxd=most;if(k.desired>most)k.desired=most;k.wow=2.0f*TAPE_WOW;k.flut=2.0f*TAPE_FLUTTER;k.ww=5.44217687f;k.wf=0.816326531f;k.poles=1u;
    {const float ain=FROST_DR_POLE(frost_onepole(3800.0f)),img=FROST_DR_POLE(frost_onepole(5000.0f));
     unsigned ph=s->ph;float za0=s->za[0],za1=s->za[1],uh=s->uh,ol=s->ol,zi=s->zi;
     for(i=0;i<n;++i){
        float u=0.0f,echo=0.0f,xi=x[i];unsigned odd=frost_dr_in(rate,xi,&u);
        if(odd){
            za0+=ain*(u-za0);za1+=ain*(za0-za1);
            if(ph){float o=tape_echo(s,&r,0.5f*(uh+za1),&k);echo=0.5f*(ol+o);ol=o;}
            else{echo=ol;uh=za1;}
            ph^=1u;
            zi+=img*(echo-zi);echo=zi;
        }
        echo=frost_dr_out(rate->a,echo,odd);
        y[i]=xi+(echo-xi)*mix;
     }
     s->ph=ph;s->za[0]=za0;s->za[1]=za1;s->uh=uh;s->ol=ol;s->zi=zi;}
    if(tail){s->v.pos=r.pos;s->v.valid=r.valid;}else{m->position=r.pos;m->valid=r.valid;}
}
FROST_NOINLINE TAPE_OVL float frost_tape_sample(FrostTape *s,float x,const float *p)
{float y;frost_tape_block(s,&x,&y,1u,p,0);return y;}

#undef TAPE_OVL
#undef frost_tape_block
#undef frost_tape_sample
#undef frost_ring_view_tape

/* 2026-12-20 (ring parts, effects/delay/delay.h FROST_RING_PARTS): on the pedal the code above is the ring part
 * (module tape_ring), loaded only while a tail delay shares the ring with an owner; the small module tape below is
 * main's code before tail delays, text unchanged but for the names in brackets [tape_echo_small], so its size stays
 * main's whatever the compiler. Host builds have only the code above (tests/test_ring_parts.py compares the two). */
#if FROST_RING_PARTS
static inline __attribute__((always_inline)) float tape_echo_small(FrostTape *s,FrostDelay *m,float u,const TapeK *k)
{
    float diff,read,echo=0.0f;unsigned d,i,j;
    if(!s->distance)s->distance=k->desired;
    diff=k->desired-s->distance;s->distance+=frost_clampf(diff*k->slew,-k->slmax,k->slmax);
    s->phase=frost_phase_advance(s->phase,k->wow);s->flutter=frost_phase_advance(s->flutter,k->flut);
    read=s->distance+k->w*(k->ww*frost_sin01(s->phase)+k->wf*frost_sin01(s->flutter));
    read=frost_clampf(read,1.0f,k->maxd);d=(unsigned)read;
    if(d<=m->valid){float older;
        i=m->position>=d?m->position-d:m->position+FROST_DELAY_PCM-d;j=i?i-1u:FROST_DELAY_PCM-1u;
        echo=frost_unpcm16(m->line.pcm[i]);older=d+1u<=m->valid?frost_unpcm16(m->line.pcm[j]):0.0f;
        echo+=(read-(float)d)*(older-echo);}
    echo=frost_lp(&s->lp[0],echo,k->a);
    if(k->poles)echo=frost_lp(&s->lp[1],echo,k->a);
    echo=frost_hp(&s->hp,echo,k->hpa);
    /* Tape compression belongs to the recording path, including first repeat. */
    {float v=u+k->fb*echo;
        m->line.pcm[m->position]=frost_pcm16(frost_soft_clip(v*k->drive)*k->idrive);}
    if(++m->position==FROST_DELAY_PCM)m->position=0;if(m->valid<FROST_DELAY_PCM)++m->valid;
    return echo;
}
#define TAPE_QPOLE(a) FROST_DR_POLE(FROST_DR_POLE(a))   /* a full-rate pole at quarter rate */
/* 9-slot work: one call per block with the knob-derived values computed once. The per-sample
 * entry is a one-sample block (bit-identical). */
FROST_HOT FROST_NOINLINE FROST_OVL(tape) void frost_tape_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostTape *s=(FrostTape *)state;FrostDelay *m=s->ring;unsigned i;TapeK k;
    const unsigned std=p[7]>0.5f;          /* QUALITY: 0 HQ, 1 STD */
    const float mix=p[2]*0.01f,age=frost_onepole(7000.0f-55.0f*p[4]);
    (void)p_start;
    if(std!=s->q){FROST_FAR(frost_tape_reset)(s);s->q=std;}   /* QUALITY changed: a fresh, empty tape */
    k.fb=0.95f*p[1]*0.01f;k.drive=1.0f+0.04f*p[5];k.idrive=1.0f/k.drive;
    if(!std){
        k.desired=p[0]*FROST_HALF_KHZ;k.w=0.005f*p[3];k.a=FROST_DR_POLE(age);k.hpa=FROST_DR_POLE(frost_onepole(80.0f));
        k.slew=0.00179457607f;k.slmax=2.0f;k.maxd=19200.0f;k.wow=TAPE_WOW;k.flut=TAPE_FLUTTER;k.ww=10.8843537f;k.wf=1.63265306f;k.poles=2u;
        for(i=0;i<n;++i){
            float u=0.0f,echo=0.0f,xi=x[i];unsigned odd=frost_dr_in(&m->rate,xi,&u);
            if(odd)echo=tape_echo_small(s,m,u,&k);
            echo=frost_dr_out(m->rate.a,echo,odd);
            y[i]=xi+(echo-xi)*mix;
        }
        return;
    }
    /* STD: distances, glide and wow in quarter-rate samples (the same milliseconds and Hz). */
    k.desired=p[0]*FROST_QUARTER_KHZ;k.w=0.005f*p[3];k.a=TAPE_QPOLE(age);k.hpa=TAPE_QPOLE(frost_onepole(80.0f));
    k.slew=0.00358943751f;k.slmax=2.0f;k.maxd=9600.0f;k.wow=2.0f*TAPE_WOW;k.flut=2.0f*TAPE_FLUTTER;k.ww=5.44217687f;k.wf=0.816326531f;k.poles=1u;
    {const float ain=FROST_DR_POLE(frost_onepole(3800.0f)),img=FROST_DR_POLE(frost_onepole(5000.0f));
     unsigned ph=s->ph;float za0=s->za[0],za1=s->za[1],uh=s->uh,ol=s->ol,zi=s->zi;
     for(i=0;i<n;++i){
        float u=0.0f,echo=0.0f,xi=x[i];unsigned odd=frost_dr_in(&m->rate,xi,&u);
        if(odd){
            za0+=ain*(u-za0);za1+=ain*(za0-za1);
            if(ph){float o=tape_echo_small(s,m,0.5f*(uh+za1),&k);echo=0.5f*(ol+o);ol=o;}
            else{echo=ol;uh=za1;}
            ph^=1u;
            zi+=img*(echo-zi);echo=zi;
        }
        echo=frost_dr_out(m->rate.a,echo,odd);
        y[i]=xi+(echo-xi)*mix;
     }
     s->ph=ph;s->za[0]=za0;s->za[1]=za1;s->uh=uh;s->ol=ol;s->zi=zi;}
}
FROST_NOINLINE FROST_OVL(tape) float frost_tape_sample(FrostTape *s,float x,const float *p)
{float y;frost_tape_block(s,&x,&y,1u,p,0);return y;}

#endif
#include "../../engine/overlay_far_off.h"
