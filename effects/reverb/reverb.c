#include "reverb.h"
#include "../../engine/hot_code.h"
#include "voicing.h"
FROST_HOT_TABLE const unsigned frost_reverb_lengths[FROST_REVERB_LINES]={1009u,1153u,1289u,1423u,149u,211u};
FROST_HOT static float reverb_limit(float x)
{return x>16.0f?16.0f:x< -16.0f?-16.0f:x;}
void frost_reverb_reset(FrostReverb *s)
{
    unsigned i;
    for(i=0;i<FROST_REVERB_LINES;++i)s->position[i]=s->valid[i]=0;
    for(i=0;i<FROST_REVERB_COMBS;++i)s->damped[i]=0.0f;
    if(FROST_REVERB_VOICING){for(i=0;i<6;++i)s->model.z[i]=0.0f;s->model.z[6]=-1.0f;s->model.z[11]=0.0f;s->model.z[12]=1.0f;s->model.z[13]=-1.0f;s->model.z[24]=0.0f;s->model.z[25]=0.0f;s->model.z[26]=0.0f;s->model.z[27]=0.0f;s->model.z[28]=0.0f;s->model.z[29]=0.0f;s->model.z[30]=0.0f;}
}
FROST_HOT static void reverb_write(FrostReverb *s,unsigned line,unsigned offset,float value)
{
    unsigned length=frost_reverb_lengths[line];
    s->samples[offset+s->position[line]]=reverb_limit(value);
    if(++s->position[line]==length)s->position[line]=0;
    if(s->valid[line]<length)++s->valid[line];
}
/* Fractional-delay reads for the modulated FDN taps: delay is in samples
 * (1..length-1), position is the next-write slot, and validity is the count
 * of samples written since reset, so unwritten (poisoned) slots never read. */
FROST_VOICE_INLINE float reverb_read_delay(const float *line,unsigned length,unsigned position,unsigned valid,unsigned delay)
{if(!delay||valid<delay)return 0.0f;return line[position>=delay?position-delay:position+length-delay];}
FROST_VOICE_INLINE float reverb_read_frac(const float *line,unsigned length,unsigned position,unsigned valid,float delay)
{unsigned d=(unsigned)delay;float frac=delay-(float)d;
float a=reverb_read_delay(line,length,position,valid,d);
float b=reverb_read_delay(line,length,position,valid,d+1u);
return a+frac*(b-a);}
#if defined(__arm__) && defined(GP5_FIRMWARE)
/* 27b target: the block form is bitwise equal to this function for every
 * chunk size, including 1 (host test rv_block_matches_sample against the
 * original below); one copy of the network code bounds DSP flash. */
FROST_HOT float frost_reverb_sample(FrostReverb *s,float input,const float *p)
{float y;frost_reverb_block(s,&input,&y,1u,(const float (*)[4])p);return y;}
#else
/* Host QUALITY HQ form of the Hadamard FDN (this body only compiles in
 * voicing builds, as the ARM form above delegates to the block): input
 * diffusers first, then the coupled lines. The two former output
 * allpasses now smear the excitation with alternating gains, tabs 0 and 2
 * read through the gentle modulation, and the output taps alternate in
 * sign, each line's decay being its equal-rate gain g_i. */
FROST_HOT static float reverb_sample_hq(FrostReverb *s,float input,const float *p)
{
    unsigned i,off[FROST_REVERB_LINES],offset=0;
    float dry=input,a=frost_reverb_damp(p[1]),fb[4],f[4],wet;
    for(i=0;i<FROST_REVERB_LINES;++i){off[i]=offset;offset+=frost_reverb_lengths[i];}
    input=frost_reverb_send(s->model.z,input);
    frost_reverb_comb_gains(&s->model.z[6],p[0]);
    {const float ap_gain[2]={0.6f,-0.6f};unsigned j;
    for(j=0;j<2;++j){unsigned ap=4u+j,length=frost_reverb_lengths[ap];
        float d=reverb_read_delay(s->samples+off[ap],length,s->position[ap],s->valid[ap],length);
        float o=d-ap_gain[j]*input;
        reverb_write(s,ap,off[ap],input+ap_gain[j]*o);
        input=o;}}
    {float mod=frost_reverb_mod(&s->model.z[11])*10.0f;
    for(i=0;i<FROST_REVERB_COMBS;++i){
        unsigned length=frost_reverb_lengths[i];float d;
        if(i==0)d=reverb_read_frac(s->samples+off[0],length,s->position[0],s->valid[0],(float)length-12.0f+mod);
        else if(i==2)d=reverb_read_frac(s->samples+off[2],length,s->position[2],s->valid[2],(float)length-12.0f-mod);
        else d=reverb_read_delay(s->samples+off[i],length,s->position[i],s->valid[i],length);
        s->damped[i]+=a*(d-s->damped[i]);
        fb[i]=frost_reverb_bass(&s->model.z[2+i],s->damped[i],1.0f-s->model.z[7+i]);
        f[i]=s->model.z[7+i]*fb[i];
    }}
    frost_reverb_hadamard(f,0.25f*input);
    for(i=0;i<FROST_REVERB_COMBS;++i)reverb_write(s,i,off[i],f[i]);
    wet=0.25f*(fb[0]-fb[1]+fb[2]-fb[3]);
    wet=reverb_limit(wet);
    return dry+p[2]*(wet-dry);
}
#endif
#if FROST_REVERB_VOICING
/* QUALITY HQ block form (full rate). */
FROST_HOT FROST_REVERB_FLOAT_AUDIO static void reverb_block_hq(FrostReverb *s,const float *in,float *out,unsigned n,const float (*p)[4]);
FROST_HOT FROST_REVERB_FLOAT_AUDIO static void reverb_block_half(FrostReverb *s,const float *in,float *out,unsigned n,const float (*p)[4]);
/* QUALITY STD block form (half rate, see below): the FDN runs at 24,000 Hz
 * in the first half of each existing line partition. The diffusers and the
 * send HP stay at full rate; the decimated excitation feeds the network
 * (run with dry = decimated input and level 1, so wet = output - decimated
 * input out), and the full-rate wet is the half-band midpoint
 * (9 (h2+h1) - (h3+h0)) / 16 of the newest four half-rate wet samples.
 * State: z[24] phase, z[25..26] previous full-rate inputs, z[27..29] the
 * last three half-rate wet samples. Any chunking gives the same result. */
/* QUALITY STD block form (half rate, 24,000 Hz): the FDN runs in the first
 * half of each existing line partition; diffusers and send HP stay at full
 * rate. The decimated excitation feeds the network (run with dry =
 * decimated input and level 1, so wet = output - decimated input), and the
 * full-rate wet is the half-band midpoint (9 (h2+h1) - (h3+h0)) / 16 of the
 * newest four half-rate wet samples. State: z[24] phase, z[25..26] previous
 * full-rate inputs, z[27..29] wet history, z[30] the last half wet h0.
 * Per-sample parameters p[k] apply at the decimated samples they belong to,
 * and the comb/half gain caches are updated once per block with the first
 * sample's decay (QUALITY is stepped; DECAY smoothing inside a block is
 * at most ~0.4% and the anchored 0.001 cache step absorbs it). Any chunking
 * gives the same result. */
FROST_HOT FROST_REVERB_FLOAT_AUDIO static void reverb_block_half(FrostReverb *s,const float *in,float *out,unsigned n,const float (*p)[4])
{
    float *line[FROST_REVERB_LINES],damped[FROST_REVERB_COMBS];
    unsigned position[FROST_REVERB_LINES],valid[FROST_REVERB_LINES],i,k,offset=0;
    float x1=s->model.z[25],x2=s->model.z[26],h1=s->model.z[27],h2=s->model.z[28],h3=s->model.z[29],h0=s->model.z[30];
    unsigned ph=s->model.z[24]!=0.0f,fast=!ph && !(n&1u),m=0;
    float xd[FROST_REVERB_CHUNK],od[FROST_REVERB_CHUNK];
    for(i=0;i<FROST_REVERB_LINES;++i){line[i]=s->samples+offset;offset+=frost_reverb_lengths[i];position[i]=s->position[i];valid[i]=s->valid[i];}
    for(i=0;i<FROST_REVERB_COMBS;++i)damped[i]=s->damped[i];
    /* decimate: u = 0.25 x[n-2] + 0.5 x[n-1] + 0.25 x[n] on odd phases */
    if(fast){for(k=0;k<n>>1;++k){xd[k]=0.25f*x1+0.5f*in[2u*k]+0.25f*in[2u*k+1u];x1=in[2u*k+1u];}x2=n>=2u?in[n-2u]:x2;m=n>>1;}
    else{for(i=0;i<n;++i){if(ph)xd[m++]=0.25f*x2+0.5f*x1+0.25f*in[i];x2=x1;x1=in[i];ph^=1u;}}
    if(m){
        /* Gain caches are refreshed per decimated sample below (same call
         * sequence as the per-sample form), so block == sample even while
         * DECAY glides across the anchored 0.001 steps. */
        float gh[4];unsigned ci;
        for(ci=0;ci<FROST_REVERB_COMBS;++ci)gh[ci]=s->model.z[14u+ci];
        if(fast){
            /* odd phases are the decimated samples 1,3,..; parameter index
             * of half sample k is 2k+1 */
            for(k=0;k<m;++k){
                float dry=xd[k],input=dry,wet,fb[4],f[4];
                float a0=frost_reverb_damp(p[2u*k+1u][1]);
                float a=1.0f-(1.0f-a0)*(1.0f-a0); /* two full-rate steps per half-rate sample: same corner in Hz */
                {float gf[4];unsigned ci;frost_reverb_comb_gains(&s->model.z[6],p[2u*k+1u][0]);for(ci=0;ci<FROST_REVERB_COMBS;++ci)gf[ci]=s->model.z[7u+ci];frost_reverb_half_gains(&s->model.z[13],p[2u*k+1u][0],gf);for(ci=0;ci<FROST_REVERB_COMBS;++ci)gh[ci]=s->model.z[14u+ci];}
                float snd=frost_reverb_half_coeff(180.0f);
            input=frost_reverb_send_a(s->model.z,input,snd);
                {const float ap_gain[2]={0.6f,-0.6f};unsigned j;
                for(j=0;j<2;++j){unsigned ap=4u+j,length=frost_reverb_half_ap_lengths[j];
                    float d=reverb_read_delay(line[ap],length,position[ap],valid[ap],length);
                    float o=d-ap_gain[j]*input;
                    line[ap][position[ap]]=reverb_limit(input+ap_gain[j]*o);
                    if(++position[ap]==length)position[ap]=0;
                    if(valid[ap]<length)++valid[ap];
                    input=o;}}
                {float mod=frost_reverb_mod_half(&s->model.z[11])*5.0f;
                for(i=0;i<FROST_REVERB_COMBS;++i){
                    unsigned length=frost_reverb_half_lengths[i];float d;
                    if(i==0)d=reverb_read_frac(line[0],length,position[0],valid[0],(float)length-6.0f+mod);
                    else if(i==2)d=reverb_read_frac(line[2],length,position[2],valid[2],(float)length-6.0f-mod);
                    else d=reverb_read_delay(line[i],length,position[i],valid[i],length);
                    damped[i]+=a*(d-damped[i]);
                    fb[i]=frost_reverb_bass_a(&s->model.z[2+i],damped[i],1.0f-gh[i],frost_reverb_bass_half_coeff());
                    f[i]=gh[i]*fb[i];
                }}
                frost_reverb_hadamard(f,0.25f*input);
                for(i=0;i<FROST_REVERB_COMBS;++i){
                    unsigned length=frost_reverb_half_lengths[i];
                    line[i][position[i]]=reverb_limit(f[i]);
                    if(++position[i]==length)position[i]=0;
                    if(valid[i]<length)++valid[i];
                }
                wet=0.25f*(fb[0]-fb[1]+fb[2]-fb[3]);
                wet=reverb_limit(wet);
                od[k]=dry+1.0f*(wet-dry);
            }
        }else{
            /* slow path: track the parameter index of each half sample */
            unsigned pi=s->model.z[24]!=0.0f?0u:1u;
            for(k=0;k<m;++k){
                float dry=xd[k],input=dry,wet,fb[4],f[4];
                float a0=frost_reverb_damp(p[pi][1]);
                float a=1.0f-(1.0f-a0)*(1.0f-a0); /* two full-rate steps per half-rate sample: same corner in Hz */
                {float gf[4];unsigned ci;frost_reverb_comb_gains(&s->model.z[6],p[pi][0]);for(ci=0;ci<FROST_REVERB_COMBS;++ci)gf[ci]=s->model.z[7u+ci];frost_reverb_half_gains(&s->model.z[13],p[pi][0],gf);for(ci=0;ci<FROST_REVERB_COMBS;++ci)gh[ci]=s->model.z[14u+ci];}
                float snd=frost_reverb_half_coeff(180.0f);
            input=frost_reverb_send_a(s->model.z,input,snd);
                {const float ap_gain[2]={0.6f,-0.6f};unsigned j;
                for(j=0;j<2;++j){unsigned ap=4u+j,length=frost_reverb_half_ap_lengths[j];
                    float d=reverb_read_delay(line[ap],length,position[ap],valid[ap],length);
                    float o=d-ap_gain[j]*input;
                    line[ap][position[ap]]=reverb_limit(input+ap_gain[j]*o);
                    if(++position[ap]==length)position[ap]=0;
                    if(valid[ap]<length)++valid[ap];
                    input=o;}}
                {float mod=frost_reverb_mod_half(&s->model.z[11])*5.0f;
                for(i=0;i<FROST_REVERB_COMBS;++i){
                    unsigned length=frost_reverb_half_lengths[i];float d;
                    if(i==0)d=reverb_read_frac(line[0],length,position[0],valid[0],(float)length-6.0f+mod);
                    else if(i==2)d=reverb_read_frac(line[2],length,position[2],valid[2],(float)length-6.0f-mod);
                    else d=reverb_read_delay(line[i],length,position[i],valid[i],length);
                    damped[i]+=a*(d-damped[i]);
                    fb[i]=frost_reverb_bass_a(&s->model.z[2+i],damped[i],1.0f-gh[i],frost_reverb_bass_half_coeff());
                    f[i]=gh[i]*fb[i];
                }}
                frost_reverb_hadamard(f,0.25f*input);
                for(i=0;i<FROST_REVERB_COMBS;++i){
                    unsigned length=frost_reverb_half_lengths[i];
                    line[i][position[i]]=reverb_limit(f[i]);
                    if(++position[i]==length)position[i]=0;
                    if(valid[i]<length)++valid[i];
                }
                wet=0.25f*(fb[0]-fb[1]+fb[2]-fb[3]);
                wet=reverb_limit(wet);
                od[k]=dry+1.0f*(wet-dry);
                pi+=2u;
            }
        }
    }
    if(fast){
        for(k=0;k<n>>1;++k){
            float h0n=od[k],y=0.0625f*(9.0f*(h2+h1)-(h3+h0n));
            out[2u*k]=in[2u*k]+p[2u*k][2]*(h2-in[2u*k]);
            out[2u*k+1u]=in[2u*k+1u]+p[2u*k+1u][2]*(y-in[2u*k+1u]);
            h3=h2;h2=h1;h1=h0n;h0=h0n;
        }
    }else{
        ph=s->model.z[24]!=0.0f;k=0;
        for(i=0;i<n;++i){
            float y;
            if(ph){float h0n=od[k];++k;y=0.0625f*(9.0f*(h2+h1)-(h3+h0n));h3=h2;h2=h1;h1=h0n;h0=h0n;}else y=h2;
            out[i]=in[i]+p[i][2]*(y-in[i]);ph^=1u;
        }
    }
    s->model.z[24]=ph?1.0f:0.0f;s->model.z[25]=x1;s->model.z[26]=x2;s->model.z[27]=h1;s->model.z[28]=h2;s->model.z[29]=h3;s->model.z[30]=h0;
    for(i=0;i<FROST_REVERB_LINES;++i){s->position[i]=position[i];s->valid[i]=valid[i];}
    for(i=0;i<FROST_REVERB_COMBS;++i)s->damped[i]=damped[i];
}

/* QUALITY dispatch: p[3] selects (0 STD, nonzero HQ), exact block/sample
 * equivalence preserved within each quality. */
FROST_HOT float frost_reverb_sample(FrostReverb *s,float input,const float *p)
{
    if(p[3]>0.5f)return reverb_sample_hq(s,input,p);
    {float y;float pp[4]={p[0],p[1],p[2],0.0f};reverb_block_half(s,&input,&y,1u,(const float (*)[4])pp);return y;}
}
/* FDN block form: one per-sample loop over the whole network, because the
 * Hadamard mix couples the four lines every sample (the Schroeder
 * line-major loops below no longer apply). Line pointers, positions,
 * validity counts and damping states stay in locals and are written back
 * at block end; per-sample arithmetic and order match frost_reverb_sample
 * exactly, so outputs and written-back state are bit-identical. */
FROST_HOT FROST_REVERB_FLOAT_AUDIO static void reverb_block_hq(FrostReverb *s,const float *in,float *out,unsigned n,const float (*p)[4])
{
    float *line[FROST_REVERB_LINES],damped[FROST_REVERB_COMBS];
    unsigned position[FROST_REVERB_LINES],valid[FROST_REVERB_LINES],i,k,offset=0;
    for(i=0;i<FROST_REVERB_LINES;++i){line[i]=s->samples+offset;offset+=frost_reverb_lengths[i];position[i]=s->position[i];valid[i]=s->valid[i];}
    for(i=0;i<FROST_REVERB_COMBS;++i)damped[i]=s->damped[i];
    for(k=0;k<n;++k){
        float dry=in[k],input=dry,wet,fb[4],f[4];
        float a=frost_reverb_damp(p[k][1]);
            input=frost_reverb_send(s->model.z,input);
        frost_reverb_comb_gains(&s->model.z[6],p[k][0]);
        {const float ap_gain[2]={0.6f,-0.6f};unsigned j;
        for(j=0;j<2;++j){unsigned ap=4u+j,length=frost_reverb_lengths[ap];
            float d=reverb_read_delay(line[ap],length,position[ap],valid[ap],length);
            float o=d-ap_gain[j]*input;
            line[ap][position[ap]]=reverb_limit(input+ap_gain[j]*o);
            if(++position[ap]==length)position[ap]=0;
            if(valid[ap]<length)++valid[ap];
            input=o;}}
        {float mod=frost_reverb_mod(&s->model.z[11])*10.0f;
        for(i=0;i<FROST_REVERB_COMBS;++i){
            unsigned length=frost_reverb_lengths[i];float d;
            if(i==0)d=reverb_read_frac(line[0],length,position[0],valid[0],(float)length-12.0f+mod);
            else if(i==2)d=reverb_read_frac(line[2],length,position[2],valid[2],(float)length-12.0f-mod);
            else d=reverb_read_delay(line[i],length,position[i],valid[i],length);
            damped[i]+=a*(d-damped[i]);
            fb[i]=frost_reverb_bass(&s->model.z[2+i],damped[i],1.0f-s->model.z[7+i]);
            f[i]=s->model.z[7+i]*fb[i];
        }}
        frost_reverb_hadamard(f,0.25f*input);
        for(i=0;i<FROST_REVERB_COMBS;++i){
            unsigned length=frost_reverb_lengths[i];
            line[i][position[i]]=reverb_limit(f[i]);
            if(++position[i]==length)position[i]=0;
            if(valid[i]<length)++valid[i];
        }
        wet=0.25f*(fb[0]-fb[1]+fb[2]-fb[3]);
        wet=reverb_limit(wet);
        out[k]=dry+p[k][2]*(wet-dry);
    }
    for(i=0;i<FROST_REVERB_LINES;++i){s->position[i]=position[i];s->valid[i]=valid[i];}
    for(i=0;i<FROST_REVERB_COMBS;++i)s->damped[i]=damped[i];
}
/* QUALITY dispatch (block): stepped, one decision per block from p[0][3];
 * the per-sample parameters themselves pass through untouched, so
 * block==sample holds within each quality. */
FROST_HOT FROST_REVERB_FLOAT_AUDIO void frost_reverb_block(FrostReverb *s,const float *in,float *out,unsigned n,const float (*p)[4])
{
    if(!n)return;
    if(p[0][3]>0.5f){reverb_block_hq(s,in,out,n,p);return;}
    reverb_block_half(s,in,out,n,p);return;
}
#else
/* 26a steady state (non-voicing kernel): once every line has filled (valid==length, which then
 * never changes), the per-sample warm-up branches are dead and the ring wrap
 * happens at most once per chunk per line. Same per-sample arithmetic in the
 * same order as below, so outputs and state are bit-identical. */
FROST_HOT static int reverb_steady(const FrostReverb *s)
{
    unsigned i;
    for(i=0;i<FROST_REVERB_LINES;++i)if(s->valid[i]<frost_reverb_lengths[i])return 0;
    return 1;
}
/* 30b: executes from VARS RAM (FROST_DSP_RAM). Its delay lines are in LARGE, like
 * RV-6's, whose loop measured ~30% faster from RAM on the pedal (30a). */
FROST_HOT FROST_REVERB_FLOAT_DSP static void reverb_block_steady(FrostReverb *s,const float *in,float *out,unsigned n,const float (*p)[4])
{
    float wet[FROST_REVERB_CHUNK],send[FROST_REVERB_CHUNK],g[FROST_REVERB_CHUNK][4];unsigned i,k,offset=0;
    for(k=0;k<n;++k){wet[k]=0.0f;send[k]=FROST_REVERB_VOICING?frost_reverb_send(s->model.z,in[k]):in[k];
        if(FROST_REVERB_VOICING){frost_reverb_comb_gains(&s->model.z[6],p[k][0]);g[k][0]=s->model.z[7];g[k][1]=s->model.z[8];g[k][2]=s->model.z[9];g[k][3]=s->model.z[10];}}
    for(i=0;i<FROST_REVERB_COMBS;++i){
        const unsigned length=frost_reverb_lengths[i];
        float *line=s->samples+offset,damped=s->damped[i];
        unsigned position=s->position[i];
        for(k=0;k<n;){
            unsigned end=k+(length-position);float *q=line+position;
            if(end>n)end=n;
            position+=end-k;
            for(;k<end;++k,++q){
                float a=1.0f-0.95f*p[k][1],delayed=*q;
                damped+=a*(delayed-damped);
                float feedback=damped;
                float gain=FROST_REVERB_VOICING?g[k][i]:p[k][0];
                if(FROST_REVERB_VOICING)feedback=frost_reverb_bass(&s->model.z[2+i],feedback,1.0f-gain);
                *q=reverb_limit(0.25f*send[k]+gain*feedback);
                wet[k]+=delayed;
            }
            if(position==length)position=0;
        }
        s->damped[i]=damped;s->position[i]=position;offset+=length;
    }
    for(k=0;k<n;++k)wet[k]*=0.25f;
    for(;i<FROST_REVERB_LINES;++i){
        const unsigned length=frost_reverb_lengths[i];
        float *line=s->samples+offset;unsigned position=s->position[i];
        for(k=0;k<n;){
            unsigned end=k+(length-position);float *q=line+position;
            if(end>n)end=n;
            position+=end-k;
            for(;k<end;++k,++q){
                float delayed=*q,output=delayed-0.5f*wet[k];
                *q=reverb_limit(wet[k]+0.5f*output);
                wet[k]=output;
            }
            if(position==length)position=0;
        }
        s->position[i]=position;offset+=length;
    }
    for(k=0;k<n;++k){float w=reverb_limit(wet[k]);out[k]=in[k]+p[k][2]*(w-in[k]);}
}
FROST_HOT FROST_REVERB_FLOAT_AUDIO void frost_reverb_block(FrostReverb *s,const float *in,float *out,unsigned n,const float (*p)[4])
{
    float wet[FROST_REVERB_CHUNK],send[FROST_REVERB_CHUNK],g[FROST_REVERB_CHUNK][4];unsigned i,k,offset=0;
    if(reverb_steady(s)){reverb_block_steady(s,in,out,n,p);return;}
    for(k=0;k<n;++k){wet[k]=0.0f;send[k]=FROST_REVERB_VOICING?frost_reverb_send(s->model.z,in[k]):in[k];
        if(FROST_REVERB_VOICING){frost_reverb_comb_gains(&s->model.z[6],p[k][0]);g[k][0]=s->model.z[7];g[k][1]=s->model.z[8];g[k][2]=s->model.z[9];g[k][3]=s->model.z[10];}}
    for(i=0;i<FROST_REVERB_COMBS;++i){
        const unsigned length=frost_reverb_lengths[i];
        float *line=s->samples+offset,damped=s->damped[i];
        unsigned position=s->position[i],valid=s->valid[i];
        for(k=0;k<n;++k){
            float a=1.0f-0.95f*p[k][1],delayed=valid<length?0.0f:line[position];
            damped+=a*(delayed-damped);
            float feedback=damped;
            float gain=FROST_REVERB_VOICING?g[k][i]:p[k][0];
            if(FROST_REVERB_VOICING)feedback=frost_reverb_bass(&s->model.z[2+i],feedback,1.0f-gain);
            line[position]=reverb_limit(0.25f*send[k]+gain*feedback);
            if(++position==length)position=0;
            if(valid<length)++valid;
            wet[k]+=delayed;
        }
        s->damped[i]=damped;s->position[i]=position;s->valid[i]=valid;offset+=length;
    }
    for(k=0;k<n;++k)wet[k]*=0.25f;
    for(;i<FROST_REVERB_LINES;++i){
        const unsigned length=frost_reverb_lengths[i];
        float *line=s->samples+offset;unsigned position=s->position[i],valid=s->valid[i];
        for(k=0;k<n;++k){
            float delayed=valid<length?0.0f:line[position],output=delayed-0.5f*wet[k];
            line[position]=reverb_limit(wet[k]+0.5f*output);
            if(++position==length)position=0;
            if(valid<length)++valid;
            wet[k]=output;
        }
        s->position[i]=position;s->valid[i]=valid;offset+=length;
    }
    for(k=0;k<n;++k){float w=reverb_limit(wet[k]);out[k]=in[k]+p[k][2]*(w-in[k]);}
}
#endif
