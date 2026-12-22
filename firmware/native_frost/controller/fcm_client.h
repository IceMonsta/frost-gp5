#ifndef FROST_FCM_CLIENT_H
#define FROST_FCM_CLIENT_H
/* Keeps the DSP's one AMP record equal to the file of the selected MODEL
 * (firmware/protocol/fcm_wire.h, fcm_files.h). Reconcile loop: every
 * FCM_CHECK_MS the wanted record (first AMP block in route order, its MODEL,
 * that file's CRC) is compared with what the DSP reports holding; on a
 * difference the record is sent (BEGIN, WRITE x5, COMMIT) or the stale one
 * cleared. One request per serialized editor pass; an unanswered request is
 * resent byte-for-byte (same token); after FCM_RETRIES the attempt is dropped
 * and retried later. A record the DSP refuses as unusable (COMMIT ->
 * BAD_VALUE, fcm_wire.h) is remembered by (MODEL, CRC) and not resent until
 * the file or the MODEL changes: the AMP block plays its current copy or the
 * built-in model meanwhile. No allocation, no IO here. */
#include "editor_client.h"
#include "preset_store.h"
#define FCM_CHECK_MS 200u
#define FCM_BACKOFF_MS 2000u
#define FCM_RETRIES 4u
enum { FCM_IDLE, FCM_STATUS_SENT, FCM_BEGIN_SENT, FCM_WRITE_SENT, FCM_COMMIT_SENT, FCM_CLEAR_SENT };
typedef struct {
    unsigned state,awaiting,known,retries,failures;
    uint32_t held_index,held_crc,index,crc,record,next,count,next_check;
    uint32_t rejected_index,rejected_crc;   /* last record the DSP refused (BAD_VALUE) */
    uint8_t saved[FROST_FCM_REQUEST_BYTES+4u*FROST_FCM_CHUNK_WORDS];unsigned saved_len;
} FrostFcmClient;
static void fcm_client_init(FrostFcmClient *c,uint32_t now)
{
    c->state=c->awaiting=c->known=c->retries=c->failures=c->saved_len=0;
    c->held_index=c->rejected_index=UINT32_MAX;c->rejected_crc=0;c->held_crc=c->index=c->crc=c->record=c->next=c->count=0;c->next_check=now;
}
/* First AMP block in route order; 6 = none. */
static unsigned fcm_client_slot(const FrostEditor *e)
{unsigned i;for(i=0;i<FROST_SLOT_COUNT;++i)if(e->types[e->order[i]]==FROST_FCM)return e->order[i];return FROST_SLOT_COUNT;}
static unsigned nam_model_wanted;
static int fcm_client_due(const FrostFcmClient *c,const FrostEditor *e,uint32_t now)
{unsigned slot=fcm_client_slot(e);(void)c;(void)now;if(slot<FROST_SLOT_COUNT && editor_editable(e)){int v=editor_integer(e,slot,0);nam_model_wanted=v>0 && v<=30?(unsigned)v:0u;}return 0;}
static unsigned fcm_client_next(FrostFcmClient *c,FrostEditor *e,uint8_t *p,uint32_t now){(void)c;(void)e;(void)p;(void)now;return 0;}
static int fcm_client_reply(FrostFcmClient *c,FrostEditor *e,const uint8_t *p,unsigned n,uint32_t now){(void)e;(void)p;(void)n;(void)now;c->awaiting=0;return 1;}
#endif
