#ifndef FROST_NAM_AUDIO_H
#define FROST_NAM_AUDIO_H
/* Experimental 48 kHz native NAM build. The controller's half of the NAM: layers 2..22, the cabinet, loading. */
#pragma GCC push_options
#pragma GCC optimize("O2")
#include "firmware/native_link/ctl/a2r.c"
#include "firmware/native_link/ctl/a2r_blob.c"
#define CABQ_MAX_TAPS 512
#include "firmware/native_link/ctl/cab/cabq.h"
#include "firmware/native_link/pack20.h"
#include "firmware/native_link/ctl/nam_storage.c"
#include "firmware/native_link/ctl/native_model.h"
#include "firmware/native_link/ctl/native_cab.h"
#include "usb_resample.h"
#undef B
#undef C
#undef PACK
#define NAM_SEND 0x334E5246u
#define NAM_CAB 0x374E5246u
#define NAM_RETURN 0x344E5246u
#define NAM_LOAD 0x354E5246u
#define NAM_IDLE 0x384E5246u
#define NAM_SUM 69u
#define NAM_PIECE 70u
#define NAM_WARM 108u                  /* blocks until the history holds only the guitar */
#define NAM_CAB_WARM 8u
enum {NAM_PLAYING,NAM_FADING,NAM_LOADING};
static a2r_capture_t nam_capture,nam_incoming;
static a2r_state_t nam_state;
static cabq_t nam_cab;
static int32_t nam_history[35061];   /* exact for the one accepted shape; a2r_bind_range refuses anything larger */
static uint32_t nam_file[1152];
static const uint32_t *nam_source;
static float nam_taps[512];
static volatile unsigned nam_stage,nam_warm,nam_synced;
static int32_t nam_level=65536;
static uint32_t nam_playing,nam_refused,nam_cab_key=1;static unsigned nam_changing,nam_ready,nam_stale,nam_cab_off,nam_cab_off_next;
static uint32_t nam_words[127];        /* a copy: nam_file may already hold the next capture */
/* All the DSP needs in one frame: header, its two layers, the output taps. */
static void nam_send_capture(int32_t *out)
{
    unsigned i;uint32_t sum=nam_capture.crc,w;
    out[1]=(int32_t)nam_capture.crc;
    for(i=0;i<127u;++i){w=nam_words[i];out[NAM_PIECE+i]=(int32_t)w;sum=((sum<<5|sum>>27)^w)+0x9E3779B9u;}
    out[NAM_SUM]=(int32_t)sum;out[0]=(int32_t)NAM_LOAD;
}
static void irl_work(const int32_t *rx,int32_t *tx)
{
    static int32_t dry[64],model[64],residual[192],partial[64];static uint32_t rec[64];unsigned played=0;
    uint32_t t0=IRL_CYCLES(),t,shifts,i;const int32_t *in=irl_find(rx);int32_t *out=tx+1;unsigned now=nam_stage,ch;
    out[0]=(int32_t)NAM_IDLE;out[FROST_IRL_W_TAG]=-1;
    if(!in){++irl.refused;out[0]=0;IRL_LINES_WB(tx,FROST_IRL_BYTES);return;}
#ifdef FROST_USB_AUDIO
    /* the recording comes in mono, two samples a word (GP5_USB_REC_AT is 0: the driver reads this buffer) */
    for(i=0;i<64u;++i){uint32_t w=((uint32_t)in[206u+i/2u]>>(i&1u?16:0))&0xffffu;rec[i]=w|w<<16;}
    usb_audio_link_block((const int32_t *)rec,out,t0);
#endif
    irl.dsp=(uint32_t)in[5-1];irl.remote=(uint32_t)in[3]&1u;
    shifts=(uint32_t)in[5];irl.loud=(shifts&15u)>=6u;
    if((uint32_t)in[0]!=NAM_SEND)nam_stale=1;
    if(now==NAM_LOADING || !nam_ready){}
    else if((uint32_t)in[0]==NAM_CAB){
        frost_native_unpack20(in+6,shifts&15u,1,dry);
        cabq_run(&nam_cab,dry,out+1);played=1;
    }else if((uint32_t)in[2]!=nam_capture.crc)nam_send_capture(out);
    else if((uint32_t)in[0]==NAM_SEND){
        nam_synced=1;if(nam_stale){nam_stale=0;nam_warm=NAM_WARM;}   /* the history is from before the block left the chain */
        frost_native_unpack20(in+6,shifts&15u,1,dry);
        for(ch=0;ch<3u;++ch)frost_native_unpack20(in+46+40*ch,(shifts>>(4u+4u*ch))&15u,3,residual+ch);
        frost_native_unpack20(in+166,(shifts>>16)&15u,1,partial);
        a2r_run(&nam_state,dry,residual,0,model,1);
        for(i=0;i<64u;++i){int64_t v=(int64_t)model[i]+partial[i];model[i]=v>INT32_MAX?INT32_MAX:v<INT32_MIN?INT32_MIN:(int32_t)v;}
        if(nam_cab_off)for(i=0;i<64u;++i)out[1+i]=model[i];else cabq_run(&nam_cab,model,out+1);
        played=1;
    }
    if(played){
        if(now==NAM_FADING){
            for(i=0;i<64u;++i){nam_level=nam_level>256?nam_level-256:0;out[1+i]=(int32_t)(((int64_t)out[1+i]*nam_level)>>16);}
            if(!nam_level)nam_stage=NAM_LOADING;
        }
        if(nam_warm)--nam_warm;else out[0]=(int32_t)NAM_RETURN;
    }else if(now==NAM_FADING)nam_stage=NAM_LOADING;   /* nothing plays: no fade to wait for */
#ifdef FROST_USB_AUDIO
    out[67]=(int32_t)dsp_ctl_direct_off;
#endif
    t=IRL_CYCLES()-t0;irl.cycles=t;if(irl.blocks>64u && t>irl.worst)irl.worst=t;
    out[68]=(int32_t)t;
    IRL_LINES_WB(tx,FROST_IRL_BYTES);
    out[FROST_IRL_W_TAG]=in[1];
    IRL_LINES_WB(&out[FROST_IRL_W_TAG],4u);
    ++irl.blocks;
}
#pragma GCC pop_options
static int nam_finite(float v){union{float f;uint32_t u;} b;b.f=v;return (b.u&0x7f800000u)!=0x7f800000u;}
static int nam_bind(const uint32_t *data,unsigned bytes,a2r_capture_t *into,a2r_state_t *state)
{
    static const uint16_t dilation[23]={1,3,7,17,41,101,239,1,3,7,17,41,101,239,1,13,1,3,7,17,41,101,239};unsigned i;
    if(a2r_capture_parse(into,data,bytes) || into->length!=bytes || !into->crc || into->m.nl!=23 || into->m.kh!=16 || !nam_finite(into->m.hb) ||
       !nam_finite(into->m.hs) || into->m.eh<0 || into->m.ehw<0 || into->m.eh+into->m.ehw>62)return 0;
    for(i=0;i<23u;++i){const a2r_layer_def_t *l=&into->layers[i];int h=l->ez-into->m.eh,x=l->er-into->m.X;
        if(l->K!=(i==14u || i==15u?15:6) || l->D!=dilation[i] || h<0 || h>30 || x<-30 || x>30)return 0;}
    return !state || !a2r_bind_range(state,&into->m,2,23,nam_history,sizeof nam_history);
}
static void nam_load(uint32_t crc)
{
    nam_source=crc?nam_file:frost_native_model;nam_synced=0;nam_playing=crc;
    (void)nam_bind(nam_source,crc?nam_incoming.length:sizeof frost_native_model,&nam_capture,&nam_state);
    {unsigned i,n=nam_capture.length/4u;for(i=0;i<127u;++i)nam_words[i]=nam_source[i<103u?i:n-127u+i];}
}
static void nam_start(void)
{
    unsigned i;frost_store_scan();nam_load(0);cabq_tables();nam_cab.variant=1;
    for(i=0;i<512u;++i)nam_taps[i]=frost_native_cab[i];
    cabq_set(&nam_cab,nam_taps,512);nam_ready=1;
}
/* A regular Frost cab file is 44.1 kHz: its 512 taps at 48 kHz, with the USB playback's resampling filter. */
static float ir_record_normal_scale(uint32_t address);
static void nam_read_ir(uint32_t record)
{
    float scale=ir_record_normal_scale(record)*(0.91875f/32768.0f);unsigned i,k;
    for(i=0;i<512u;++i){
        uint32_t at=(i*60211u)>>4,frac=(at>>6)&63u,part=at&63u;int from=(int)(at>>12)-7;float sum=0.0f;   /* 0.91875 samples a step */
        for(k=0;k<16u;++k){int s=from+(int)k;if(s<0 || s>=512)continue;
            {uint32_t w=files_word(record+20u+((unsigned)s&~1u)*2u);int q=(int)(int16_t)(s&1?w>>16:w);
             sum+=(float)q*((float)rs_table[frac][k]+(float)(rs_table[frac+1u][k]-rs_table[frac][k])*(float)part*(1.0f/64.0f));}}
        nam_taps[i]=sum*scale;
    }
}
static int nam_read_cab(unsigned slot)
{
    static uint32_t data[FROST_CAB_BYTES/4];float sum=0.0f;unsigned i;union{uint32_t u;float f;} v;
    if(frost_store_read(FROST_STORE_CAB,slot,data)!=FROST_CAB_BYTES || data[0]!=0x31424143u || data[1]!=512u || data[2]!=48000u)return 0;
    for(i=0;i<512u;++i){v.u=data[4u+i];if(!nam_finite(v.f))return 0;sum+=v.f<0.0f?-v.f:v.f;}
    if(!(sum>0.0f && sum<=32.0f))return 0;
    for(i=0;i<512u;++i){v.u=data[4u+i];nam_taps[i]=v.f;}
    return 1;
}
/* Main loop: the NAM block's capture (0 = built in) and its cab: 0 none, 1 built in, 2.. stored slot 1...
 * Without a NAM block: cab 1 and the IR block's record, or 0 for the built-in cab. */
static void nam_service(unsigned model,unsigned cab,uint32_t record,uint32_t record_crc)
{
    static unsigned staged;static uint32_t staged_key;
    uint32_t crc=model?frost_store_crc(FROST_STORE_CAPTURE,model):0,key=cab==0u?0u:1u;unsigned i,bytes;
    if(cab>=2u){uint32_t c=frost_store_crc(FROST_STORE_CAB,cab-1u);if(c)key=c|2u;}
    else if(cab && record)key=(record_crc^0x5A5A5A5Au)|4u;
    if(nam_stage==NAM_LOADING){
        unsigned warm=0;
        if(staged&2u){nam_cab_off=nam_cab_off_next;if(!nam_cab_off)cabq_set(&nam_cab,nam_taps,512);nam_cab_key=staged_key;warm=NAM_CAB_WARM;}
        if(staged&1u){nam_load(nam_changing);warm=NAM_WARM;}
        staged=0;if(warm>nam_warm)nam_warm=warm;nam_level=65536;__sync_synchronize();nam_stage=NAM_PLAYING;return;
    }
    if(nam_stage!=NAM_PLAYING)return;
    if(crc!=nam_playing && (!crc || crc!=nam_refused)){
        bytes=crc?frost_store_read(FROST_STORE_CAPTURE,model,nam_file):0;
        if(!crc || (bytes && nam_bind(nam_file,bytes,&nam_incoming,0))){staged|=1u;nam_changing=crc;}
        else nam_refused=crc;
    }
    if(key!=nam_cab_key){
        unsigned good=1;
        nam_cab_off_next=key==0u;
        if(key>1u && cab>=2u)good=(unsigned)nam_read_cab(cab-1u);
        else if(key>1u)nam_read_ir(record);
        if(key==1u || !good)for(i=0;i<512u;++i)nam_taps[i]=frost_native_cab[i];
        staged_key=key;staged|=2u;
    }
    if(staged){__sync_synchronize();nam_stage=NAM_FADING;}
}
#endif
