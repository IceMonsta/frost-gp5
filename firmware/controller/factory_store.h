#ifndef FROST_FACTORY_STORE_H
#define FROST_FACTORY_STORE_H
/* First-use copy into ordinary editable preset storage; main loop only.
 * The persistent marker prevents deleted presets reappearing on reboot.
 * Existing preset groups are never replaced during an upgrade. */
#include "factory_bank.h"
#define FROST_FACTORY_GROUPS ((FROST_FACTORY_COUNT+FROST_PST_SLOTS-1u)/FROST_PST_SLOTS)
#define FROST_FACTORY_WAIT_MS 20000u    /* a write that never gets done must not hold the pedal at its start */
static unsigned factory_error,factory_checked,factory_writes,factory_waiting;static uint32_t factory_since;
static void factory_store_init(void){factory_error=factory_checked=factory_writes=factory_waiting=0;}
/* 1 = not done yet. The background writer (save_service) writes one file at a time out of store_buf. */
static int factory_store_tick(uint32_t now)
{
    static const char letters[]={FROST_PST_LETTER,'n','t'};   /* the last two: earlier versions of regular Frost */
    unsigned group,k,i,changed;uint32_t old;char name[8];
    if(globals.factory_state==1u || factory_error)return 0;
    if(store_job.step || globals_due || (files_host_written && (uint32_t)(now-files_host_write_ms)<FROST_STORE_GUARD_MS)){
        if(!factory_waiting){factory_waiting=1;factory_since=now;}
        if((uint32_t)(now-factory_since)<FROST_FACTORY_WAIT_MS)return 1;
        factory_error=1;return 0;
    }
    factory_waiting=0;
    if(!globals.factory_state){
        for(i=0;i<sizeof letters;++i)for(group=0;group<FROST_PST_FILES;++group){
            store_group_name(name,'p','s',letters[i],group);
            if(files_find(FROST_PST_FIRM,name)){
                globals.factory_state=1;(void)globals_save(now);
                return 0; /* Existing user storage: always continue normal boot. */
            }
        }
        globals.factory_state=2;(void)globals_save(now);
        return 1;
    }
    for(group=0;group<FROST_FACTORY_GROUPS;++group){
        store_group_name(name,'p','s',FROST_PST_LETTER,group);
        old=store_group(FROST_PST_FIRM,name,FROST_PST_SLOTS*FROST_PST_BYTES);
        /* Preserve any unreadable existing group rather than overwrite it. */
        if(!old && files_find(FROST_PST_FIRM,name)){factory_error=1;return 0;}
        for(k=0;k<FROST_PST_SLOTS*FROST_PST_BYTES;++k)store_buf[k]=old?FROST_FILE_AT(old)[k]:0;
        changed=0;
        for(i=group*FROST_PST_SLOTS;i<FROST_FACTORY_COUNT && i<(group+1u)*FROST_PST_SLOTS;++i){
            unsigned at=(i%FROST_PST_SLOTS)*FROST_PST_BYTES,zero=1,erased=1;
            for(k=0;k<FROST_PST_BYTES;++k){if(store_buf[at+k])zero=0;if(store_buf[at+k]!=255u)erased=0;}
            if(!zero && !erased)continue; /* Includes edits made after an interrupted setup. */
#if FROST_SLOT_COUNT==9u
            store_expand_factory_record(frost_factory_data+frost_factory_offsets[i],store_buf+at);
            if(!store_convert_record(store_buf+at,store_buf+at)){factory_error=1;return 0;}
#else
            factory_error=1;return 0;   /* This bank requires the nine-slot format. */
#endif
            changed=1;
        }
        if(changed){if(factory_writes++>=FROST_FACTORY_GROUPS || !store_write_group(FROST_PST_FIRM,name,FROST_PST_SLOTS*FROST_PST_BYTES)){factory_error=1;return 0;}return 1;}
    }
    if(globals.last_preset==255u && store_preset(0))globals.last_preset=0;
    globals.factory_state=1;(void)globals_save(now);
    return 0;
}
#endif
