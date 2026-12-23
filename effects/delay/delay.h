#ifndef FROST_DELAY_H
#define FROST_DELAY_H
#include <stdint.h>
#include <string.h>
/* One caller-owned mono ring, fixed 48 kHz. No bulk clear in reset.
 * Valid samples are tracked so stale/uninitialized storage is never read. */
#define FROST_DELAY_SAMPLES 22052u
/* 31b: the ring holds 16-bit words. The generic delay and DM-2 store IEEE
 * binary16 (full rate, 11-bit significand, relative error <= 2^-12, about
 * -72 dB, wet path only); DD-3, TAPE and PING store fixed-point int16.
 * Nine slots (2026-12-01): DD-3, TAPE and PING run their echo path at 24,000 Hz
 * (frost_dr_*), so 800 ms is 17,640 samples (plus the interpolation neighbour and
 * one spare). 88,220 -> 70,812 -> 66,716 -> 44,188 B.
 * One delay-class instance owns the object at a time. */
#define FROST_DELAY_PCM 19204u   /* 800 ms at 24 kHz */
/* Storage words (>= PCM and >= SAMPLES); the spare tail keeps the target's field offsets in
 * the encoding class of the original layout (boot-adjacent code size): position
 * sits at 0xAC90 = (0x2B << 10) + 0x90, like 0x11490 = (0x45 << 10) + 0x90 and 0x10490 before.
 * Any other count moves the boot region. */
#define FROST_DELAY_WORDS 22088u
#define FROST_DELAY_RESET_BASE 0xAC00u   /* offsetof(FrostDelay,position) - 0x90 (engine/effect.c delay_reset) */
/* Half-rate state of the int16 delays (in the shared ring, so instance sizes and the
 * chain layout stay as they are): phase, the two previous inputs, and the last three
 * half-rate echo samples of each output stream (a; b: PING's second stream). */
typedef struct { uint32_t phase; float x1,x2,a[3],b[3]; } FrostDelayRate;
typedef struct {
    union { uint16_t half[FROST_DELAY_SAMPLES]; int16_t pcm[FROST_DELAY_WORDS]; } line;
    unsigned position,valid;
    float distance;
    FrostDelayRate rate;
} FrostDelay;
/* 2026-12-20: tail delays (engine/metadata.h frost_ring_tail_ok). DIGI, TAPE, BBD and PING beside a ring owner run in
 * the ring's free end: the chain's binder (frost_ring_bind, engine/chain.h) clears their ring pointer (so their
 * resident resets never touch the owner's header) and points frost_ring_owner at the owner's FrostInstance; their
 * kernels then work in the owner's ring words [start .. start + frost_ring_tail_len) with this view in their own slot
 * state. start follows the owner's QUALITY every block (VERBITY2/CLEARCOAT STD leave more room); a new start, or a reset
 * (distance 0) after an echo was recorded, starts an empty view. One 4-byte pointer: LARGE had 4 bytes left. */
typedef struct { unsigned start,pos,valid; FrostDelayRate rate; } FrostRingView;
extern const unsigned *frost_ring_owner;   /* the owner's FrostInstance (its type first), or 0: no tail delay */
#define FROST_RING_OWNER_TARGET 1u         /* FrostInstance.target, in words (engine/effect.h checks) */
#define FROST_RING_OWNER_STATE 24u         /* FrostInstance.state (the owner's ring pointer first), in words */
/* The ring an int16 echo path works in for one block: the shared ring's start and header (one delay-class block) or
 * the free end beside an owner (a tail delay). Copied in and out once a block. */
typedef struct { int16_t *pcm; unsigned pos,valid,len; } FrostRingRun;
#include "../../engine/metadata.h"
typedef char FrostRingWords[(FROST_RING_WORDS==FROST_DELAY_WORDS)?1:-1];

/* One full-rate sample in: on odd phases returns 1 with the decimated input
 * u = 0.25 x[n-2] + 0.5 x[n-1] + 0.25 x[n] (one half-rate step to run). */
static inline __attribute__((always_inline)) unsigned frost_dr_in(FrostDelayRate *r,float x,float *u)
{unsigned odd=r->phase;if(odd)*u=0.25f*r->x2+0.5f*r->x1+0.25f*x;r->x2=r->x1;r->x1=x;r->phase=!odd;return odd;}
/* One full-rate output of a half-rate stream h (newest first): the half-band midpoint
 * (9 (h1 + h2) - (h3 + h0)) / 16 when a new sample h0 arrived (odd), else h2. The
 * resampling makes every echo 4 full-rate samples (0.09 ms) later than its time; the
 * spacing of the repeats stays exact (compensating in the ring would shorten the
 * feedback loop and make later repeats drift early). */
static inline __attribute__((always_inline)) float frost_dr_out(float *h,float h0,unsigned odd)
{float y;if(!odd)return h[1];y=0.0625f*(9.0f*(h[1]+h[0])-(h[2]+h0));h[2]=h[1];h[1]=h[0];h[0]=h0;return y;}
static inline __attribute__((always_inline)) void frost_dr_reset(FrostDelayRate *r){unsigned i;r->phase=0;r->x1=r->x2=0.0f;for(i=0;i<3;++i)r->a[i]=r->b[i]=0.0f;}
/* The tail delay's words and length for this block: refreshes the view when the owner's room moved or after a reset. */
static inline __attribute__((always_inline)) int16_t *frost_ring_view(FrostRingView *v,unsigned tail,unsigned fresh,unsigned *len)
{
    const unsigned *o=frost_ring_owner;const unsigned room=frost_ring_room(o[0]),k=room>>28;
    const float q=k<7u?((const float *)(const void *)(o+FROST_RING_OWNER_TARGET))[k]:0.0f;
    FrostDelay *ring=*(FrostDelay *const *)(const void *)(o+FROST_RING_OWNER_STATE);
    const unsigned start=frost_ring_room_start(room,q);
    if((fresh && v->valid) || v->start!=start){v->start=start;v->pos=v->valid=0;frost_dr_reset(&v->rate);}   /* fresh: a reset (distance 0) since the last echo was recorded */
    *len=frost_ring_tail_len(tail,start);
    return ring->line.pcm+start;
}
/* One copy per kernel module, out of line and size-optimized (it runs once a block; inlined, GCC copied its tail into
 * every case): FROST_RING_VIEW_FN(dd3,FROST_DD3) defines frost_ring_view_dd3 in DIGI's overlay module. */
#if defined(__arm__) && defined(GP5_FIRMWARE) && defined(__GNUC__)
#define FROST_RING_COLD __attribute__((optimize("Os","no-tree-loop-distribute-patterns")))   /* one attribute: a second undoes the first */
#else
#define FROST_RING_COLD
#endif
#define FROST_RING_VIEW_FN(mod,tail) \
    FROST_HOT FROST_NOINLINE FROST_RING_COLD FROST_OVL(mod) static int16_t *frost_ring_view_##mod(FrostRingView *v,unsigned fresh,unsigned *len) \
    {return frost_ring_view(v,(tail),fresh,len);}
/* 2026-12-20 (ring parts): on the pedal BBD, TAPE, PING, CLEARCOAT, VERBITY2, SHIMMER, REVERSE and DUCKVERB come twice. Module <mod> is main's
 * code from before tail delays, text unchanged, so it keeps main's size with any compiler (a chain that fitted still
 * fits); module <mod>_ring is the code that shares the ring, loaded only while a tail delay sits beside an owner
 * (firmware/dsp/overlay_plan.h). Host builds have only the second; FROST_RING_PARTS_TEST builds the first on the host
 * too (tests/test_ring_parts.py: the two give the same samples whenever the delay or reverb has the ring to itself). */
#if (defined(FROST_OVERLAYS) && defined(FROST_LARGE_CODE) && defined(__arm__) && defined(GP5_FIRMWARE)) || defined(FROST_RING_PARTS_TEST)
#define FROST_RING_PARTS 1   /* FROST_RING_PARTS_TEST: a host build that runs the small kernels (tests/test_ring_parts.py) */
#else
#define FROST_RING_PARTS 0
#endif
/* One-pole coefficient a at 48,000 Hz -> the same filter at 24,000 Hz (two steps). */
#define FROST_DR_POLE(a) (1.0f-(1.0f-(a))*(1.0f-(a)))
/* Float -> binary16, integer-only so host and pedal agree bit for bit.
 * Normal range: round to nearest even. Below 2^-14 (subnormal binary16) the
 * magnitude is truncated toward zero, so a feedback loop with gain < 1 always
 * decays to exact zero instead of holding a rounding limit cycle. Inputs are
 * finite and railed (|x| <= 16); no overflow/NaN handling is needed. */
uint16_t frost_half_store(float x);
float frost_half_load(uint16_t h);
/* 31h/31i: one inline body. The delay (LARGE) and the DM-2 overlay compile it
 * in; the out-of-line copies (frost_half_store/load) serve the tests. Same
 * integer/VCVTB code, same results. */
__attribute__((always_inline)) static inline uint16_t frost_half_store_inl(float x)
{
    uint32_t u,s,a;memcpy(&u,&x,4);s=(u>>16)&0x8000u;a=u&0x7fffffffu;
    if(a<0x38800000u){float m=x<0.0f?-x:x;return (uint16_t)(s|(uint32_t)(m*16777216.0f));}
#if defined(__arm__) && defined(__ARM_FP)
    /* Normal range: VCVTB is IEEE round-to-nearest-even, identical to the
     * integer form below (FZ only affects subnormals, handled above). */
    {float t;__asm__("vcvtb.f16.f32 %1,%2\n\tvmov %0,%1":"=r"(u),"=&t"(t):"t"(x));(void)s;return (uint16_t)u;}
#else
    return (uint16_t)(s|((a-0x38000000u+0xfffu+((a>>13)&1u))>>13));
#endif
}
__attribute__((always_inline)) static inline float frost_half_load_inl(uint16_t h)
{
    uint32_t s=(uint32_t)(h&0x8000u)<<16,e=h&0x7fffu,u;float r;
    if(e<0x400u){r=(float)e*(1.0f/16777216.0f);return s?-r:r;}
#if defined(__arm__) && defined(__ARM_FP)
    __asm__("vmov %0,%1\n\tvcvtb.f32.f16 %0,%0":"=&t"(r):"r"((uint32_t)h));(void)u;return r;
#else
    u=s|((e<<13)+0x38000000u);memcpy(&r,&u,4);return r;
#endif
}
void frost_delay_reset(FrostDelay *s);
/* Valid smoothed parameters: time[1,500] ms, feedback[0,.95], mix[0,1]. */
/* 8-aligned: it keeps its address (and all LARGE code after it) while the command code before it gives up 4 bytes. */
#if defined(__arm__) && defined(GP5_FIRMWARE)
__attribute__((aligned(8)))
#endif
float frost_delay_sample(FrostDelay *s,float input,const float *parameters);
#endif
