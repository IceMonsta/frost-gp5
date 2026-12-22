/* Compact alternate backend derived from the float network; the original
 * implementation stays intact for GP-5 boot layout and reference checks. */
#include "reverb16.h"
#include "../../engine/hot_code.h"
#include "voicing.h"
/* Saturate before the C float-to-int conversion; NaN is never converted.
 * The truncating quantizer prevents rounded fixed-point DC limit cycles. */
FROST_LARGE_ONLY float frost_reverb16_load(int16_t v,float inverse_scale)
{return (float)v*inverse_scale;}
FROST_LARGE_ONLY int16_t frost_reverb16_store(float v,float scale)
{float q=v*scale;if(q!=q)return 0;if(q>32767.0f)q=32767.0f;if(q< -32768.0f)q= -32768.0f;return (int16_t)q;}
FROST_LARGE_ONLY int16_t frost_reverb16_quantize(float v,float scale,float *error)
{
    float q=v*scale;int16_t n;
    /* Below one storage LSB, discard residual rather than circulating a
     * quantized tail forever. This is an explicit low-level tail cutoff. */
    if(q> -1.0f && q<1.0f){*error=0.0f;return 0;}
    q+=*error;
    if(q!=q || q>32767.0f || q< -32768.0f){*error=0.0f;return frost_reverb16_store(q,1.0f);}
    n=frost_reverb16_store(q+(q>=0.0f?0.5f:-0.5f),1.0f);
    *error=q-(float)n;return n;
}


FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_NOINLINE float reverb16_limit(float x)
{
    union {float f;uint32_t u;} v;uint32_t magnitude;v.f=x;
    magnitude=v.u&0x7fffffffu;
    if(magnitude>0x41800000u && magnitude<=0x7f800000u)
        v.u=(v.u&0x80000000u)|0x41800000u;
    return v.f;
}
FROST_VOICE_INLINE FROST_NOFMA float reverb16_limit_inline(float x)
{
    union {float f;uint32_t u;} v;v.f=x;
    /* Only the rare out-of-range value needs the original rail handling. */
    return (v.u&0x7fffffffu)>0x41800000u?reverb16_limit(x):x;
}
void frost_reverb16_reset(FrostReverb16 *s)
{
    unsigned i;
    for(i=0;i<FROST_REVERB_LINES;++i)s->position[i]=s->valid[i]=0;
    for(i=0;i<FROST_REVERB_COMBS;++i)s->damped[i]=0.0f;
    for(i=0;i<12;++i)s->error[i]=0.0f;
    s->model.z[6]=-1.0f;s->model.z[11]=0.0f;s->model.z[12]=1.0f;
    s->model.z[13]=-1.0f;s->model.z[24]=0.0f;s->model.z[25]=0.0f;s->model.z[26]=0.0f;s->model.z[27]=0.0f;s->model.z[28]=0.0f;s->model.z[29]=0.0f;s->model.z[30]=0.0f;
}
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA float reverb16_read(const FrostReverb16 *s,unsigned line,unsigned offset)
{return s->valid[line]<frost_reverb_lengths[line]?0.0f:frost_rv16f_get(s->samples[offset+s->position[line]]);}
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA void reverb16_write(FrostReverb16 *s,unsigned line,unsigned offset,float value)
{
    unsigned length=frost_reverb_lengths[line];
    s->samples[offset+s->position[line]]=frost_rv16f_put(reverb16_limit(value),&s->error[line]);
    if(++s->position[line]==length)s->position[line]=0;
    if(s->valid[line]<length)++s->valid[line];
}
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_COLD FROST_NOINLINE static void reverb16_block_half(FrostReverb16 *s,const float *in,float *out,unsigned n,const float (*p)[4]);
/* Fractional-delay reads for the modulated FDN taps: delay is in samples
 * (1..length-1), position is the next-write slot, and validity is the count
 * of samples written since reset, so unwritten slots never read. */
FROST_VOICE_INLINE float reverb16_read_delay(const int16_t *line,unsigned length,unsigned position,unsigned valid,unsigned delay)
{if(!delay||valid<delay)return 0.0f;return frost_rv16f_get(line[position>=delay?position-delay:position+length-delay]);}
FROST_VOICE_INLINE float reverb16_read_frac(const int16_t *line,unsigned length,unsigned position,unsigned valid,float delay)
{
    unsigned d=(unsigned)delay,index=position>=d?position-d:position+length-d;
    float frac=delay-(float)d;
    /* The older sample is one slot behind index, even across the wrap. */
    float a=d && valid>=d?frost_rv16f_get(line[index]):0.0f;
    float b=valid>d?frost_rv16f_get(line[index?index-1u:length-1u]):0.0f;
    return a+frac*(b-a);
}
#if defined(__arm__) && defined(GP5_FIRMWARE)
/* 27b target: the block form is bitwise equal to this function for every
 * chunk size, including 1 (host test rv_block_matches_sample against the
 * original below); one copy of the network code bounds DSP flash. */
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA float frost_reverb16_sample(FrostReverb16 *s,float input,const float *p)
{float y;frost_reverb16_block(s,&input,&y,1u,(const float (*)[4])p);return y;}
#else
/* Host QUALITY HQ form of the Hadamard FDN: the former output allpasses now diffuse
 * the excitation first (alternating gains), tabs 0 and 2 read through the
 * gentle modulation, the four lines cross-couple through the orthogonal
 * Hadamard mix, and the output taps alternate in sign. */
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA static float reverb16_sample_hq(FrostReverb16 *s,float input,const float *p)
{
    unsigned i,off[FROST_REVERB_LINES],offset=0;
    float dry=input,a=1.0f-0.95f*p[1],fb[4],f[4],wet;
    /* Reset spare voicing state on first use; keep boot reset code frozen. */
    if(!s->valid[0]){for(i=0;i<6;++i)s->model.z[i]=0.0f;s->model.z[6]=-1.0f;s->model.z[11]=0.0f;s->model.z[12]=1.0f;s->model.z[13]=-1.0f;s->model.z[24]=0.0f;s->model.z[25]=0.0f;s->model.z[26]=0.0f;s->model.z[27]=0.0f;s->model.z[28]=0.0f;s->model.z[29]=0.0f;s->model.z[30]=0.0f;}
    for(i=0;i<FROST_REVERB_LINES;++i){off[i]=offset;offset+=frost_reverb_lengths[i];}
            input=frost_reverb_send(s->model.z,input);
    frost_reverb_comb_gains(&s->model.z[6],p[0]);
    {const float ap_gain[2]={0.6f,-0.6f};unsigned j;
    for(j=0;j<2;++j){unsigned ap=4u+j,length=frost_reverb_lengths[ap];
        float d=reverb16_read_delay(s->samples+off[ap],length,s->position[ap],s->valid[ap],length);
        float o=d-ap_gain[j]*input;
        reverb16_write(s,ap,off[ap],input+ap_gain[j]*o);
        input=o;}}
    {float mod=frost_reverb_mod(&s->model.z[11])*10.0f;
    for(i=0;i<FROST_REVERB_COMBS;++i){
        unsigned length=frost_reverb_lengths[i];float d;
        if(i==0)d=reverb16_read_frac(s->samples+off[0],length,s->position[0],s->valid[0],(float)length-12.0f+mod);
        else if(i==2)d=reverb16_read_frac(s->samples+off[2],length,s->position[2],s->valid[2],(float)length-12.0f-mod);
        else d=reverb16_read_delay(s->samples+off[i],length,s->position[i],s->valid[i],length);
        s->damped[i]+=a*(d-s->damped[i]);
        fb[i]=frost_reverb_bass(&s->model.z[2+i],s->damped[i],1.0f-s->model.z[7+i]);
        f[i]=s->model.z[7+i]*fb[i];
    }}
    frost_reverb_hadamard(f,0.25f*input);
    for(i=0;i<FROST_REVERB_COMBS;++i)reverb16_write(s,i,off[i],f[i]);
    wet=0.25f*(fb[0]-fb[1]+fb[2]-fb[3]);
    wet=reverb16_limit(wet);
    return dry+p[2]*(wet-dry);
}
#endif
/* QUALITY dispatch (host reference form mirrors the ARM delegation):
 * p[3] selects, 0 = STD (nonzero = HQ). */
#if !(defined(__arm__) && defined(GP5_FIRMWARE))
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA float frost_reverb16_sample(FrostReverb16 *s,float input,const float *p)
{
    if(p[3]>0.5f)return reverb16_sample_hq(s,input,p);
    {float y;float pp[4]={p[0],p[1],p[2],0.0f};reverb16_block_half(s,&input,&y,1u,(const float (*)[4])pp);return y;}
}
#endif
/* QUALITY STD block form (half rate, 22,050 Hz): the FDN runs in the first
 * half of each existing line partition; diffusers and send HP stay at full
 * rate. The decimated excitation feeds the network (run with dry =
 * decimated input and level 1, so wet = output - decimated input), and the
 * full-rate wet is the half-band midpoint (9 (h2+h1) - (h3+h0)) / 16 of the
 * newest four half-rate wet samples. State: z[24] phase, z[25..26] previous
 * full-rate inputs, z[27..29] wet history, z[30] the last half wet h0.
 * Per-sample parameters p[k] apply at the decimated samples they belong to,
 * with the comb and half-rate gains refreshed on each decimated sample. */
FROST_HOT FROST_LARGE_ONLY FROST_NOFMA FROST_COLD FROST_NOINLINE static void reverb16_block_half(FrostReverb16 *s,const float *in,float *out,unsigned n,const float (*p)[4])
{
    int16_t *line[FROST_REVERB_LINES];float damped[FROST_REVERB_COMBS];
    unsigned position[FROST_REVERB_LINES],valid[FROST_REVERB_LINES],i,k,offset=0;
    float x1=s->model.z[25],x2=s->model.z[26],h1=s->model.z[27],h2=s->model.z[28],h3=s->model.z[29],h0=s->model.z[30];
    unsigned ph=s->model.z[24]!=0.0f,fast=!ph && !(n&1u),m=0;
    float xd[FROST_REVERB_CHUNK],od[FROST_REVERB_CHUNK];
    /* Reset spare voicing state on first use; keep boot reset code frozen. */
    if(!s->valid[0] && !s->model.z[24] && !s->model.z[25] && !s->model.z[26]){unsigned zz;for(zz=0;zz<6;++zz)s->model.z[zz]=0.0f;s->model.z[13]=-1.0f;}
    for(i=0;i<FROST_REVERB_LINES;++i){line[i]=s->samples+offset;offset+=frost_reverb_lengths[i];position[i]=s->position[i];valid[i]=s->valid[i];}
    for(i=0;i<FROST_REVERB_COMBS;++i)damped[i]=s->damped[i];
    /* decimate: u = 0.25 x[n-2] + 0.5 x[n-1] + 0.25 x[n] on odd phases */
    if(fast){for(k=0;k<n>>1;++k){xd[k]=0.25f*x1+0.5f*in[2u*k]+0.25f*in[2u*k+1u];x1=in[2u*k+1u];}x2=n>=2u?in[n-2u]:x2;m=n>>1;}
    else{for(i=0;i<n;++i){if(ph)xd[m++]=0.25f*x2+0.5f*x1+0.25f*in[i];x2=x1;x1=in[i];ph^=1u;}}
    if(m){
        const float bass_coeff=frost_reverb_bass_half_coeff();
        /* Gain caches are refreshed per decimated sample below (same call
         * sequence as the per-sample form), so block == sample even while
         * DECAY glides across the anchored 0.001 steps. */
        const float *gh=&s->model.z[14];
        unsigned pi=s->model.z[24]!=0.0f?0u:1u;
        for(k=0;k<m;++k){
            float dry=xd[k],input=dry,wet,fb[4],f[4];
            float a0=1.0f-0.95f*p[pi][1];
#ifndef FROST_NATIVE_48K
            float a=1.0f-(1.0f-a0)*(1.0f-a0); /* two full-rate steps per half-rate sample */
#else
            float a=1.0f-(1.0f-a0)*(0.13f+0.87f*(1.0f-a0)); /* pole^(2 x 44.1/48), within 0.5% */
#endif
            frost_reverb_comb_gains(&s->model.z[6],p[pi][0]);
            frost_reverb_half_gains(&s->model.z[13],p[pi][0],&s->model.z[7]);
            float snd=frost_reverb_half_coeff(180.0f);
            input=frost_reverb_send_a(s->model.z,input,snd);
            {const float ap_gain[2]={0.6f,-0.6f};unsigned j;
            for(j=0;j<2;++j){unsigned ap=4u+j,length=frost_reverb_half_ap_lengths[j];
                float d=reverb16_read_delay(line[ap],length,position[ap],valid[ap],length);
                float o=d-ap_gain[j]*input;
                line[ap][position[ap]]=frost_rv16f_put(reverb16_limit_inline(input+ap_gain[j]*o),&s->error[ap]);
                if(++position[ap]==length)position[ap]=0;
                if(valid[ap]<length)++valid[ap];
                input=o;}}
#ifndef FROST_NATIVE_48K
            {float mod=frost_reverb_mod_half(&s->model.z[11])*5.0f;
#else
            {float mod=frost_reverb_mod_half(&s->model.z[11])*5.44f;
#endif
            for(i=0;i<FROST_REVERB_COMBS;++i){
                unsigned length=frost_reverb_half_lengths[i];float d;
                if(i==0)d=reverb16_read_frac(line[0],length,position[0],valid[0],(float)length-6.0f+mod);
                else if(i==2)d=reverb16_read_frac(line[2],length,position[2],valid[2],(float)length-6.0f-mod);
                else d=reverb16_read_delay(line[i],length,position[i],valid[i],length);
                damped[i]+=a*(d-damped[i]);
                fb[i]=frost_reverb_bass_a(&s->model.z[2+i],damped[i],1.0f-gh[i],bass_coeff);
                f[i]=gh[i]*fb[i];
            }}
            frost_reverb_hadamard(f,0.25f*input);
            for(i=0;i<FROST_REVERB_COMBS;++i){
                unsigned length=frost_reverb_half_lengths[i];
                line[i][position[i]]=frost_rv16f_put(reverb16_limit_inline(f[i]),&s->error[i]);
                if(++position[i]==length)position[i]=0;
                if(valid[i]<length)++valid[i];
            }
            wet=0.25f*(fb[0]-fb[1]+fb[2]-fb[3]);
            wet=reverb16_limit_inline(wet);
            od[k]=dry+1.0f*(wet-dry);
            pi+=2u;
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

/* FDN block form: one per-sample loop over the whole network, because the
 * Hadamard mix couples the four lines every sample (the Schroeder
 * line-major loops no longer apply). Line pointers, positions, validity
 * counts and damping states stay in locals and are written back at block
 * end; per-sample arithmetic and order match frost_reverb16_sample
 * exactly, so outputs and written-back state are bit-identical. */
FROST_HOT FROST_AUDIO_RAM_NOFMA FROST_COLD static void reverb16_block_hq(FrostReverb16 *s,const float *in,float *out,unsigned n,const float (*p)[4])
{
    int16_t *line[FROST_REVERB_LINES];float damped[FROST_REVERB_COMBS];
    unsigned position[FROST_REVERB_LINES],valid[FROST_REVERB_LINES],i,k,offset=0;
    /* Reset spare voicing state on first use; keep boot reset code frozen. */
    if(!s->valid[0]){for(i=0;i<6;++i)s->model.z[i]=0.0f;s->model.z[6]=-1.0f;s->model.z[11]=0.0f;s->model.z[12]=1.0f;}
    for(i=0;i<FROST_REVERB_LINES;++i){line[i]=s->samples+offset;offset+=frost_reverb_lengths[i];position[i]=s->position[i];valid[i]=s->valid[i];}
    for(i=0;i<FROST_REVERB_COMBS;++i)damped[i]=s->damped[i];
    for(k=0;k<n;++k){
        float dry=in[k],input=dry,wet,fb[4],f[4];
#ifndef FROST_NATIVE_48K
        float a=1.0f-0.95f*p[k][1];
#else
        float a=1.0f-0.95f*p[k][1];a-=0.09f*a*(1.0f-a); /* pole^(44.1/48) */
#endif
        input=frost_reverb_send(s->model.z,input);
        frost_reverb_comb_gains(&s->model.z[6],p[k][0]);
        {const float ap_gain[2]={0.6f,-0.6f};unsigned j;
        for(j=0;j<2;++j){unsigned ap=4u+j,length=frost_reverb_lengths[ap];
            float d=reverb16_read_delay(line[ap],length,position[ap],valid[ap],length);
            float o=d-ap_gain[j]*input;
            line[ap][position[ap]]=frost_rv16f_put(reverb16_limit_inline(input+ap_gain[j]*o),&s->error[ap]);
            if(++position[ap]==length)position[ap]=0;
            if(valid[ap]<length)++valid[ap];
            input=o;}}
        {float mod=frost_reverb_mod(&s->model.z[11])*10.0f;
        for(i=0;i<FROST_REVERB_COMBS;++i){
            unsigned length=frost_reverb_lengths[i];float d;
            if(i==0)d=reverb16_read_frac(line[0],length,position[0],valid[0],(float)length-12.0f+mod);
            else if(i==2)d=reverb16_read_frac(line[2],length,position[2],valid[2],(float)length-12.0f-mod);
            else d=reverb16_read_delay(line[i],length,position[i],valid[i],length);
            damped[i]+=a*(d-damped[i]);
            fb[i]=frost_reverb_bass(&s->model.z[2+i],damped[i],1.0f-s->model.z[7+i]);
            f[i]=s->model.z[7+i]*fb[i];
        }}
        frost_reverb_hadamard(f,0.25f*input);
        for(i=0;i<FROST_REVERB_COMBS;++i){
            unsigned length=frost_reverb_lengths[i];
            line[i][position[i]]=frost_rv16f_put(reverb16_limit_inline(f[i]),&s->error[i]);
            if(++position[i]==length)position[i]=0;
            if(valid[i]<length)++valid[i];
        }
        wet=0.25f*(fb[0]-fb[1]+fb[2]-fb[3]);
        wet=reverb16_limit_inline(wet);
        out[k]=dry+p[k][2]*(wet-dry);
    }
    for(i=0;i<FROST_REVERB_LINES;++i){s->position[i]=position[i];s->valid[i]=valid[i];}
    for(i=0;i<FROST_REVERB_COMBS;++i)s->damped[i]=damped[i];
}

/* QUALITY dispatch: stepped, one decision per block from p[0][3];
 * per-sample parameters pass through untouched. */
FROST_HOT FROST_AUDIO_RAM_NOFMA FROST_COLD void frost_reverb16_block(FrostReverb16 *s,const float *in,float *out,unsigned n,const float (*p)[4])
{
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(FROST_LARGE_CODE)
    /* Leave the following LARGE code at its established addresses. Keep
     * the padding here so it cannot separate the tank from its literals. */
    __asm__ volatile("b.w 1f\n\t.space 1900\n1:");
#endif
    if(!n)return;
    if(p[0][3]>0.5f){reverb16_block_hq(s,in,out,n,p);return;}
    reverb16_block_half(s,in,out,n,p);
}
