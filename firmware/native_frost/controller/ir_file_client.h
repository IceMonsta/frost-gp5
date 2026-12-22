#ifndef FROST_IR_FILE_CLIENT_H
#define FROST_IR_FILE_CLIENT_H
#include "preset_store.h"
#include "firmware/protocol/ir_wire.h"
#include "ir_normalize.h"
/* CAB numbers are controller asset references, not DSP parameters. */
static uint16_t ir_cabs[FROST_SLOT_COUNT];
typedef struct {
    unsigned state,awaiting,slot,next,count,op,recover,retries,dsp_state;
    uint32_t crc,record,next_check,epoch,held_crc[FROST_SLOT_COUNT],source_crc,normal_scale;
    unsigned held_cab[FROST_SLOT_COUNT],types[FROST_SLOT_COUNT],error[FROST_SLOT_COUNT];
    uint8_t saved[112];unsigned bytes;
} FrostIrFileClient;
static FrostIrFileClient ir_file_client;
static void ir_file_client_init(const FrostEditor *e)
{unsigned i;FrostIrFileClient *c=&ir_file_client;c->state=c->awaiting=c->next_check=0;c->recover=1;c->retries=0;c->dsp_state=FROST_IR_IDLE;c->epoch=files_epoch;for(i=0;i<FROST_SLOT_COUNT;++i){c->error[i]=0;c->held_cab[i]=65;c->held_crc[i]=0;c->types[i]=e->types[i];}}
static int ir_file_cancel(FrostEditor *e){(void)e;return 0;}
static unsigned nam_model_wanted;
static void nam_service(unsigned model,unsigned cab,uint32_t record,uint32_t record_crc);
static unsigned ir_file_next(FrostEditor *e,uint8_t *p,uint32_t now)
{
    FrostIrFileClient *c=&ir_file_client;unsigned i,cab=1u;uint32_t r=0,crc=0;(void)p;
    c->recover=0;
    if(!editor_editable(e) || editor_pending(e))return 0;
    for(i=0;i<FROST_SLOT_COUNT;++i){
        if(e->types[i]!=c->types[i]){c->error[i]=0;c->types[i]=e->types[i];ir_cabs[i]=e->types[i]==FROST_FCM?1u:0u;}   /* NAM: the built-in cab */
        if(e->types[i]==FROST_FCM)cab=ir_cabs[i];
        if(e->types[i]==FROST_IR && !crc)r=ir_cabs[i]?store_ir_record(ir_cabs[i]-1u,&crc):0;
        c->held_cab[i]=ir_cabs[i];c->held_crc[i]=crc;
    }
    c->next_check=now;
#ifdef FROST_IR_LINK
    nam_service(nam_model_wanted,cab,r,crc);
#endif
    return 0;
}
static int ir_file_reply(FrostEditor *e,const uint8_t *p,unsigned n){(void)e;(void)p;(void)n;ir_file_client.awaiting=0;return 1;}
#endif
