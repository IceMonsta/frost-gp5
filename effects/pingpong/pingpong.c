#include "pingpong.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/stereo.h"
#include "../../engine/overlay_far_on.h"
#if FROST_RING_PARTS   /* the pedal: from here to the small module, this is module pingpong_ring (see below) */
#define PINGPONG_OVL FROST_OVL(pingpong_ring)
#define frost_pingpong_sample frost_pingpong_ring_sample
#define frost_ring_view_pingpong frost_ring_view_pingpong_ring
#else
#define PINGPONG_OVL FROST_OVL(pingpong)
#endif
#if FROST_RING_PARTS
FROST_RING_VIEW_FN(pingpong_ring,FROST_PINGPONG)   /* the tail delay's ring view (delay.h) */
#else
FROST_RING_VIEW_FN(pingpong,FROST_PINGPONG)   /* the tail delay's ring view (delay.h) */
#endif
/* PING: ping-pong delay with one delay line read at two points.
 *
 * The line stores w = x + F^2 * LP(w delayed 2T). Reading it at T gives the
 * odd echoes (T, 3T, 5T ... at 1, F^2, F^4 ...: left); reading it at 2T and
 * scaling by F gives the even echoes (2T, 4T ... at F, F^3 ...: right). So each
 * echo is F times the one before and they alternate sides, with a single
 * write and two reads per sample and no second line (the 800 ms ring holds
 * two hops, so TIME goes up to 400 ms). Repeats pass a ~7 kHz one-pole per
 * hop, like DIGI's delay path; F.BACK up to 0.97, E.LEVEL echo level, direct
 * sound always at unity.
 *
 * Stereo output (and nothing after this block that needs mono): left gets
 * the odd echoes, right the even ones, spread by WIDTH (0: the same echoes on
 * both sides). The mid carries dry + both echo streams at (1 - WIDTH/2), the
 * side WIDTH/2 x (left - right) echoes. Mono output (or folded): every echo
 * at full level into the mono signal, an ordinary delay. */
#define PP_A 0.478160456f   /* frost_onepole(7000.0f) */
/* Nine slots (2026-12-01): the echo path runs at 24,000 Hz (frost_dr_*, delay.h): both
 * taps in half-rate samples (echoes 0.09 ms late from the resampling), the same glide in
 * seconds, the 7 kHz one-pole mapped; dry, WIDTH and the side output at 48,000 Hz. */
#define PP_AH FROST_DR_POLE(PP_A)
void frost_pingpong_reset(FrostPingPong *s)
{
    s->distance=0.0f;s->lp[0]=s->lp[1]=0.0f;
    if(s->ring){s->ring->position=s->ring->valid=0;s->ring->distance=0.0f;frost_dr_reset(&s->ring->rate);}
}
static inline __attribute__((always_inline)) float pp_tap(const FrostRingRun *m,float distance)
{
    unsigned d=(unsigned)distance,i,j;float f=distance-(float)d,a;
    if(d+1u>m->valid || d+1u>=m->len)return 0.0f;
    i=m->pos>=d?m->pos-d:m->pos+m->len-d;j=i?i-1u:m->len-1u;
    a=frost_unpcm16(m->pcm[i]);return a+f*(frost_unpcm16(m->pcm[j])-a);
}
FROST_HOT FROST_NOINLINE PINGPONG_OVL float frost_pingpong_sample(FrostPingPong *s,float x,const float *p)
{
    FrostDelay *m=s->ring;float fb=0.97f*0.01f*p[1],lvl=1.2f*0.01f*p[2],ea=0.0f,eb=0.0f,u=0.0f,most=FROST_PINGPONG_MAX_TIME*FROST_HALF_KHZ;
    FrostRingRun r;FrostDelayRate *rate;unsigned odd;
    if(m){r.pcm=m->line.pcm;r.pos=m->position;r.valid=m->valid;r.len=FROST_DELAY_PCM;rate=&m->rate;}
    else if(frost_ring_owner){   /* 2026-12-20: a tail delay beside a ring owner (delay.h); one hop holds half */
        r.pcm=frost_ring_view_pingpong(&s->v,s->distance==0.0f,&r.len);r.pos=s->v.pos;r.valid=s->v.valid;rate=&s->v.rate;
        {const float t=(float)frost_ring_tail_most(FROST_PINGPONG,r.len);if(most>t)most=t;}
    }else return x;
    odd=frost_dr_in(rate,x,&u);
    if(odd){
        float desired=p[0]*FROST_HALF_KHZ,d;
        if(desired>most)desired=most;
        if(desired<2.0f)desired=2.0f;
        /* Time changes glide (~0.2 s, at least 0.25 sample per sample) like DIGI. */
        d=desired-s->distance;
        if(s->distance==0.0f)s->distance=desired;
        else{float step=d*0.00179457607f;if(step<0.25f && step>-0.25f)step=d>0.25f?0.25f:d< -0.25f?-0.25f:d;s->distance+=step;}
        ea=frost_lp(&s->lp[0],pp_tap(&r,s->distance),PP_AH);
        eb=fb*frost_lp(&s->lp[1],pp_tap(&r,2.0f*s->distance),PP_AH);
        r.pcm[r.pos]=frost_pcm16(u+fb*eb);
        if(++r.pos==r.len)r.pos=0;
        if(r.valid<r.len)++r.valid;
        if(m){m->position=r.pos;m->valid=r.valid;}else{s->v.pos=r.pos;s->v.valid=r.valid;}
    }
    ea=frost_dr_out(rate->a,ea,odd);eb=frost_dr_out(rate->b,eb,odd);
    if(!frost_side_on())return frost_rail(x+lvl*(ea+eb),8.0f);
    {
        float w=0.01f*p[3];
        frost_side_write(frost_rail(0.5f*lvl*w*(ea-eb),8.0f));
        return frost_rail(x+lvl*(ea+eb)*(1.0f-0.5f*w),8.0f);
    }
}
#undef PINGPONG_OVL
#undef frost_pingpong_sample
#undef frost_ring_view_pingpong

/* 2026-12-20 (ring parts, effects/delay/delay.h FROST_RING_PARTS): on the pedal the code above is the ring part
 * (module pingpong_ring), loaded only while a tail delay shares the ring with an owner; the small module pingpong below is
 * main's code before tail delays, text unchanged but for the names in brackets [pp_tap_small], so its size stays
 * main's whatever the compiler. Host builds have only the code above (tests/test_ring_parts.py compares the two). */
#if FROST_RING_PARTS
static inline __attribute__((always_inline)) float pp_tap_small(const FrostDelay *m,float distance)
{
    unsigned d=(unsigned)distance,i,j;float f=distance-(float)d,a;
    if(d+1u>m->valid || d+1u>=FROST_DELAY_PCM)return 0.0f;
    i=m->position>=d?m->position-d:m->position+FROST_DELAY_PCM-d;j=i?i-1u:FROST_DELAY_PCM-1u;
    a=frost_unpcm16(m->line.pcm[i]);return a+f*(frost_unpcm16(m->line.pcm[j])-a);
}
FROST_HOT FROST_NOINLINE FROST_OVL(pingpong) float frost_pingpong_sample(FrostPingPong *s,float x,const float *p)
{
    FrostDelay *m=s->ring;float fb=0.97f*0.01f*p[1],lvl=1.2f*0.01f*p[2],ea=0.0f,eb=0.0f,u=0.0f;
    unsigned odd=frost_dr_in(&m->rate,x,&u);
    if(odd){
        float desired=p[0]*FROST_HALF_KHZ,d;
        if(desired>FROST_PINGPONG_MAX_TIME*FROST_HALF_KHZ)desired=FROST_PINGPONG_MAX_TIME*FROST_HALF_KHZ;
        if(desired<2.0f)desired=2.0f;
        /* Time changes glide (~0.2 s, at least 0.25 sample per sample) like DIGI. */
        d=desired-s->distance;
        if(s->distance==0.0f)s->distance=desired;
        else{float step=d*0.00179457607f;if(step<0.25f && step>-0.25f)step=d>0.25f?0.25f:d< -0.25f?-0.25f:d;s->distance+=step;}
        ea=frost_lp(&s->lp[0],pp_tap_small(m,s->distance),PP_AH);
        eb=fb*frost_lp(&s->lp[1],pp_tap_small(m,2.0f*s->distance),PP_AH);
        m->line.pcm[m->position]=frost_pcm16(u+fb*eb);
        if(++m->position==FROST_DELAY_PCM)m->position=0;
        if(m->valid<FROST_DELAY_PCM)++m->valid;
    }
    ea=frost_dr_out(m->rate.a,ea,odd);eb=frost_dr_out(m->rate.b,eb,odd);
    if(!frost_side_on())return frost_rail(x+lvl*(ea+eb),8.0f);
    {
        float w=0.01f*p[3];
        frost_side_write(frost_rail(0.5f*lvl*w*(ea-eb),8.0f));
        return frost_rail(x+lvl*(ea+eb)*(1.0f-0.5f*w),8.0f);
    }
}
#endif
#include "../../engine/overlay_far_off.h"
