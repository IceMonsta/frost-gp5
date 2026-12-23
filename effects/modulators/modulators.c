#include "modulators.h"
#include "../common/frost_dsp.h"
#include "../common/frost_bass.h"
#include "../../engine/metadata.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
/* ---- state-only phase/amplitude modulators ---------------------------- */
void frost_phase90_reset(FrostPhase90 *s){unsigned i;for(i=0;i<4;++i)s->ap[i]=0.0f;s->fb=s->phase=s->c=s->blp=0.0f;s->n=0;}
/* Phase 90-style: four JFET-controlled first-order allpass stages swept
 * together by one LFO (exponential JFET resistance law, ~180 Hz..2.5 kHz
 * break frequency), summed 50/50 with the dry signal for two moving notches.
 * BLOCK voice adds the later units' feedback from stage 4 to the input for a
 * more resonant sweep; SCRIPT voice has none. SPEED in Hz. INSTR BASS: the stages
 * phase the highs above a 100 Hz split, the lows pass clean, and the sweep
 * starts an octave lower (90 Hz). */
/* One call a block (2026-12-15): knob values once, states in locals, the 8-sample control rate on the
 * counter kept in the state. The per-sample entry is a one-sample block (bit-identical). */
FROST_HOT FROST_NOINLINE FROST_OVL(phase90) void frost_phase90_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostPhase90 *s=(FrostPhase90 *)state;unsigned i,k=s->n;
    const unsigned bass=frost_bass_on(p[2]);
    const float fbk=p[1]>0.5f?0.45f:0.0f,rate=p[0],floor=bass?90.0f:180.0f,gx=bass?frost_onepole(100.0f):0.0f;
    float a0=s->ap[0],a1=s->ap[1],a2=s->ap[2],a3=s->ap[3],fb=s->fb,phase=s->phase,c=s->c,blp=s->blp;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i];float y,in=xi;
        /* Break frequency updated at an 8-sample control rate (<= 10 Hz LFO). */
        if(!(k++&7u)){float u=0.5f+0.5f*frost_triangle01(phase);c=frost_allpass_coef(floor*frost_exp2(3.807f*u));}
        if(bass)in=frost_bass_split(&blp,xi,gx);
        y=in+fbk*fb;
        y=frost_allpass1(&a0,y,c);y=frost_allpass1(&a1,y,c);y=frost_allpass1(&a2,y,c);y=frost_allpass1(&a3,y,c);
        fb=frost_rail(y,4.0f);
        phase=frost_phase_advance(phase,rate);
        out[i]=bass?blp+0.5f*(in+y):0.5f*(xi+y);
    }
    s->ap[0]=a0;s->ap[1]=a1;s->ap[2]=a2;s->ap[3]=a3;s->fb=fb;s->phase=phase;s->c=c;s->n=k;
    if(bass)s->blp=blp;
}
FROST_HOT FROST_NOINLINE FROST_OVL(phase90) float frost_phase90_sample(FrostPhase90 *s,float x,const float *p)
{float y;frost_phase90_block(s,&x,&y,1u,p,0);return y;}
void frost_univibe_reset(FrostUniVibe *s){unsigned i;for(i=0;i<4;++i)s->ap[i]=s->c[i]=0.0f;s->lamp=s->phase=s->lp=s->blp=0.0f;s->n=0;}
/* Uni-Vibe-style: an LFO drives a lamp whose thermal lag (fast heat, slower
 * cooling) shapes the sweep; one lamp lights four LDRs feeding four phase
 * stages with STAGGERED capacitors (15n, 220n, 470p, 4.7n), so each stage
 * sweeps a different band -- the source of the uneven "throb" that a uniform
 * chorus/phaser kernel does not have. CHORUS mode mixes dry and shifted
 * signals; VIBRATO outputs only the shifted signal. VOLUME 50 = unity.
 * INSTR BASS: the stages shift the highs above a 100 Hz split, the lows pass
 * clean, and every stage sits an octave lower. */
/* Break frequency of stage i: 1/(2 pi R C_i) with R = 300k / 2^(4.32 lamp), so C_i's constant times
 * 2^(4.32 lamp): no divide. */
#define VIBE_HZ(cap) (1.0f/(2.0f*FROST_PI*300e3f*(cap)))
#define VIBE_STEP 8u    /* samples between updates of the LFO, the lamp and the stages */
/* (1 - (1 - a)^8): the lamp's one-pole coefficient a over VIBE_STEP samples. */
#define VIBE_P2(b) ((b)*(b))
#define VIBE_LAMP(a) (1.0f-VIBE_P2(VIBE_P2(VIBE_P2(1.0f-(a)))))
/* One call a block (2026-12-12): the LFO, the lamp and the stages move every VIBE_STEP samples, on a
 * counter kept in the state, so any chunking gives the same output. The per-sample entry is a
 * one-sample block. */
FROST_HOT FROST_NOINLINE FROST_OVL(univibe) void frost_univibe_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostUniVibe *s=(FrostUniVibe *)state;unsigned i,k=s->n;
    const unsigned bass=frost_bass_on(p[4]);
    const float depth=p[1]*0.01f,vol=p[3]*0.02f,dry=p[2]>0.5f?0.0f:0.5f,wet=p[2]>0.5f?1.0f:0.5f,gx=bass?frost_onepole(130.0f):0.0f;
    float a0=s->ap[0],a1=s->ap[1],a2=s->ap[2],a3=s->ap[3],c0=s->c[0],c1=s->c[1],c2=s->c[2],c3=s->c[3],lp=s->lp,blp=s->blp;
    (void)p_start;
    for(i=0;i<n;){
        unsigned end;
        if(!(k&(VIBE_STEP-1u))){
            float e=frost_exp2(4.32f*s->lamp),drive,target;   /* LDR: 300k dark .. 15k bright */
            if(bass)e*=0.5f;
            c0=frost_allpass_coef(frost_clampf(VIBE_HZ(15e-9f)*e,1.0f,16000.0f));
            c1=frost_allpass_coef(frost_clampf(VIBE_HZ(220e-9f)*e,1.0f,16000.0f));
            c2=frost_allpass_coef(frost_clampf(VIBE_HZ(470e-12f)*e,1.0f,16000.0f));
            c3=frost_allpass_coef(frost_clampf(VIBE_HZ(4.7e-9f)*e,1.0f,16000.0f));
            drive=0.5f+0.5f*frost_sin01(s->phase);target=drive*drive*depth;
            s->lamp+=(target-s->lamp)*(target>s->lamp?VIBE_LAMP(0.0045f):VIBE_LAMP(0.0009f));
            s->phase=frost_phase_advance(s->phase,(float)VIBE_STEP*p[0]);
        }
        end=i+VIBE_STEP-(k&(VIBE_STEP-1u));if(end>n)end=n;
        k+=end-i;
        for(;i<end;++i){
            const float xi=x[i];float in=xi,y;
            if(bass)in=frost_bass_split(&blp,xi,gx);
            y=0.8f*in;
            if(y>3.0f)y=1.0f;else if(y< -3.0f)y=-1.0f;else{float y2=y*y;y=y*(27.0f+y2)/(27.0f+9.0f*y2);}   /* frost_soft_clip */
            y*=1.25f;
            y=frost_allpass1(&a0,y,c0);y=frost_allpass1(&a1,y,c1);y=frost_allpass1(&a2,y,c2);y=frost_allpass1(&a3,y,c3);
            y=frost_lp(&lp,y,frost_onepole(9000.0f));
            out[i]=frost_rail(((bass?blp+dry*in:dry*xi)+wet*y)*vol,8.0f);
        }
    }
    s->ap[0]=a0;s->ap[1]=a1;s->ap[2]=a2;s->ap[3]=a3;s->c[0]=c0;s->c[1]=c1;s->c[2]=c2;s->c[3]=c3;s->lp=lp;s->n=k;
    if(bass)s->blp=blp;
}
FROST_HOT FROST_NOINLINE FROST_OVL(univibe) float frost_univibe_sample(FrostUniVibe *s,float x,const float *p)
{float y;frost_univibe_block(s,&x,&y,1u,p,0);return y;}
void frost_tr2_reset(FrostTR2 *s){s->phase=0.0f;s->gain=1.0f;}
/* TR-2-style VCA tremolo: WAVE morphs a triangle LFO towards a square by
 * steepening and limiting it; a ~0.7 ms gain smoother avoids clicks. DEPTH
 * 100 reaches full chop. */
/* One call a block (2026-12-15), bit-identical: the per-sample entry is a one-sample block. */
FROST_HOT FROST_NOINLINE FROST_OVL(tr2) void frost_tr2_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostTR2 *s=(FrostTR2 *)state;unsigned i;
    const float w=p[1]*0.01f,steep=1.0f+30.0f*w*w,depth=p[2]*0.01f,rate=p[0];
    float phase=s->phase,gain=s->gain;
    (void)p_start;
    for(i=0;i<n;++i){
        float v=frost_clampf(frost_triangle01(phase)*steep,-1.0f,1.0f);
        float target=1.0f-depth*(0.5f-0.5f*v);
        gain+=(target-gain)*0.0294386683f;
        phase=frost_phase_advance(phase,rate);
        out[i]=x[i]*gain;
    }
    s->phase=phase;s->gain=gain;
}
FROST_HOT FROST_NOINLINE FROST_OVL(tr2) float frost_tr2_sample(FrostTR2 *s,float x,const float *p)
{float y;frost_tr2_block(s,&x,&y,1u,p,0);return y;}
/* ---- ring-based bucket-brigade style models --------------------------- */
void frost_modstate_reset(FrostModState *s)
{
    s->phase=s->distance=s->rise=s->fb=0.0f;s->lp[0]=s->lp[1]=0.0f;
    if(s->ring){s->ring->position=s->ring->valid=0;s->ring->phase=s->ring->distance=0.0f;}
}
static float ring_tap(const FrostModulation *m,unsigned d)
{
    unsigned i;if(d>m->valid || d>=FROST_MOD_SAMPLES)return 0.0f;
    i=m->position>=d?m->position-d:m->position+FROST_MOD_SAMPLES-d;return m->line.samples[i];
}
FROST_LARGE_ONLY static float ring_read(FrostModState *s,float desired)
{
    unsigned d;float f,a;
    desired=frost_clampf(desired,1.0f,(float)(FROST_MOD_SAMPLES-3u));
    if(s->distance==0.0f)s->distance=desired;
    else if(desired>s->distance+0.5f)s->distance+=0.5f;
    else if(desired<s->distance-0.5f)s->distance-=0.5f;
    else s->distance=desired;
    d=(unsigned)s->distance;f=s->distance-(float)d;a=ring_tap(s->ring,d);
    return a+f*(ring_tap(s->ring,d+1u)-a);
}
FROST_LARGE_ONLY static void ring_write(FrostModState *s,float v)
{
    FrostModulation *m=s->ring;
    m->line.samples[m->position]=frost_rail(v,4.0f);
    if(++m->position==FROST_MOD_SAMPLES)m->position=0;
    if(m->valid<FROST_MOD_SAMPLES)++m->valid;
}
static float bbd_filter(FrostModState *s,float v,float hz)
{float a=frost_onepole(hz);return frost_lp(&s->lp[1],frost_lp(&s->lp[0],v,a),a);}
#define MS(x) ((x)*FROST_KHZ)
#include "../../engine/overlay_far_off.h"
/* CE-2-style BBD chorus: triangle LFO, ~5.5 ms centre swept up to +/-3.5 ms
 * by DEPTH, two-pole ~6.5 kHz BBD/reconstruction roll-off, dry/wet
 * mono sum set by MIX (50: the CE-2 mono output). INSTR BASS: the chorus (dry and
 * wet) takes the highs above a 120 Hz split and the lows are added back clean; the split
 * state lives in fb, which this model does not otherwise use (frost_modstate_reset clears it). */
FROST_HOT FROST_NOINLINE FROST_LARGE_ONLY float frost_ce2_sample(FrostModState *s,float x,const float *p)
{
    const unsigned bass=frost_bass_on(p[3]);
    float wet=bbd_filter(s,ring_read(s,MS(5.5f+3.5f*p[1]*0.01f*frost_triangle01(s->phase))),6500.0f),out;
    if(bass)x=frost_bass_split(&s->fb,x,frost_onepole(120.0f));
    /* MIX: 0 dry at unity, 100 wet only, 50 equal parts (stored presets without
     * MIX load it). Level kept along the knob: dry and delayed signal add in
     * power, not in amplitude, so equal parts are 0.73 each. Until 2026-12-11
     * they were 0.55, about 2.5 dB under the bypassed signal (user report). */
    const float m=p[2]*0.01f;
    ring_write(s,x);s->phase=frost_phase_advance(s->phase,p[0]);
    out=(1.0f-m)*(1.0f+0.92f*m)*x+m*(1.92f-0.92f*m)*wet;
    return bass?s->fb+out:out;
}
#include "../../engine/overlay_far_on.h"
/* Block forms of ring_read, ring_write and bbd_filter (2026-12-15): the same arithmetic on a cursor kept
 * in locals and inlined in each module's block loop, so a sample costs no far call to the LARGE ring
 * helpers and no state reload. The per-sample entries are one-sample blocks (bit-identical). */
typedef struct { float *line;unsigned pos,valid;float distance,lp0,lp1; } FrostModCursor;
#define MOD_AI static inline __attribute__((always_inline))
MOD_AI void mod_cursor_load(FrostModCursor *c,const FrostModState *s)
{const FrostModulation *m=s->ring;c->line=s->ring->line.samples;c->pos=m->position;c->valid=m->valid;c->distance=s->distance;c->lp0=s->lp[0];c->lp1=s->lp[1];}
MOD_AI void mod_cursor_store(const FrostModCursor *c,FrostModState *s)
{FrostModulation *m=s->ring;m->position=c->pos;m->valid=c->valid;s->distance=c->distance;s->lp[0]=c->lp0;s->lp[1]=c->lp1;}
MOD_AI float mod_tap(const FrostModCursor *c,unsigned d)
{
    unsigned i;if(d>c->valid || d>=FROST_MOD_SAMPLES)return 0.0f;
    i=c->pos>=d?c->pos-d:c->pos+FROST_MOD_SAMPLES-d;return c->line[i];
}
MOD_AI float mod_read(FrostModCursor *c,float desired)
{
    unsigned d;float f,a;
    desired=frost_clampf(desired,1.0f,(float)(FROST_MOD_SAMPLES-3u));
    if(c->distance==0.0f)c->distance=desired;
    else if(desired>c->distance+0.5f)c->distance+=0.5f;
    else if(desired<c->distance-0.5f)c->distance-=0.5f;
    else c->distance=desired;
    d=(unsigned)c->distance;f=c->distance-(float)d;a=mod_tap(c,d);
    return a+f*(mod_tap(c,d+1u)-a);
}
MOD_AI void mod_write(FrostModCursor *c,float v)
{
    c->line[c->pos]=frost_rail(v,4.0f);
    if(++c->pos==FROST_MOD_SAMPLES)c->pos=0;
    if(c->valid<FROST_MOD_SAMPLES)++c->valid;
}
MOD_AI float mod_bbd(FrostModCursor *c,float v,float a){return frost_lp(&c->lp1,frost_lp(&c->lp0,v,a),a);}
/* Electric Mistress-style flanger: slow triangle LFO, RANGE sets the sweep
 * extent (0.35..6.85 ms), COLOR positive regeneration up to 0.85, darker
 * SAD1024-like wet roll-off, fixed blend. FILTER MATRIX stops the LFO and
 * RANGE becomes the manual comb position. INSTR BASS: only the highs above a
 * 150 Hz split go through the flanger; the lows pass clean (their one-pole
 * state lives in rise, which this model does not otherwise use). */
FROST_HOT FROST_NOINLINE FROST_OVL(mistress) void frost_mistress_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostModState *s=(FrostModState *)state;FrostModCursor c;unsigned i;
    const float range=p[1]*0.01f,sweep_range=6.5f*range,color=0.85f*p[2]*0.01f,rate=p[0],a=frost_onepole(5500.0f);
    const int matrix=p[3]>0.5f;const unsigned bass=frost_bass_on(p[4]);
    const float gx=bass?frost_onepole(150.0f):0.0f;float phase=s->phase,blp=s->rise;
    (void)p_start;mod_cursor_load(&c,s);
    for(i=0;i<n;++i){
        const float xi=x[i],sweep=matrix?1.0f:0.5f+0.5f*frost_triangle01(phase);
        float wet=mod_bbd(&c,mod_read(&c,MS(0.35f+sweep_range*sweep)),a),in=xi;
        if(bass)in=frost_bass_split(&blp,xi,gx);
        mod_write(&c,in+color*wet);
        if(!matrix)phase=frost_phase_advance(phase,rate);
        out[i]=bass?blp+0.5f*(in+wet):0.5f*(xi+wet);
    }
    s->phase=phase;mod_cursor_store(&c,s);
    if(bass)s->rise=blp;
}
FROST_HOT FROST_NOINLINE FROST_OVL(mistress) float frost_mistress_sample(FrostModState *s,float x,const float *p)
{float y;frost_mistress_block(s,&x,&y,1u,p,0);return y;}
/* M117-style flanger: MANUAL sets the centre delay (0.25..5.75 ms), WIDTH the
 * LFO excursion (up to +/-4 ms, floor 0.1 ms), SPEED the triangle rate, REGEN
 * positive regeneration up to 0.92 for the pronounced jet sweep; brighter
 * (MN3207-like ~9 kHz) wet path, fixed blend. INSTR BASS: as MISTRESS, only
 * the highs above a 150 Hz split are flanged. */
FROST_HOT FROST_NOINLINE FROST_OVL(m117) void frost_m117_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostModState *s=(FrostModState *)state;FrostModCursor c;unsigned i;
    const float centre=0.25f+5.5f*p[0]*0.01f,width=4.0f*p[1]*0.01f,regen=0.92f*p[3]*0.01f,rate=p[2],a=frost_onepole(9000.0f);
    const unsigned bass=frost_bass_on(p[4]);const float gx=bass?frost_onepole(150.0f):0.0f;
    float phase=s->phase,blp=s->rise;
    (void)p_start;mod_cursor_load(&c,s);
    for(i=0;i<n;++i){
        const float xi=x[i],d=centre+width*frost_triangle01(phase);
        float wet=mod_bbd(&c,mod_read(&c,MS(d<0.1f?0.1f:d)),a),in=xi;
        if(bass)in=frost_bass_split(&blp,xi,gx);
        mod_write(&c,in+regen*wet);
        phase=frost_phase_advance(phase,rate);
        out[i]=bass?blp+0.5f*(in+wet):0.5f*(xi+wet);
    }
    s->phase=phase;mod_cursor_store(&c,s);
    if(bass)s->rise=blp;
}
FROST_HOT FROST_NOINLINE FROST_OVL(m117) float frost_m117_sample(FrostModState *s,float x,const float *p)
{float y;frost_m117_block(s,&x,&y,1u,p,0);return y;}
/* VB-2-style BBD vibrato: wet-only pitch modulation around 3 ms (+/-2.5 ms at
 * DEPTH 100, sine LFO). RISE: after the block is engaged, depth and rate ramp
 * from zero (rate from 30%) to the set values over RISE ms; disengaging
 * resets the ramp. The kernel keeps running while bypassed (KEEP policy), so
 * the delay line is warm, as the original passes signal through its BBD.
 * MODE UNLATCH is a controller footswitch mode: the block is enabled only
 * while the footswitch is held (see docs). INSTR BASS: below a 150 Hz split
 * the output reads the line at the fixed 3 ms centre instead of the swept
 * tap, so the low notes keep their pitch (one-pole state in fb, unused here). */
/* The RISE step's divide runs once a block (it was once a sample), and the sine is inlined. */
FROST_HOT FROST_NOINLINE FROST_OVL(vb2) void frost_vb2_block(void *state,const float *x,float *out,unsigned n,const float *p,const float *p_start)
{
    FrostModState *s=(FrostModState *)state;FrostModCursor c;unsigned i;
    const int engaged=p[FROST_PARAMETERS]>0.5f;
    const float step=engaged?1.0f/(p[2]*FROST_KHZ):0.0f,amount=p[1]*0.01f,rate=p[0],a=frost_onepole(7500.0f);
    const unsigned bass=frost_bass_on(p[4]);const float gx=bass?frost_onepole(150.0f):0.0f;
    float phase=s->phase,rise=s->rise,bl=s->fb;
    (void)p_start;mod_cursor_load(&c,s);
    for(i=0;i<n;++i){
        float wet,depth;
        if(engaged){rise+=step;if(rise>1.0f)rise=1.0f;}
        else rise=0.0f;
        depth=amount*rise;
        wet=mod_bbd(&c,mod_read(&c,MS(3.0f+2.5f*depth*frost_sin01_inl(phase))),a);
        if(bass){   /* lows of the fixed 3 ms tap, highs of the swept one: wet + LP(fixed - wet) */
            const float t0=mod_tap(&c,144u),fixed=t0+0.0f*(mod_tap(&c,145u)-t0);
            bl+=gx*((fixed-wet)-bl);wet+=bl;
        }
        mod_write(&c,x[i]);phase=frost_phase_advance(phase,rate*(0.3f+0.7f*rise));
        out[i]=wet;
    }
    s->phase=phase;s->rise=rise;mod_cursor_store(&c,s);
    if(bass)s->fb=bl;
}
FROST_HOT FROST_NOINLINE FROST_OVL(vb2) float frost_vb2_sample(FrostModState *s,float x,const float *p)
{float y;frost_vb2_block(s,&x,&y,1u,p,0);return y;}
#undef MOD_AI
#include "../../engine/overlay_far_off.h"
