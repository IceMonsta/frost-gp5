#define _CRT_SECURE_NO_WARNINGS 1
/* Writes web/effects-48k.json from the firmware's own control catalog (the same
 * names, ranges, steps and labels the pedal screen uses) and its DSP load table
 * (engine/load_budget.h): "dsp" holds the block deadline, the empty chain's cost and
 * the admission limit in cycles; an effect's "load" is what the pedal counts when it is
 * added, "loadBy" the cost for each position of its QUALITY / MODE.
 * "rooms" says how many effects of each workspace class fit at once (metadata.h: none, IR, delay,
 * modulation, reverb) and an effect's "room" is its class. "ringTail" marks ANT DELAY, which takes the delay
 * ring's tail, and "leavesTail" the delay-class effects that leave it free (it may join one of them). "tailDelay" marks the
 * delays that can run in the ring's free end beside one "tailOwner" (2026-12-20, metadata.h frost_ring_step); "duckMoves"
 * marks DUCKVERB, which may play from the reverb workspace instead (metadata.h frost_ring_duck_moves). Built and run by
 * tools/export_effects.py. */
#define FROST_MOD_WORKSPACES 3u   /* as the release build (--ir-link) */
#include <stdint.h>
#include <stdio.h>
#include "../engine/control_catalog.h"
#include "../engine/chain.h"
#include "../engine/load_budget.h"
#define BLOCK_CYCLES 255808u   /* 64 samples at 48 kHz */
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
static void str(FILE *f,const char *s){fputc('"',f);for(;s && *s;++s){if(*s=='"'||*s=='\\')fputc('\\',f);fputc(*s,f);}fputc('"',f);}
API int export_effects(const char *path)
{
    FILE *f=fopen(path,"w");unsigned t,p,k,c;
    if(!f)return 0;
    fprintf(f,"{\n \"categories\": [");
    for(c=0;c<FROST_CATEGORIES;++c){if(c)fputc(',',f);str(f,frost_category_names[c]);}
    fprintf(f,"],\n \"colors\": [");
    for(c=0;c<FROST_CATEGORIES;++c)fprintf(f,"%s\"#%06lX\"",c?",":"",frost_category_rgb[c]);
    fprintf(f,"],\n \"picker\": [");
    for(c=0;c<FROST_CATEGORIES;++c){
        fprintf(f,"%s[",c?",":"");
        for(k=frost_picker_start[c];k<frost_picker_start[c+1];++k)fprintf(f,"%s%u",k>frost_picker_start[c]?",":"",(unsigned)frost_picker_types[k]);
        fputc(']',f);
    }
    fprintf(f,"],\n \"dsp\": {\"block\": %u, \"base\": %lu, \"limit\": %lu},\n \"rooms\": [0, %u, %u, %u, %u],\n \"effects\": {\n",BLOCK_CYCLES,(unsigned long)FROST_LOAD_BASE_CYCLES,(unsigned long)FROST_LOAD_BUDGET_CYCLES,(unsigned)FROST_IR_WORKSPACES,(unsigned)FROST_DELAY_WORKSPACES,(unsigned)FROST_MOD_WORKSPACES,(unsigned)FROST_REVERB_WORKSPACES);
    for(t=0;t<FROST_EFFECTS;++t){
        const FrostControlEffect *e=&frost_control_effects[t];
        fprintf(f,"  \"%u\": {\"short\": ",t);str(f,e->short_name);fprintf(f,", \"name\": ");str(f,e->name);
        fprintf(f,", \"category\": %u, \"load\": %lu",frost_type_category(t),(unsigned long)frost_load_cost[t]);
        if(frost_type_workspace(t))fprintf(f,", \"room\": %u",frost_type_workspace(t));
        if(t==FROST_ANTDLY)fprintf(f,", \"ringTail\": true");   /* ANT DELAY: the delay ring's tail (metadata.h frost_antdly_step) */
        else if(frost_antdly_partner_ok(t))fprintf(f,", \"leavesTail\": true");
        if(frost_ring_tail_ok(t))fprintf(f,", \"tailDelay\": true");        /* 2026-12-20: runs in the ring's free end beside an owner */
        else if(frost_ring_owner_ok(t))fprintf(f,", \"tailOwner\": true");  /* leaves room for a tail delay (metadata.h frost_ring_step) */
        if(t==FROST_DUCKVERB)fprintf(f,", \"duckMoves\": true");   /* 2026-12-20 (option 2): may play from the reverb workspace (metadata.h frost_ring_duck_moves) */
        p=frost_load_mode_param(t);
        if(p<e->count && e->p[p].labels){
            fprintf(f,", \"loadBy\": {\"param\": %u, \"costs\": [",p);
            for(k=0;k<=(unsigned)(e->p[p].maximum-e->p[p].minimum);++k)fprintf(f,"%s%lu",k?", ":"",100ul*(unsigned long)frost_load_mode_cost(t,k));   /* hundreds of cycles -> cycles, like "load" */
            fprintf(f,"]}");
        }
        /* NAM: `shaped` cycles once a control in `flat` leaves its [parameter, low, high] (load_budget.h frost_load_nam_mode);
         * `offDsp`: the model and the cab play on the controller, which the DSP's percent does not count. */
        if(t==FROST_NAM)fprintf(f,", \"shaped\": %lu, \"flat\": [[3, 0, 0], [4, 0, 0], [5, 0, 0], [7, 0, 19], [8, 19999, 20000]], \"offDsp\": true",100ul*(unsigned long)frost_load_mode_cost(t,1u));
        fprintf(f,", \"params\": [");
        for(p=0;p<e->count;++p){
            const FrostControlParameter *q=&e->p[p];
            fprintf(f,"%s{\"name\": ",p?", ":"");str(f,q->name);fprintf(f,", \"unit\": ");str(f,q->unit);
            fprintf(f,", \"min\": %d, \"max\": %d, \"step\": %d, \"initial\": %d, \"scale\": %d",q->minimum,q->maximum,q->step,q->initial,q->scale);
            if(q->labels){fprintf(f,", \"labels\": [");for(k=0;k<=(unsigned)(q->maximum-q->minimum);++k){if(k)fputc(',',f);str(f,q->labels[k]);}fputc(']',f);}
            fputc('}',f);
        }
        fprintf(f,"]}%s\n",t+1<FROST_EFFECTS?",":"");
    }
    fprintf(f," }\n}\n");fclose(f);return 1;
}
