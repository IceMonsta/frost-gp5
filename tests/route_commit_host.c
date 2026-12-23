/* The silent route commit (engine/chain.c): in a block of its own, and with a commit hook whose work is
 * spread over several blocks, like the firmware's overlay copy. Records the deferral and every step's budget. */
static unsigned rc_steps_set,rc_steps_left,rc_defer,rc_hook_calls,rc_hook_deferred,rc_step_calls,rc_step_budget[16];
static unsigned rc_hook_step(unsigned budget)
{
    if(rc_step_calls<16u)rc_step_budget[rc_step_calls]=budget;
    ++rc_step_calls;if(budget && rc_steps_left)--rc_steps_left;
    return rc_steps_left!=0u;
}
#define FROST_ROUTE_COMMIT_HOOK(s) ((void)(s),++rc_hook_calls,rc_hook_deferred+=rc_defer,rc_steps_left=rc_defer?rc_steps_set:0u)
#define FROST_ROUTE_COMMIT_DEFER(on) (rc_defer=(on))
#define FROST_ROUTE_COMMIT_STEP(budget) rc_hook_step(budget)
#define FROST_OVL_COPY_BLOCK 2048u
#include "../engine/bundle.c"
#include <string.h>
#if defined(_WIN32)
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
static FrostChain frost_chain;
/* Slot 0 plays an EQ (flat); commit steps as given. */
API int rc_init(unsigned steps)
{
    unsigned types[FROST_SLOT_COUNT],i;
    for(i=0;i<FROST_SLOT_COUNT;++i)types[i]=i?FROST_EMPTY:FROST_EQ;
    memset(&frost_chain,0,sizeof frost_chain);frost_chain_init(&frost_chain);frost_chain_commit_alone=1;
    rc_steps_set=steps;rc_steps_left=rc_defer=rc_hook_calls=rc_hook_deferred=rc_step_calls=0;
    return frost_chain_configure(&frost_chain,types,FROST_SLOT_COUNT) && frost_chain_enable(&frost_chain,0,1);
}
API int rc_route(unsigned first,unsigned second)
{
    unsigned types[FROST_SLOT_COUNT],order[FROST_SLOT_COUNT],i;
    for(i=0;i<FROST_SLOT_COUNT;++i){order[i]=i;types[i]=i==0u?first:i==1u?second:FROST_EMPTY;}
    return frost_chain_request_route(&frost_chain,types,order,0);
}
API int rc_block(const float *in,float *out){return frost_chain_process_guarded(&frost_chain,in,out,64,0);}
API unsigned rc_transition(void){return frost_chain.transition;}
API unsigned rc_type(unsigned i){return frost_chain.slots[i].type;}
API unsigned rc_stat(unsigned i)   /* 0 hook calls, 1 deferred hook calls, 2 step calls, 3 defer now, 4+k step k budget */
{return i==0?rc_hook_calls:i==1?rc_hook_deferred:i==2?rc_step_calls:i==3?rc_defer:i-4u<16u?rc_step_budget[i-4u]:0u;}
