/* Overlay route planning, kept after all existing code/state for stable layout.
 * No planner flash-descriptor reads: immutable descriptors and the type
 * index are cached once at boot. Module order and loader overflow rules match
 * the original descriptor/slot scan exactly. */
FrostOvlPlanCache frost_ovl_plan_cache FROST_RAM_TAIL_APPEND;
FROST_XCODE_TAIL FROST_NOINLINE FROST_COLD __attribute__((aligned(8))) void frost_ovl_plan_init(void)
{
    unsigned i;
    for(i=0;i<FROST_EFFECTS;++i)frost_ovl_plan_cache.index[i]=0;
    for(i=0;i<FROST_OVL_MODULE_COUNT;++i){
        const volatile FrostOvlModule *src=&frost_ovl_modules[i];
        FrostOvlRow *dst=&frost_ovl_plan_cache.modules[i];
        uintptr_t start=(uintptr_t)src->start;
        dst->type=(uint8_t)src->type;dst->start8=(uint16_t)(start>>3);dst->size=(uint16_t)(((uintptr_t)src->end-start+7u)&~7u);
        dst->entry=(uint16_t)((uintptr_t)src->entry-start);
        if(i<FROST_OVL_RING_FIRST)frost_ovl_plan_cache.index[dst->type]=(uint8_t)(i+1u);   /* a ring part is not its type's own module */
    }
    /* Clean amp heads share DELUXE's module, and lead amp heads share JCM800's. */
    for(i=FROST_TWIN;i<=FROST_JC120;++i)frost_ovl_plan_cache.index[i]=frost_ovl_plan_cache.index[FROST_DELUXE];
    for(i=FROST_RECTIFIER;i<=FROST_5150;++i)frost_ovl_plan_cache.index[i]=frost_ovl_plan_cache.index[FROST_JCM800];
    frost_ovl_plan_cache.first=FROST_OVL_MODULE_COUNT;
#if defined(FROST_LOAD_ADMIT) && defined(__arm__) && defined(GP5_FIRMWARE)
    /* Retain the original flash tables and their addresses. */
    for(i=0;i<FROST_EFFECTS;++i)frost_load_cost_ram[i]=(uint16_t)FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_cost)[i]);
    for(i=0;i<4u;++i)frost_load_rv6_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_rv6_mode)[i]);
    for(i=0;i<2u;++i)frost_load_shimmer_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_shimmer_quality)[i]);
    for(i=0;i<2u;++i)frost_load_reverb_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_reverb_quality)[i]);
    for(i=0;i<2u;++i)frost_load_reverse_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_reverse_quality)[i]);
    for(i=0;i<2u;++i)frost_load_tape_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_tape_quality)[i]);
    for(i=0;i<2u;++i)frost_load_verbity2_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_verbity2_quality)[i]);
    for(i=0;i<2u;++i)frost_load_lofi_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_lofi_quality)[i]);
    for(i=0;i<2u;++i)frost_load_clearcoat_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_clearcoat_quality)[i]);
    for(i=0;i<2u;++i)frost_load_dualecho_ram[i]=FROST_LOAD_HUNDREDS(((const volatile uint32_t *)frost_load_dualecho_quality)[i]);
#endif
    frost_ovl_loaded_inv=0;
    for(i=0;i<FROST_OVL_MASK_WORDS-2u;++i)frost_ovl_plan_cache.loaded_inv_high[i]=0;
}
FROST_XCODE_TAIL FROST_NOINLINE FROST_COLD void frost_ovl_plan_copy_start(void)
{
    FrostOvlCopy *c=&frost_ovl_copy;
    /* The planner already found the first module the copy writes. A zero
     * budget probe therefore need not walk preceding descriptors. Empty
     * copies start at MODULE_COUNT and complete at once. */
    c->active=1;c->module=frost_ovl_plan_cache.first;c->offset=0;c->pos=(uint8_t *)frost_ovl_pool;
    if(!frost_ovl_defer)(void)frost_ovl_copy_step(UINT32_MAX);
}
/* Each module m of the set (expr: one word of it, w_), lowest first. `break` only leaves one word. */
#define FROST_OVL_EACH(m,expr) for(unsigned w_=0;w_<FROST_OVL_MASK_WORDS;++w_)for(uint32_t bits_=(expr);bits_ && ((m)=32u*w_+(unsigned)__builtin_ctz(bits_),1);bits_&=bits_-1u)
static inline __attribute__((always_inline)) unsigned frost_ovl_span(unsigned m)
{return frost_ovl_plan_cache.modules[m].size;}
/* Which of n modules go to the second pool so that each pool holds its share (bit i = module i); 0 when the first
 * holds them all, ~0 when no split works. Exact: it walks the subsets in Gray order (at most 511, RAM data only),
 * and only for chains over the first pool. web/dsp_cost.js answers the same question. */
FROST_XCODE_TAIL FROST_NOINLINE FROST_COLD static unsigned frost_ovl_split(const uint16_t *size,unsigned n)
{
    unsigned i,total=0,sum=0;
    for(i=0;i<n;++i)total+=size[i];
    if(total<=FROST_OVL_POOL)return 0;
    if(total<=FROST_OVL_POOL+FROST_OVL_POOL2)for(i=1;i<(1u<<n);++i){
        unsigned g=i^(i>>1),bit=(unsigned)__builtin_ctz(i);
        if((g>>bit)&1u)sum+=size[bit];else sum-=size[bit];
        if(sum<=FROST_OVL_POOL2 && total-sum<=FROST_OVL_POOL)return g;
    }
    return ~0u;
}
/* Called from assembly (frost_ovl_fits_cached), which counts on it using no float register. */
__attribute__((used)) FROST_XCODE_TAIL FROST_NOINLINE FROST_COLD int frost_ovl_fits_split(const unsigned *types)
{
    unsigned i,n=0,ring=frost_ovl_ring_layout(types);FrostOvlSet seen={{0}};uint16_t size[FROST_SLOTS];
    for(i=0;i<FROST_SLOTS;++i){
        unsigned t=types[i],m=t<FROST_EFFECTS?frost_ovl_module_of(t,ring):0u;   /* 2026-12-20: a ring part where the layout runs one */
        if(!m || FROST_OVL_HAS(seen,m-1u))continue;
        FROST_OVL_ADD(seen,m-1u);size[n++]=(uint16_t)frost_ovl_span(m-1u);
    }
    return frost_ovl_split(size,n)!=~0u;
}
/* Called from assembly (frost_ovl_fits_cached) for every route and preset write, with the bytes the chain's modules
 * need: ANT DELAY's rule (engine/metadata.h), then the pools. Uses no float register. */
__attribute__((used)) FROST_GAP_OR(FROST_XCODE_TAIL_APPEND) FROST_NOINLINE FROST_COLD int frost_ovl_admit_tail(const unsigned *types,unsigned need)
{
    unsigned i,ants=0;
    for(i=0;i<FROST_SLOTS;++i)ants=frost_ring_step(ants,types[i]);   /* 2026-12-20: and the tail delays' pairing */
    if(!frost_ring_admits(ants))return 0;
    /* need counts each type's own module; a chain with a tail delay beside an owner, or a DUCKVERB off the ring, loads
     * a ring part instead */
    return (need<=FROST_OVL_POOL && !frost_ring_layout_of(ants)) || frost_ovl_fits_split(types);
}
#ifdef FROST_GAP_CODE_ON
/* frost_ovl_admit_tail runs from LARGE (FROST_GAP_OR). Its 372 bytes stay as flash padding less 8: the linker adds
 * one veneer after it (frost_slots_mode_fits to frost_load_mode_cost), so the dsp-data code and tables after the
 * veneers keep their addresses (dsp-data placement is cache-sensitive). Never called. */
__attribute__((section(".frost_xcode_tail.append"),used,noinline,naked)) void frost_admit_tail_flash_gap(void)
{__asm__ volatile(".space 364");}
#endif
/* A single TREM or DIGI change can keep the other block entries when their
 * modules stay in place. The general mapper handles repacks and aliases. */
FROST_XCODE_AFTER_RODATA FROST_NOINLINE FROST_COLD void frost_ovl_map_route_blocks(void)
{
    unsigned bit=frost_ovl_plan_cache.block_map_bit;
    if(bit){
        uint32_t mask=UINT32_C(1)<<(bit-1u);
        unsigned i;
        uint32_t other=frost_ovl_plan_cache.copy_mask.w[0]&~mask;
        for(i=1;i<FROST_OVL_MASK_WORDS;++i)other|=frost_ovl_plan_cache.copy_mask.w[i];
        if(!other){
            unsigned type=frost_ovl_plan_cache.block_map_type;
            FrostOvlKernel k=frost_ovl_kernel[type];
            uintptr_t offset=type==FROST_DD3?(uintptr_t)frost_dd3_block-(uintptr_t)frost_dd3_sample:
                (uintptr_t)frost_tr2_block-(uintptr_t)frost_tr2_sample;
            FrostBlockFn block=k?(FrostBlockFn)((uintptr_t)k+offset):0;
            frost_ovl_block[type]=block;
            if(type==FROST_DD3)frost_dd3_block_kernel=block;
            return;
        }
    }
    frost_ovl_map_blocks();
}
FROST_XCODE_AFTER_RODATA FROST_NOINLINE FROST_COLD int frost_ovl_begin_plan(const FrostOvlSet *want)
{
    unsigned i,type=FROST_EMPTY;
    uint64_t low=~(want->w[0]|(uint64_t)want->w[1]<<32),changed=frost_ovl_loaded_inv^low;
    uint32_t other=0;
    for(i=2;i<FROST_OVL_MASK_WORDS;++i){
        uint32_t inv=~want->w[i];
        other|=frost_ovl_plan_cache.loaded_inv_high[i-2u]^inv;
        frost_ovl_plan_cache.loaded_inv_high[i-2u]=inv;
    }
    if(!changed && !other)return 0;
    uint32_t bits=(uint32_t)changed;unsigned index=0;
    if(!other && changed==(uint64_t)bits && bits && !(bits&(bits-1u))){
        index=(unsigned)__builtin_ctz(bits)+1u;
        if(index==frost_ovl_plan_cache.index[FROST_TR2])type=FROST_TR2;
        else if(index==frost_ovl_plan_cache.index[FROST_DD3])type=FROST_DD3;
    }
    frost_ovl_plan_cache.block_map_type=(uint8_t)type;
    frost_ovl_plan_cache.block_map_bit=type!=FROST_EMPTY?(uint8_t)index:0u;
    frost_ovl_loaded_inv=low;
    return 1;
}
FROST_XCODE_TAIL FROST_NOINLINE FROST_COLD void frost_ovl_plan_load(const void *chain)
{
    const FrostChain *c=(const FrostChain *)chain;
    unsigned i,m,top=0,tail_slots=0;FrostOvlSet want={{0}};
    /* The silent commit block leaves the plan to the next one (frost_route_commit_step). */
    if(frost_ovl_defer==FROST_OVL_DEFER_PLAN){frost_ovl_copy.active=FROST_OVL_PLAN_PENDING;return;}
    /* ANT DELAY's ring is the delay workspace's tail; the route commit leaves it unbound (engine/metadata.h). */
    for(i=0;i<FROST_SLOTS;++i){
        unsigned type=c->slots[i].type;
        if(type==FROST_ANTDLY)((FrostChain *)chain)->slots[i].state.antdly.ring=(FrostDelay *)c->delay_workspace;
        if(frost_ring_bind_slot(type))tail_slots|=1u<<i;
    }
    frost_ring_bind_tails((FrostChain *)chain,tail_slots);   /* 2026-12-20: tail delays and a moved DUCKVERB (engine/chain.h) */
    for(i=0;i<FROST_SLOTS;++i){
        unsigned t=c->slots[i].type,index;
        if(t<FROST_EFFECTS && (index=frost_ovl_module_of(t,(frost_ring_owner!=0)|(frost_duckverb_rev!=0)<<1))!=0u)   /* as bound: ring parts */
            FROST_OVL_ADD(want,index-1u);
    }
    if(!frost_ovl_begin_plan(&want))return;
    /* Keep pointer-sized stores. The GP-5's memset fallback clears one byte
     * per iteration, which is costly in the first silent commit block. */
    FrostOvlKernel volatile *kernel=frost_ovl_kernel;
    for(i=0;i<FROST_EFFECTS;++i)kernel[i]=0;
    frost_nam_block_kernel=0;frost_amphead_block_kernel=0;frost_sl100_block_kernel=0;
    frost_ovl_plan_cache.first=FROST_OVL_MODULE_COUNT;
    /* Keep: wanted modules already intact in the pool stay where they are; each new
     * one goes into the first free gap. Modules no longer wanted stay usable until a
     * new module overlaps them. If any new module finds no gap, fall back to the
     * packed loader (module order, split over the two pools as admission found). */
    {
        /* Intervals of the wanted modules in the pool (at most one per slot). Each
         * new module goes to the lowest free candidate: a pool's start or a module end. */
        FrostOvlSet used,fresh={{0}};
        unsigned lo[FROST_SLOTS],hi[FROST_SLOTS],k=0,kept,full=0;
        for(i=0;i<FROST_OVL_MASK_WORDS;++i)used.w[i]=frost_ovl_plan_cache.placed.w[i]&want.w[i];
        FROST_OVL_EACH(m,used.w[w_]){lo[k]=frost_ovl_plan_cache.at[m];hi[k]=lo[k]+frost_ovl_span(m);++k;}
        kept=k;
        FROST_OVL_EACH(m,want.w[w_]&~used.w[w_]){   /* the body only adds the module at hand to `used` */
            unsigned size,best=FROST_OVL_POOL+FROST_OVL_POOL2,j,q;
            if(full)break;
            size=frost_ovl_span(m);
            for(q=0;q<=k+1u;++q){
                unsigned at=q<k?hi[q]:q==k?0u:FROST_OVL_POOL,clear=1;
                if(at>=best || size>(at<FROST_OVL_POOL?FROST_OVL_POOL:FROST_OVL_POOL+FROST_OVL_POOL2)-at)continue;
                for(j=0;j<k;++j)if(at<hi[j] && lo[j]<at+size){clear=0;break;}
                if(clear)best=at;
            }
            if(best>=FROST_OVL_POOL+FROST_OVL_POOL2 || k>=FROST_SLOTS){full=1;break;}
            frost_ovl_plan_cache.at[m]=(uint16_t)best;lo[k]=best;hi[k]=best+size;++k;
            FROST_OVL_ADD(used,m);FROST_OVL_ADD(fresh,m);
        }
        if(full){   /* packed fallback: rewrites the pools */
            frost_ovl_plan_cache.block_map_bit=0;
            uint16_t size[FROST_SLOTS];unsigned n=0,second,next[2]={0u,FROST_OVL_POOL};
            FROST_OVL_EACH(m,want.w[w_])size[n++]=(uint16_t)frost_ovl_span(m);   /* at most one per slot */
            second=frost_ovl_split(size,n);
            for(i=0;i<FROST_OVL_MASK_WORDS;++i)used.w[i]=fresh.w[i]=0;
            n=0;
            FROST_OVL_EACH(m,want.w[w_]){
                /* no split (a chain admission refuses): the first pool, then the second, and what is left overflows */
                unsigned p=second!=~0u?(second>>n)&1u:size[n]>FROST_OVL_POOL-next[0]?1u:0u;
                if(size[n]>(p?FROST_OVL_POOL+FROST_OVL_POOL2:FROST_OVL_POOL)-next[p]){++frost_ovl_overflows;++n;continue;}
                frost_ovl_plan_cache.at[m]=(uint16_t)next[p];FROST_OVL_ADD(used,m);FROST_OVL_ADD(fresh,m);
                next[p]+=size[n++];
            }
            frost_ovl_plan_cache.placed=used;
        }else{   /* modules no longer wanted stay usable unless a new one overlaps them */
            FrostOvlSet stale;
            for(i=0;i<FROST_OVL_MASK_WORDS;++i)stale.w[i]=frost_ovl_plan_cache.placed.w[i]&~want.w[i];
            FROST_OVL_EACH(m,stale.w[w_]){
                unsigned b,e,j;b=frost_ovl_plan_cache.at[m];e=b+frost_ovl_span(m);
                for(j=kept;j<k;++j)if(b<hi[j] && lo[j]<e){stale.w[m>>5]&=~(UINT32_C(1)<<(m&31u));break;}
            }
            for(i=0;i<FROST_OVL_MASK_WORDS;++i)frost_ovl_plan_cache.placed.w[i]=used.w[i]|stale.w[i];
        }
        frost_ovl_plan_cache.copy_mask=fresh;
        FROST_OVL_EACH(m,used.w[w_]){
            const FrostOvlRow *o;uint8_t *at_pos;uintptr_t start;unsigned n;
            o=&frost_ovl_plan_cache.modules[m];n=o->size;start=(uintptr_t)o->start8<<3;at_pos=frost_ovl_at(frost_ovl_plan_cache.at[m]);
            if(n && FROST_OVL_HAS(fresh,m) && frost_ovl_plan_cache.first==FROST_OVL_MODULE_COUNT)frost_ovl_plan_cache.first=m;
            frost_ovl_kernel[o->type]=(FrostOvlKernel)(uintptr_t)(at_pos+o->entry);
            if(o->type==FROST_DELUXE)for(i=FROST_TWIN;i<=FROST_JC120;++i)frost_ovl_kernel[i]=frost_ovl_kernel[o->type];
            if(o->type==FROST_JCM800)for(i=FROST_RECTIFIER;i<=FROST_5150;++i)frost_ovl_kernel[i]=frost_ovl_kernel[o->type];
            /* one amp block pointer: the clean block if ampheads is loaded (it hands lead voices to ampleads), else the lead block */
            if(o->type==FROST_DELUXE)frost_amphead_block_kernel=(FrostBlockFn)(uintptr_t)(at_pos+((uintptr_t)frost_amphead_block-start));
            if(o->type==FROST_JCM800 && !FROST_OVL_HAS(want,frost_ovl_plan_cache.index[FROST_DELUXE]-1u))frost_amphead_block_kernel=(FrostBlockFn)(uintptr_t)(at_pos+((uintptr_t)frost_amplead_block-start));
            if(o->type==FROST_NAM)frost_nam_block_kernel=(FrostBlockFn)(uintptr_t)(at_pos+((uintptr_t)frost_nam_block-start));
            if(o->type==FROST_SL100)frost_sl100_block_kernel=(FrostBlockFn)(uintptr_t)(at_pos+((uintptr_t)frost_sl100_block-start));
            n+=frost_ovl_plan_cache.at[m];if(n>top)top=n;
        }
    }
    frost_ovl_loaded_bytes=top;
    /* ...and the block map and copy start to the one after (frost_route_commit_step). */
    if(frost_ovl_defer==FROST_OVL_DEFER_MAP){frost_ovl_copy.active=FROST_OVL_MAP_PENDING;return;}
    frost_ovl_map_route_blocks();frost_ovl_copy_start();
#if defined(__arm__) && defined(GP5_FIRMWARE)
    /* Keep the later flash addresses pinned after the ring-binding change
     * (the two commit-step deferrals took 48 bytes of this). */
    __asm__ volatile("b 1f\n\t.space 24\n1:" ::: "memory");
#endif
    __asm__ volatile("dsb\nisb" ::: "memory");
}
