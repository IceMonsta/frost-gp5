/* FREQOUT: controlled harmonic feedback (see freqout.h). */
#include "freqout.h"
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define FO_HYST 0.004f        /* detector hysteresis */
#define FO_PMIN 46            /* 1050 Hz */
#define FO_PMAX 697           /* 69 Hz */
#define FO_NOTE 0.0045f       /* note on above this envelope */
#define FO_PICK 0.015f        /* a fresh pick: envelope above this and 2.1 x the slow one */
#define FO_DAMP 0.085f        /* SVF damping: Q about 11.8 */
#define FO_LOCK 0.2f          /* soft PLL gain a cycle */

static inline __attribute__((always_inline)) float fo_flush(float v){return (v<1e-20f && v>-1e-20f)?0.0f:v;}
/* sin(2 pi phase), phase in [0, 1): the frost_sin01 polynomial, inline. */
static inline __attribute__((always_inline)) float fo_sin01(float phase)
{
    float t=phase<0.25f?4.0f*phase:phase<0.75f?2.0f-4.0f*phase:4.0f*phase-4.0f,t2=t*t;
    return t*(1.57079633f+t2*(-0.64596409f+t2*(0.07969262f+t2*(-0.00468175f+t2*0.00015957f))));
}

void frost_freqout_reset(FrostFreqout *s)
{
    s->lp1=s->lp2=s->hp1=0.0f;s->since_zc=0;s->last_period=0;s->prev_pos=0;
    s->f0=110.0f;s->harm=2.0f;s->osc_phase=0.0f;s->osc_inc=0.0f;s->svf_f=0.0f;s->svf_bp=s->svf_lp=0.0f;
    s->env_fast=s->env_slow=0.0f;s->onset=0.0f;s->sus=0.0f;s->count=0u;
}

FROST_HOT FROST_NOINLINE FROST_OVL(freqout) void frost_freqout_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostFreqout *s=(FrostFreqout *)state;unsigned i;
    const float g=frost_clampf(p[0]*0.01f,0.0f,1.0f),
        drive=1.0f+2.0f*g,ceil=0.5f*g,
        t=frost_clampf(p[1]*0.01f,0.0f,1.0f),
        onset_sec=0.04f+1.76f*t*(0.35f+0.65f*t),            /* 40 ms .. 1.8 s, 40 -> about 0.47 s */
        up=1.0f/(onset_sec*FROST_FS),dn=2.5f*up;
    const int type=p[2]>=5.5f?6:p[2]>=4.5f?5:p[2]>=3.5f?4:p[2]>=2.5f?3:p[2]>=1.5f?2:p[2]>=0.5f?1:0;
    const int dry=p[3]<0.5f;
    const float a_lp=frost_onepole(520.0f),a_hp=frost_onepole(65.0f),
        a_att=frost_onepole(180.0f),a_rel=frost_onepole(14.0f),a_slow=frost_onepole(6.0f),
        a_up=frost_onepole(35.0f),a_dn=frost_onepole(3.2f);
    float lp1=s->lp1,lp2=s->lp2,hp1=s->hp1,f0=s->f0,harm=s->harm,ph=s->osc_phase,inc=s->osc_inc,
        sf=s->svf_f,bp=s->svf_bp,lp=s->svf_lp,ef=s->env_fast,es=s->env_slow,on=s->onset,sus=s->sus;
    int32_t since=s->since_zc,last=s->last_period,pos=s->prev_pos;uint32_t cnt=s->count;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i],ax=xi<0.0f?-xi:xi;
        float det;int32_t now;
        /* note and pick */
        ef+=(ax>ef?a_att:a_rel)*(ax-ef);
        es+=a_slow*(ef-es);
        if(ef>FO_PICK && ef>2.1f*es)on*=0.85f;            /* a new pick restarts the swell */
        /* fundamental: band-pass, zero crossings with hysteresis */
        lp1+=a_lp*(xi-lp1);lp2+=a_lp*(lp1-lp2);hp1+=a_hp*(lp2-hp1);det=lp2-hp1;
        if(since<4096)++since;
        now=pos?(det>-FO_HYST):(det>FO_HYST);
        if(now && !pos){
            if(since>=FO_PMIN && since<=FO_PMAX){
                int32_t d=since-last;if(d<0)d=-d;
                if(last>0 && d*7<last){
                    float fh,w,err;
                    f0+=0.35f*(FROST_FS/(float)since-f0);    /* the one divide, once a cycle */
                    if(type==0)harm=0.5f;else if(type==1)harm=1.0f;else if(type==2)harm=2.0f;
                    else if(type==3)harm=3.0f;else if(type==4)harm=5.0f;
                    else if(type==5)harm=f0<150.0f?2.0f:ef>0.08f?3.0f:1.0f;                       /* NAT LOW */
                    else harm=on<0.35f?2.0f:(on>0.75f && f0<320.0f)?5.0f:3.0f;                     /* NAT HI */
                    fh=frost_clampf(f0*harm,40.0f,3600.0f);
                    inc=fh*(1.0f/FROST_FS);
                    w=FROST_PI*inc;sf=2.0f*w*(1.0f-0.16666667f*w*w);   /* 2 sin(pi f / fs) */
                    /* soft PLL: the harmonic's phase toward 0 at the fundamental's crossing (mod 1/2 for SUB) */
                    if(harm<1.0f){float q=ph<0.5f?ph:ph-0.5f;err=q<0.25f?-q:0.5f-q;}
                    else err=ph<0.5f?-ph:1.0f-ph;
                    ph+=FO_LOCK*err;if(ph<0.0f)ph+=1.0f;else if(ph>=1.0f)ph-=1.0f;
                }
                last=since;
            }
            since=0;
        }
        pos=now;
        /* swell and sustain */
        if(ef>FO_NOTE){on+=up;if(on>1.0f)on=1.0f;sus+=a_up*(1.0f-sus);}
        else{on-=dn;if(on<0.0f)on=0.0f;sus-=a_dn*sus;}
        /* the harmonic */
        ph+=inc;if(ph>=1.0f)ph-=1.0f;
        if(sus<=0.0001f || g<=0.0f){bp=lp=0.0f;y[i]=dry?xi:0.0f;}
        else{
            float hp,v,out,sw=on*on*(3.0f-2.0f*on);
            lp+=sf*bp;hp=xi-lp-FO_DAMP*bp;bp+=sf*hp;
            v=(0.45f*bp+0.22f*fo_sin01(ph))*drive;
            v=frost_clampf(v,-1.5f,1.5f);v=v-0.14814815f*v*v*v;   /* cubic soft clip, 1 at 1.5 */
            if(dry){   /* 2026-12-19 (Discord, clipping): the harmonic gets the headroom the guitar leaves, ~2 x its envelope */
                /* 2026-12-19 (issue #69): and never more than this sample leaves, since the envelope lags a transient */
                float room=0.98f-2.0f*ef,now_room=0.98f-ax;room=now_room<room?now_room:room;room=room<0.0f?0.0f:room;
                out=sw*sus*(ceil<room?ceil:room)*v;y[i]=xi+out;
            }else{out=sw*sus*ceil*v;y[i]=out;}
        }
        if(!((++cnt)&63u)){lp1=fo_flush(lp1);lp2=fo_flush(lp2);hp1=fo_flush(hp1);ef=fo_flush(ef);es=fo_flush(es);sus=fo_flush(sus);bp=fo_flush(bp);lp=fo_flush(lp);}
    }
    s->lp1=lp1;s->lp2=lp2;s->hp1=hp1;s->f0=f0;s->harm=harm;s->osc_phase=ph;s->osc_inc=inc;
    s->svf_f=sf;s->svf_bp=bp;s->svf_lp=lp;s->env_fast=ef;s->env_slow=es;s->onset=on;s->sus=sus;
    s->since_zc=since;s->last_period=last;s->prev_pos=pos;s->count=cnt;
}
FROST_HOT FROST_NOINLINE FROST_OVL(freqout) float frost_freqout_sample(FrostFreqout *s,float x,const float *p)
{float y;frost_freqout_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
