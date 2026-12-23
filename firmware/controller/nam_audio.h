#ifndef FROST_NAM_AUDIO_H
#define FROST_NAM_AUDIO_H
/* Experimental 48 kHz native NAM build. The NAM, its cabinet and their loading: all on the controller. */
#pragma GCC push_options
#pragma GCC optimize("O2")
#include "firmware/native_link/ctl/a2r.c"
#include "firmware/native_link/ctl/a2r_blob.c"
#include "nam_kernel.h"
#define CABQ_MAX_TAPS 512
#include "firmware/native_link/ctl/cab/cabq.h"
#include "firmware/native_link/pack20.h"
#include "firmware/native_link/ctl/nam_storage.c"
#include "firmware/native_link/ctl/native_cab.h"
#include "usb_resample.h"
#undef B
#undef C
#undef PACK
#define NAM_SEND 0x334E5246u
#define NAM_CAB 0x374E5246u
#define NAM_DRY 0x394E5246u            /* the NAM is off: the input goes on to the cabinet */
#define NAM_RETURN 0x344E5246u
#define NAM_IDLE 0x384E5246u
#define NAM_WARM 108u                  /* blocks until the history holds only the guitar */
#define NAM_CAB_WARM 8u
enum {NAM_PLAYING,NAM_FADING,NAM_LOADING};
static a2r_capture_t nam_capture,nam_incoming;
static a2r_state_t nam_state;
static cabq_t nam_cab;
static int32_t nam_history[36657];   /* exact for the one accepted shape; a2r_bind_range refuses anything larger */
static uint32_t nam_file[1152];
static float nam_taps[512];
static volatile unsigned nam_stage,nam_warm;
static int32_t nam_level=65536;
static uint32_t nam_playing,nam_refused,nam_cab_key=1;static unsigned nam_changing,nam_ready,nam_have,nam_stale,nam_cab_off,nam_cab_off_next;
static volatile unsigned nam_ir_on,nam_ir_block;   /* the IR block after the NAM: on, there (else the cab is the NAM's own) */
static void irl_work(const int32_t *rx,int32_t *tx)
{
    static int32_t dry[64],model[64];static uint32_t rec[64];static int32_t ir_level;static unsigned was_dry;unsigned played=0;
    uint32_t t0=IRL_CYCLES(),t,shifts,i;const int32_t *in=irl_find(rx);int32_t *out=tx+1;unsigned now=nam_stage;
    out[0]=(int32_t)NAM_IDLE;out[FROST_IRL_W_TAG]=-1;
    if(!in){++irl.refused;out[0]=0;IRL_LINES_WB(tx,FROST_IRL_BYTES);return;}
#ifdef FROST_USB_AUDIO
    /* the recording comes in mono, two samples a word (GP5_USB_REC_AT is 0: the driver reads this buffer) */
    for(i=0;i<64u;++i){uint32_t w=((uint32_t)in[206u+i/2u]>>(i&1u?16:0))&0xffffu;rec[i]=w|w<<16;}
    usb_audio_link_block((const int32_t *)rec,out,t0);
#endif
    irl.dsp=(uint32_t)in[5-1];irl.remote=(uint32_t)in[3]&1u;
    shifts=(uint32_t)in[5];irl.loud=(shifts&15u)>=6u;
    if((uint32_t)in[0]!=NAM_SEND && (uint32_t)in[0]!=NAM_DRY)nam_stale=1;
    if(now==NAM_LOADING || !nam_ready){}
    else if((uint32_t)in[0]==NAM_CAB){
        frost_native_unpack20(in+6,shifts&15u,1,dry);
        cabq_run(&nam_cab,dry,out+1);played=1;
    }else if((uint32_t)in[0]==NAM_SEND || (uint32_t)in[0]==NAM_DRY){
        unsigned have=nam_have,pass=!have || ((uint32_t)in[0]==NAM_DRY && nam_ir_block);int32_t to=nam_ir_on || !nam_ir_block?65536:0;const int32_t *sound=model;
        if(nam_stale){nam_stale=0;nam_warm=have?NAM_WARM:NAM_CAB_WARM;}   /* the history is from before the block left the chain */
        frost_native_unpack20(in+6,shifts&15u,1,dry);
        if(have)nam_run(&nam_state,dry,model);
        /* No capture: the input. NAM off with an IR block: also, over one block, and the model runs on, so it is back at once. */
        if(have && pass!=was_dry)for(i=0;i<64u;++i){int32_t k=(int32_t)(pass?i+1u:63u-i);model[i]=(int32_t)(((int64_t)model[i]*(64-k)+(int64_t)dry[i]*k)>>6);}
        else if(pass)sound=dry;
        was_dry=pass;
        if(nam_cab_off)for(i=0;i<64u;++i)out[1+i]=sound[i];
        else{
            cabq_run(&nam_cab,sound,out+1);
            /* IR block off: its cabinet leaves over four blocks and keeps running */
            if(ir_level!=65536 || to!=65536)for(i=0;i<64u;++i){
                if(ir_level<to)ir_level+=256;else if(ir_level>to)ir_level-=256;
                out[1+i]=(int32_t)(((int64_t)out[1+i]*ir_level+(int64_t)sound[i]*(65536-ir_level))>>16);
            }
        }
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
    out[66]=nam_cab_off || nam_ir_block?1:0;   /* the NAM has no cab of its own: the DSP leaves those controls out */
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
    return !state || !a2r_bind_range(state,&into->m,0,23,nam_history,sizeof nam_history);
}
static void nam_load(uint32_t crc)
{
    nam_playing=crc;nam_have=crc && nam_bind(nam_file,nam_incoming.length,&nam_capture,&nam_state);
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
/* Main loop: the NAM block's capture (0, or an empty place: none, the input goes on) and the cabinet of the IR block, or else the NAM's own: 0 none,
 * 1 built in (or the IR file at record). ir_file_client.h sets nam_ir_on and nam_ir_block. */
static void nam_service(unsigned model,unsigned cab,uint32_t record,uint32_t record_crc)
{
    static unsigned staged;static uint32_t staged_key;
    uint32_t crc=model?frost_store_crc(FROST_STORE_CAPTURE,model):0,key=cab==0u?0u:1u;unsigned i,bytes;
    if(cab && record)key=(record_crc^0x5A5A5A5Au)|4u;
    if(nam_stage==NAM_LOADING){
        unsigned warm=0;
        if(staged&2u){nam_cab_off=nam_cab_off_next;if(!nam_cab_off)cabq_set(&nam_cab,nam_taps,512);nam_cab_key=staged_key;warm=NAM_CAB_WARM;}
        if(staged&1u){nam_load(nam_changing);warm=nam_have?NAM_WARM:NAM_CAB_WARM;}
        staged=0;if(warm>nam_warm)nam_warm=warm;nam_level=65536;__sync_synchronize();nam_stage=NAM_PLAYING;return;
    }
    if(nam_stage!=NAM_PLAYING)return;
    if(crc!=nam_playing && (!crc || crc!=nam_refused)){
        bytes=crc?frost_store_read(FROST_STORE_CAPTURE,model,nam_file):0;
        if(!crc || (bytes && nam_bind(nam_file,bytes,&nam_incoming,0))){staged|=1u;nam_changing=crc;}
        else nam_refused=crc;
    }
    if(key!=nam_cab_key){
        nam_cab_off_next=key==0u;
        if(key>1u)nam_read_ir(record);
        else if(key)for(i=0;i<512u;++i)nam_taps[i]=frost_native_cab[i];
        staged_key=key;staged|=2u;
    }
    if(staged){__sync_synchronize();nam_stage=NAM_FADING;}
}
#endif
