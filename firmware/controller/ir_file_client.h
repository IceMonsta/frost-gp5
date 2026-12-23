#ifndef FROST_IR_FILE_CLIENT_H
#define FROST_IR_FILE_CLIENT_H
#include "preset_store.h"
#include "firmware/protocol/ir_wire.h"
#include "ir_normalize.h"
/* CAB numbers are controller asset references, not DSP parameters. An IR block's: 0 built in, 1.. IR files.
 * A NAM's: 0 none (the IR block is the cabinet); a full preset of before the separate block keeps 1, built in
 * (preset_store.h). */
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
#ifdef FROST_IR_LINK
static volatile unsigned nam_ir_on,nam_ir_block;
static void nam_service(unsigned model,unsigned cab,uint32_t record,uint32_t record_crc);
#endif
static unsigned ir_file_next(FrostEditor *e,uint8_t *p,uint32_t now)
{
    FrostIrFileClient *c=&ir_file_client;unsigned i,cab=0,nam=FROST_SLOT_COUNT,ir=FROST_SLOT_COUNT;uint32_t r=0,crc=0;(void)p;
    c->recover=0;
    if(!editor_editable(e) || editor_pending(e))return 0;
    for(i=0;i<FROST_SLOT_COUNT;++i){
        if(e->types[i]!=c->types[i]){c->error[i]=0;c->types[i]=e->types[i];ir_cabs[i]=0;}
        if(e->types[i]==FROST_NAM)nam=i;else if(e->types[i]==FROST_IR)ir=i;
    }
    if(ir<FROST_SLOT_COUNT){
        if(nam<FROST_SLOT_COUNT)ir_cabs[nam]=0;   /* the IR block is the cabinet now */
        cab=1u;
        if(ir_cabs[ir])r=store_ir_record(ir_cabs[ir]-1u,&crc);
    }else if(nam<FROST_SLOT_COUNT)cab=ir_cabs[nam];
    for(i=0;i<FROST_SLOT_COUNT;++i){c->held_cab[i]=ir_cabs[i];c->held_crc[i]=i==ir?crc:0;}
    c->next_check=now;
#ifdef FROST_IR_LINK
    nam_ir_on=ir<FROST_SLOT_COUNT && e->desired_enabled[ir] && !globals.cab_override;nam_ir_block=ir<FROST_SLOT_COUNT;
    nam_service(nam_model_wanted,cab,r,crc);
#else
    (void)cab;(void)r;
#endif
    return 0;
}
static int ir_file_reply(FrostEditor *e,const uint8_t *p,unsigned n){(void)e;(void)p;(void)n;ir_file_client.awaiting=0;return 1;}
#endif
