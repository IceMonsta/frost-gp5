#include "glitch.h"
#include <string.h>
#include "../common/frost_dsp.h"
#include "../../engine/hot_code.h"
#include "../../engine/overlay_far_on.h"

#define GL_LEN FROST_MOD_PCM        /* 2,304 half-rate samples: not a power of two, wrapped by compare */
#define GL_EDGE (1.0f/144.0f)       /* HOLD on / off: 3 ms */
typedef char GlSizeFits[(2160u<=GL_LEN)?1:-1];   /* 90 ms */

/* Nothing is cleared: only samples recorded after the reset are ever read. */
void frost_glitch_reset(FrostGlitch *s)
{FrostModulation *r=s->ring;memset(s,0,sizeof(*s));s->ring=r;if(r){r->position=r->valid=0;}}

FROST_HOT FROST_NOINLINE FROST_OVL(glitch) void frost_glitch_block(void *state,const float *x,float *y,unsigned n,const float *p,const float *p_start)
{
    FrostGlitch *s=(FrostGlitch *)state;int16_t *b=s->ring->line.pcm;unsigned i;
    const unsigned hold=p[0]>=0.5f;
    const unsigned size=(unsigned)(FROST_HALF_KHZ*frost_clampf(p[1],8.0f,90.0f)+0.5f);   /* SIZE in half-rate samples */
    const float v=frost_clampf(p[2],0.0f,100.0f),
        step=0.5f*(v<48.0f?frost_exp2((v-48.0f)*(1.0f/48.0f)):v>52.0f?frost_exp2((v-52.0f)*(1.0f/48.0f)):1.0f),   /* PITCH */
        mix=frost_clampf(p[4],0.0f,100.0f)*0.01f,
        ramp=1.0f/(size<288u?0.25f*(float)size:72.0f);                             /* the window's edges */
    const int move=(int)(frost_clampf(p[3],0.0f,100.0f)*0.0025f*(float)size);        /* SLIP, a pass */
    float x1=s->x1,pos=s->pos,g=s->g;
    int off=s->off,dir=s->dir;
    unsigned w=s->w,ph=s->ph,fill=s->fill,end=s->end,frozen=s->frozen,armed=s->armed|!hold,on=hold&&armed;
    (void)p_start;
    for(i=0;i<n;++i){
        const float xi=x[i];
        if(frozen){
            if(on){g+=GL_EDGE;if(g>1.0f)g=1.0f;}
            else{g-=GL_EDGE;if(g<=0.0f){g=0.0f;frozen=0u;fill=0u;ph=0u;}}   /* a gap in the recording: start anew */
        }
        if(!frozen){
            if(ph){
                int32_t q=(int32_t)(0.5f*(x1+xi)*8192.0f);
#if defined(GP5_FIRMWARE) && defined(__ARM_ARCH)
                __asm__("ssat %0, #16, %1":"=r"(q):"r"(q));
#else
                if(q>32767)q=32767;if(q< -32768)q=-32768;
#endif
                b[w]=(int16_t)q;w=w+1u==GL_LEN?0u:w+1u;if(fill<GL_LEN)++fill;ph=0u;
            }else{x1=xi;ph=1u;}
            if(on && fill>=size){frozen=1u;end=w;pos=0.0f;off=0;dir=1;}
            y[i]=xi;continue;
        }
        {
            const unsigned len=size<fill?size:fill;const float flen=(float)len;
            const int room=(int)(fill-len);
            float f,a,c,edge;int at,j,next;
            if(pos>=flen)pos=0.0f;   /* SIZE turned down */
            if(off>room)off=room;
            j=(int)pos;f=pos-(float)j;
            next=j+1<(int)len?j+1:0;
            at=(int)end-(int)len-off;if(at<0)at+=(int)GL_LEN;   /* off + len <= fill <= GL_LEN */
            j+=at;if(j>=(int)GL_LEN)j-=(int)GL_LEN;
            next+=at;if(next>=(int)GL_LEN)next-=(int)GL_LEN;
            a=frost_unpcm16(b[j]);c=frost_unpcm16(b[next]);a+=f*(c-a);
            edge=pos<flen-pos?pos:flen-pos;edge*=ramp;if(edge>1.0f)edge=1.0f;
            y[i]=xi+g*mix*(a*edge-xi);
            pos+=step;
            if(pos>=flen){
                pos-=flen;
                if(move){
                    off+=dir*move;
                    if(off>=room){off=room;dir=-1;}
                    if(off<=0){off=0;dir=1;}
                }
            }
        }
    }
    s->x1=x1;s->pos=pos;s->g=g;s->off=off;s->dir=dir;
    s->w=w;s->ph=ph;s->fill=fill;s->end=end;s->frozen=frozen;s->armed=armed;
}
FROST_HOT FROST_NOINLINE FROST_OVL(glitch) float frost_glitch_sample(FrostGlitch *s,float x,const float *p)
{float y;frost_glitch_block(s,&x,&y,1u,p,0);return y;}
#include "../../engine/overlay_far_off.h"
