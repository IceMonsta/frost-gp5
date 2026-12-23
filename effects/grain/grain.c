/* GRAIN: a granular delay for the Frost GP-5, written for this firmware (see grain.h). */
#include "grain.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"
#define GR_LEN FROST_DELAY_WORDS     /* ring words: 22,088 */
#define GR_FB_MAX 0.9f
#define GR_LIMIT 3.9f                /* the ring holds +/-4.0 */

static inline __attribute__((always_inline)) uint32_t gr_next(uint32_t r){return r*1664525u+1013904223u;}
/* The recording path stays inside the ring's +/-4.0 (feedback at most 0.9 under the windows rarely gets near). */
static inline __attribute__((always_inline)) float gr_limit(float x){return x>GR_LIMIT?GR_LIMIT:x<-GR_LIMIT?-GR_LIMIT:x;}
/* Linear read at fractional distance d (2 <= d <= valid - 2) behind the write position. */
static inline __attribute__((always_inline)) float gr_read(const FrostDelay *m,float d)
{
    const unsigned n=(unsigned)d;const float f=d-(float)n;
    unsigned i=m->position>=n?m->position-n:m->position+GR_LEN-n,j=i?i-1u:GR_LEN-1u;
    {const float a=frost_unpcm16(m->line.pcm[i]),b=frost_unpcm16(m->line.pcm[j]);return a+f*(b-a);}
}
/* Inlined both into the reset and into the block (a QUALITY change), so the module calls nothing outside itself. */
static inline __attribute__((always_inline)) void gr_restart(FrostGrain *s)
{
    FrostDelay *r=s->ring;unsigned k;
    s->rng=0x2545F491u;s->clock=0;s->next=0;s->q=0;s->wet=0.0f;
    for(k=0;k<FROST_GRAIN_VOICES;++k){s->d[k]=2.0f;s->speed[k]=1.0f;s->t[k]=s->dt[k]=0.0f;}
    if(r){r->position=r->valid=0;frost_dr_reset(&r->rate);}   /* no clear: reads stay below valid */
}
/* Cold, linked at the tail of dsp-data flash: resident DSP flash is nearly full (AGENTS.md). */
FROST_XCODE_TAIL_APPEND FROST_COLD void frost_grain_reset(FrostGrain *s){gr_restart(s);}
/* Knob values for one call, at the core rate. */
typedef struct {float time,spray,rev,fb,norm,step;unsigned len,gap,density,pitch;} GrainK;
/* One core step: record, start a grain when due, sum the grains. */
static inline __attribute__((always_inline)) float gr_step(FrostGrain *s,FrostDelay *m,float u,const GrainK *k)
{
    unsigned v;float sum=0.0f;
    m->line.pcm[m->position]=frost_pcm16(gr_limit(u+k->fb*s->wet));
    if(++m->position==GR_LEN)m->position=0;if(m->valid<GR_LEN)++m->valid;
    if(!s->clock){   /* a new grain */
        const unsigned g=s->next;float speed,d0,lo,hi,span;
        uint32_t r=gr_next(s->rng);
        speed=k->pitch==0u?0.5f:k->pitch==1u?1.0f:k->pitch==2u?2.0f:((r>>30)==0u?0.5f:(r>>30)==1u?2.0f:1.0f);
        r=gr_next(r);if((float)(r>>8)*(1.0f/16777216.0f)<k->rev)speed=-speed;
        r=gr_next(r);d0=k->time*(1.0f+k->spray*(float)(r>>8)*(1.0f/16777216.0f));
        s->rng=r;
        span=(1.0f-speed)*(float)k->len;   /* how far the distance moves over the grain */
        lo=span<0.0f?2.0f-span:2.0f;
        hi=(float)(m->valid<GR_LEN?m->valid:GR_LEN)-3.0f-(span>0.0f?span:0.0f);
        if(d0<lo)d0=lo;
        if(d0<=hi){   /* not yet recorded that far back: no grain (the delay starts after TIME, as a delay should) */s->d[g]=d0;s->speed[g]=speed;s->t[g]=0.0f;s->dt[g]=k->step;}
        s->next=g+1u>=k->density?0u:g+1u;s->clock=k->gap;
    }
    --s->clock;
    for(v=0;v<FROST_GRAIN_VOICES;++v){
        if(s->dt[v]>0.0f){
            const float t=s->t[v],w=4.0f*t*(1.0f-t);
            sum+=w*gr_read(m,s->d[v]);
            s->d[v]+=1.0f-s->speed[v];
            if((s->t[v]=t+s->dt[v])>=1.0f)s->dt[v]=0.0f;
        }
    }
    s->wet=sum*k->norm;
    return s->wet;
}
FROST_HOT FROST_NOINLINE FROST_OVL(grain) void frost_grain_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostGrain *s=(FrostGrain *)state;FrostDelay *m=s->ring;unsigned i;GrainK k;
    const unsigned hq=p[7]>=0.5f;
    const float fs=hq?FROST_FS:0.5f*FROST_FS,mix=frost_clampf(p[8],0.0f,100.0f)*0.01f;
    (void)p_start;
    if(!m){for(i=0;i<n;++i)y[i]=x[i]*(1.0f-mix);return;}
    if(s->q!=hq+1u){gr_restart(s);s->q=hq+1u;}   /* QUALITY changed: the ring's time base changed */
    k.time=frost_clampf(p[0],20.0f,hq?440.0f:918.0f)*0.001f*fs;
    k.len=(unsigned)(frost_clampf(p[1],20.0f,200.0f)*0.001f*fs);
    k.density=p[2]<0.5f?1u:p[2]<1.5f?2u:3u;
    k.gap=k.len/k.density;
    k.step=1.0f/(float)k.len;   /* once a call */
    k.pitch=p[3]<0.5f?0u:p[3]<1.5f?1u:p[3]<2.5f?2u:3u;
    k.rev=frost_clampf(p[4],0.0f,100.0f)*0.01f;
    k.spray=frost_clampf(p[5],0.0f,100.0f)*0.01f;
    k.fb=frost_clampf(p[6],0.0f,100.0f)*(GR_FB_MAX/100.0f);
    k.norm=k.density==1u?1.0f:k.density==2u?0.75f:0.5f;   /* overlapping parabolic windows: about unity */
    if(hq){
        for(i=0;i<n;++i){const float xi=x[i];y[i]=xi+mix*(gr_step(s,m,xi,&k)-xi);}
    }else{
        for(i=0;i<n;++i){
            const float xi=x[i];float u=0.0f,w=s->wet;unsigned odd=frost_dr_in(&m->rate,xi,&u);
            if(odd)w=gr_step(s,m,u,&k);
            w=frost_dr_out(m->rate.a,w,odd);
            y[i]=xi+mix*(w-xi);
        }
    }
}
FROST_HOT FROST_NOINLINE FROST_OVL(grain) float frost_grain_sample(FrostGrain *s,float x,const float *p)
{float y;frost_grain_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
