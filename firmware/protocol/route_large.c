/* Route-write path for the DSP main loop, executed from LARGE RAM (F3,
 * 2026-12-07). Included after slots.c. These are copies of
 * frost_route_command, frost_route_apply, frost_slots_request_route,
 * frost_route_snapshot (slots.c) and frost_chain_request_route
 * (engine/chain.c) with the same behaviour; tests/test_route_large.py runs
 * both on random request sequences and compares replies and chain state.
 *
 * Why copies: on the pedal the flash path cost 84-112k cycles between audio
 * blocks (cold code-flash lines, ~2.4k cycles each) and made route removals
 * late. Moving the originals out of DSP code flash instead shifted the per-
 * block IR-link code after them and raised every audio block by ~11k cycles,
 * so the originals stay in place for fw_command and route status.
 *
 * FROST_DSP_RAM keeps the clear and copy loops as loops (no call to the flash
 * memset). Host builds: plain functions. Keep in step with the originals. */
#ifndef FROST_ROUTE_LARGE_C
#define FROST_ROUTE_LARGE_C
#if defined(FROST_ROUTE_ADMIT_LARGE)
#define FROST_ROUTE_LARGE_ADMIT(types) FROST_ROUTE_ADMIT_LARGE(types)
#elif defined(FROST_ROUTE_ADMIT)
#define FROST_ROUTE_LARGE_ADMIT(types) FROST_ROUTE_ADMIT(types)
#endif
int frost_chain_request_route_large(FrostChain *s,const unsigned *types,const unsigned *order,unsigned pre_count);
FROST_DSP_RAM int frost_chain_request_route_large(FrostChain *s,const unsigned *types,const unsigned *order,unsigned pre_count)
{
    unsigned i,irs=0,delays=0,mods=0,reverbs=0,mask=0,changed=pre_count!=s->pre_count;FROST_ANTDLY_DECL
    unsigned next_types[FROST_SLOTS],next_order[FROST_SLOTS];
    if(s->transition || !types || !order || pre_count>FROST_SLOTS)return 0;
    for(i=0;i<FROST_SLOTS;++i){
        if(types[i]!=FROST_EMPTY && !frost_effect_find(types[i]))return 0;
#ifndef FROST_NATIVE_48K
        if(types[i]==FROST_IR && ++irs>FROST_IR_WORKSPACES)return 0;
#else
        if((types[i]==FROST_IR || types[i]==FROST_FCM) && ++irs>1u)return 0;   /* the controller runs one cab */
#endif
        if(frost_type_is_delay(types[i]) && (!frost_chain_delay_available(s,types[i]) || ++delays>FROST_DELAY_WORKSPACES))return 0;
        if(frost_type_is_modulation(types[i]) && (!s->modulation_pool || ++mods>FROST_MOD_WORKSPACES))return 0;
        if(frost_type_is_reverb(types[i]) && (!s->reverb_workspace || ++reverbs>FROST_REVERB_WORKSPACES))return 0;
        if(order[i]>=FROST_SLOTS || (mask&(1u<<order[i])))return 0;
        mask|=1u<<order[i];
#ifndef FROST_ANTDLY_IN_ADMISSION
        FROST_ANTDLY_STEP(ants,types[i]);
#endif
        if(types[i]!=s->slots[i].type || order[i]!=s->order[i])changed=1;
        next_types[i]=types[i];next_order[i]=order[i];
    }
#ifndef FROST_ANTDLY_IN_ADMISSION
    if(FROST_ANTDLY_REFUSES(ants))return 0;
#endif
#ifdef FROST_CONTROLLER_DELAY
    if(!frost_chain_audio_streams_fit(irs,delays))return 0;
#endif
    if(!changed)return 1;
    for(i=0;i<FROST_SLOTS;++i){s->pending_types[i]=next_types[i];s->pending_order[i]=next_order[i];}
    s->pending_preset_active=0;
    s->pending_policy_slot=FROST_SLOTS;s->pending_policy_value=0;
    s->pending_pre_count=pre_count;s->fade_position=0;s->transition=FROST_ROUTE_OUT;
    return 1;
}
unsigned frost_slots_request_route_large(FrostSlotProtocol *s,FrostChain *chain,
    const unsigned *types,const unsigned *order,unsigned pre_count,uint32_t expected_revision);
FROST_DSP_RAM unsigned frost_slots_request_route_large(FrostSlotProtocol *s,FrostChain *chain,
    const unsigned *types,const unsigned *order,unsigned pre_count,uint32_t expected_revision)
{
    if(frost_chain_transition(chain))return FROST_SLOT_BUSY;
    if(expected_revision!=s->revision)return FROST_SLOT_STALE_REVISION;
    if(s->revision==UINT32_MAX)return FROST_SLOT_REVISION_EXHAUSTED;
#ifdef FROST_ROUTE_LARGE_ADMIT
    if(!FROST_ROUTE_LARGE_ADMIT(types))return FROST_SLOT_CHAIN_FULL;
#endif
#ifdef FROST_LOAD_ADMIT
    unsigned lite=0;
    {unsigned i,modes[FROST_SLOTS];frost_slots_modes(chain,types,modes);
     if(!frost_load_fits_modes(types,modes)){
         for(i=0;i<FROST_SLOTS;++i)if(types[i]==FROST_FCM && chain->slots[i].type!=FROST_FCM){modes[i]=1u;lite|=1u<<i;}
         if(!lite || !frost_load_fits_modes(types,modes))return FROST_SLOT_DSP_LIMIT;
     }}
#endif
    if(!frost_chain_request_route_large(chain,types,order,pre_count))return FROST_SLOT_BAD_ROUTE;
#ifdef FROST_LOAD_ADMIT
    chain->pending_policy_value=lite;
#endif
    if(s->revision!=UINT32_MAX)++s->revision;   /* frost_slots_legacy_changed */
    s->cached=0;return FROST_SLOT_APPLIED;
}
void frost_route_snapshot_large(const FrostSlotProtocol *s,const FrostChain *chain,
    uint8_t *reply,unsigned cmd,uint32_t token,unsigned status,unsigned valid);
FROST_DSP_RAM void frost_route_snapshot_large(const FrostSlotProtocol *s,const FrostChain *chain,
    uint8_t *reply,unsigned cmd,uint32_t token,unsigned status,unsigned valid)
{
    unsigned i;
    for(i=0;i<FROST_ROUTE_STATUS_REPLY_BYTES;++i)reply[i]=0;
    reply[0]=(uint8_t)cmd;reply[1]=(uint8_t)(cmd>>8);reply[2]=FROST_ROUTE_STATUS_REPLY_BYTES;
    frost_wire_put32(reply+4,FROST_SLOT_VERSION);frost_wire_put32(reply+8,token);
    frost_wire_put32(reply+12,status);frost_wire_put32(reply+16,s->revision);
    if(valid){
        frost_wire_put32(reply+20,chain->transition);frost_wire_put32(reply+24,chain->fade_position);
        frost_wire_put32(reply+28,chain->pre_count);
        for(i=0;i<FROST_SLOTS;++i){
            reply[32+i]=(uint8_t)chain->slots[i].type;
            reply[32+FROST_SLOTS+i]=(uint8_t)chain->order[i];
        }
    }
}
void frost_route_command_large(FrostSlotProtocol *s,FrostChain *chain,
    const uint8_t *request,unsigned bytes,uint8_t *reply);
FROST_DSP_RAM void frost_route_command_large(FrostSlotProtocol *s,FrostChain *chain,
    const uint8_t *request,unsigned bytes,uint8_t *reply)
{
    uint32_t v[FROST_SLOT_RECEIPT_WORDS];unsigned i,types[FROST_SLOTS],order[FROST_SLOTS];
    unsigned status=FROST_SLOT_BAD_FRAME,valid=0;
    for(i=0;i<FROST_SLOT_RECEIPT_WORDS;++i)v[i]=0;
    if(request && bytes>=12)v[1]=frost_wire_get32(request+8);
    if(request && bytes==FROST_ROUTE_WRITE_REQUEST_BYTES && request[0]==0x42 && request[1]==0x7f &&
       request[2]==FROST_ROUTE_WRITE_REQUEST_BYTES && !request[3]){
        for(i=0;i<FROST_ROUTE_WRITE_WORDS;++i)v[i]=frost_wire_get32(request+4+4*i);
        for(i=0;i<FROST_SLOTS;++i){types[i]=request[20+i];order[i]=request[20+FROST_SLOTS+i];}
        valid=1;
        /* frost_route_apply */
        if(v[0]!=FROST_SLOT_VERSION)status=FROST_SLOT_BAD_VERSION;
        else if(!v[1])status=FROST_SLOT_BAD_REQUEST_ID;
        else if(s->cached && v[1]==s->last_write[1]){
            status=FROST_SLOT_REPLAYED;
            if(s->cached!=FROST_CACHE_ROUTE)status=FROST_SLOT_BAD_REQUEST_ID;
            else for(i=0;i<FROST_SLOT_RECEIPT_WORDS;++i)if(v[i]!=s->last_write[i])status=FROST_SLOT_BAD_REQUEST_ID;
        }else{
            status=frost_slots_request_route_large(s,chain,types,order,v[3],v[2]);
            if(status==FROST_SLOT_APPLIED){
                for(i=0;i<FROST_SLOT_RECEIPT_WORDS;++i)s->last_write[i]=v[i];
                s->cached=FROST_CACHE_ROUTE;
                status=chain->transition?FROST_SLOT_ACCEPTED:FROST_SLOT_APPLIED;
            }
        }
    }
    frost_route_snapshot_large(s,chain,reply,FROST_ROUTE_WRITE_COMMAND,v[1],status,valid);
}
#endif
