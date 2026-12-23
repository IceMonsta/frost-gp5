#include "ricochet.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

static inline __attribute__((always_inline)) float rc_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
#define RC_MASK 2047u
#define RC_XF_LEN 192u
#define RC_XF_INV 0.00520833333f

static inline __attribute__((always_inline)) float rc_read(const int16_t *buf, unsigned wr, float delay)
{
    float pos=(float)wr-delay, frac, a, b;
    int i0;
    if(pos<0.0f)pos+=2048.0f; else if(pos>=2048.0f)pos-=2048.0f;
    i0=(int)pos; frac=pos-(float)i0;
    a=frost_unpcm16(buf[i0]);
    if(i0==(int)wr)return a;   /* at the write head: never interpolate into the oldest slot */
    b=frost_unpcm16(buf[(i0+1u)&RC_MASK]);
    return a*(1.0f-frac)+b*frac;
}

void frost_ricochet_reset(FrostRicochet *s)
{
    int16_t *buf=s->buf; unsigned i;
    s->wr=0u; s->delay=0.0f;
    s->lr=0.0f; s->ratio=1.0f;
    s->glide_start_lr=0.0f; s->glide_end_lr=0.0f; s->glide_end_ratio=1.0f;
    s->glide_pos=0u; s->glide_len=0u; s->glide_active=0;
    s->wet=0.0f; s->xf_start=0.0f; s->xf_target=0.0f; s->xf_pos=0u; s->xf_active=0;
    s->hold_prev=0; s->pending_xf_out=0; s->armed=0;
    if(buf)for(i=0;i<2048u;++i)buf[i]=0;
}

FROST_HOT FROST_NOINLINE FROST_OVL(ricochet) void frost_ricochet_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostRicochet *s=(FrostRicochet *)state; unsigned i;
    int hold, idx;
    float mix=frost_clampf(p[3],0.0f,100.0f)*0.01f, semi, target_lr;
    float rise_ms=frost_clampf(p[1],20.0f,1500.0f), fall_ms=frost_clampf(p[2],20.0f,1500.0f);
    unsigned rise_len=(unsigned)(rise_ms*FROST_KHZ+0.5f), fall_len=(unsigned)(fall_ms*FROST_KHZ+0.5f);
    int16_t *buf=s->buf;
    unsigned wr=s->wr, g_pos=s->glide_pos, g_len=s->glide_len, xf_pos=s->xf_pos;
    float delay=s->delay, lr=s->lr, ratio=s->ratio;
    float g_start=s->glide_start_lr, g_end=s->glide_end_lr, g_end_ratio=s->glide_end_ratio;
    float wet=s->wet, xf_start=s->xf_start, xf_target=s->xf_target;
    int g_active=s->glide_active, xf_active=s->xf_active, hold_prev=s->hold_prev, pending=s->pending_xf_out;
    float glide_step=0.0f, glide_mult=1.0f, xf_step=0.0f;
    (void)p_start;
    if(p[4]<=0.5f)s->armed=1;
    hold=p[4]>0.5f && s->armed;
    if(!buf){for(i=0;i<n;++i)y[i]=x[i]; s->hold_prev=hold; return;}
    if(rise_len==0u)rise_len=1u; if(fall_len==0u)fall_len=1u;
    idx=(int)(p[0]+0.5f); if(idx<0)idx=0; if(idx>4)idx=4;
    switch(idx){
        case 0: semi=-24.0f; break;
        case 1: semi=-12.0f; break;
        case 2: semi=-7.0f; break;
        case 3: semi=12.0f; break;
        default: semi=24.0f; break;
    }
    target_lr=semi*(1.0f/12.0f);
    /* Hold edge (seen once, at block entry): start the glide. The fall
     * glide runs first; its crossfade to dry starts when it lands. */
    if(hold!=hold_prev){
        g_start=lr; g_pos=0u; g_active=1;
        if(hold){
            g_end=target_lr; g_len=rise_len; pending=0;
            if(wet<1.0f){xf_active=1; xf_start=wet; xf_target=1.0f; xf_pos=0u;}
        }else{
            g_end=0.0f; g_len=fall_len; pending=1;
        }
        g_end_ratio=frost_exp2(g_end);
        hold_prev=hold;
    }else if(hold && target_lr!=g_end){
        /* INTERVAL moved while held: glide from here to the new target. */
        g_start=lr; g_end=target_lr; g_len=rise_len; g_pos=0u; g_active=1;
        g_end_ratio=frost_exp2(g_end);
    }
    /* Per-block coefficients: functions of stored glide endpoints/length
     * and of p only, so a 1-sample block recomputes the identical bits. */
    if(g_active && g_len>0u){glide_step=(g_end-g_start)/(float)g_len; glide_mult=frost_exp2(glide_step);}
    if(xf_active)xf_step=(xf_target-xf_start)*RC_XF_INV;
    for(i=0;i<n;++i){
        float xi=x[i], pitch, yv, d1, ph, w0, w1, t0, t1;
        buf[wr]=frost_pcm16(xi);
        if(g_active){
            ++g_pos;
            if(g_pos>=g_len){
                lr=g_end; ratio=g_end_ratio; g_active=0; g_pos=0u;
                if(pending){
                    pending=0;
                    if(wet>0.0f){xf_active=1; xf_start=wet; xf_target=0.0f; xf_pos=0u; xf_step=(xf_target-xf_start)*RC_XF_INV;}
                }
            }else{
                lr=g_start+glide_step*(float)g_pos;
                ratio*=glide_mult;
            }
        }
        delay+=1.0f-ratio;
        if(delay<0.0f)delay+=2048.0f; else if(delay>=2048.0f)delay-=2048.0f;
        if(xf_active){
            ++xf_pos;
            if(xf_pos>=RC_XF_LEN){wet=xf_target; xf_active=0; xf_pos=0u; xf_step=0.0f;}
            else wet=xf_start+xf_step*(float)xf_pos;
        }
        d1=delay+1024.0f; if(d1>=2048.0f)d1-=2048.0f;
        t0=rc_read(buf,wr,delay); t1=rc_read(buf,wr,d1);
        ph=delay*0.0009765625f;
        if(ph<1.0f){w0=ph; w1=1.0f-ph;}else{w0=2.0f-ph; w1=ph-1.0f;}
        pitch=w0*t0+w1*t1;
        if(wet<=0.0f)yv=xi;
        else if(wet>=1.0f && mix>=1.0f)yv=pitch;
        else{float effected=(1.0f-mix)*xi+mix*pitch; yv=(1.0f-wet)*xi+wet*effected;}
        y[i]=yv;
        wr=(wr+1u)&RC_MASK;
    }
    s->wr=wr; s->delay=delay; s->lr=rc_flush(lr); s->ratio=ratio;
    s->glide_start_lr=g_start; s->glide_end_lr=g_end; s->glide_end_ratio=g_end_ratio;
    s->glide_pos=g_pos; s->glide_len=g_len; s->glide_active=g_active;
    s->wet=wet; s->xf_start=xf_start; s->xf_target=xf_target; s->xf_pos=xf_pos; s->xf_active=xf_active;
    s->hold_prev=hold_prev; s->pending_xf_out=pending;
}
FROST_HOT FROST_NOINLINE FROST_OVL(ricochet) float frost_ricochet_sample(FrostRicochet *s,float x,const float *p)
{float y;frost_ricochet_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
