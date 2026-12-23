#ifndef FROST_NATIVE_NAM_PACK20_H
#define FROST_NATIVE_NAM_PACK20_H

#include <stdint.h>

/* Loss-bounded block floating point. Eight signed values occupy five words.
 * Each vector has its own shift, from zero through twelve. Residual channels
 * use stride three to retain the kernel's interleaved working layout. */
static inline unsigned frost_native_shift20(const int32_t *samples, unsigned stride)
{
    uint32_t peak_bits = 0;
    for (unsigned i = 0; i < 64; ++i, samples += stride) {
        int32_t v = *samples;
        peak_bits |= v < 0 ? ~(uint32_t)v : (uint32_t)v;
    }
    unsigned shift = 0;
    while ((peak_bits >> shift) > UINT32_C(0x7ffff))
        ++shift;
    return shift;
}

static inline uint32_t frost_native_p20(int32_t sample, unsigned shift)
{
    return (uint32_t)(sample >> shift) & UINT32_C(0xfffff);
}

static inline void frost_native_pack20(const int32_t *samples, unsigned stride,
                                       unsigned shift, int32_t *wire)
{
    for (unsigned i = 0; i < 64; i += 8, samples += 8 * stride, wire += 5) {
        uint32_t a = frost_native_p20(samples[0], shift);
        uint32_t b = frost_native_p20(samples[stride], shift);
        uint32_t c = frost_native_p20(samples[2 * stride], shift);
        uint32_t d = frost_native_p20(samples[3 * stride], shift);
        uint32_t e = frost_native_p20(samples[4 * stride], shift);
        uint32_t f = frost_native_p20(samples[5 * stride], shift);
        uint32_t g = frost_native_p20(samples[6 * stride], shift);
        uint32_t h = frost_native_p20(samples[7 * stride], shift);
        wire[0] = (int32_t)(a | b << 20);
        wire[1] = (int32_t)(b >> 12 | c << 8 | d << 28);
        wire[2] = (int32_t)(d >> 4 | e << 16);
        wire[3] = (int32_t)(e >> 16 | f << 4 | g << 24);
        wire[4] = (int32_t)(g >> 8 | h << 12);
    }
}

static inline int32_t frost_native_u20(uint32_t bits, unsigned shift)
{
    int32_t sample = (int32_t)(bits << 12) >> 12;
    return (int32_t)((uint32_t)sample << shift);
}

static inline void frost_native_unpack20(const int32_t *wire, unsigned shift,
                                         unsigned stride, int32_t *samples)
{
    for (unsigned i = 0; i < 64; i += 8, samples += 8 * stride, wire += 5) {
        uint32_t a = (uint32_t)wire[0], b = (uint32_t)wire[1], c = (uint32_t)wire[2];
        uint32_t d = (uint32_t)wire[3], e = (uint32_t)wire[4];
        samples[0]          = frost_native_u20(a, shift);
        samples[stride]     = frost_native_u20(a >> 20 | b << 12, shift);
        samples[2 * stride] = frost_native_u20(b >> 8, shift);
        samples[3 * stride] = frost_native_u20(b >> 28 | c << 4, shift);
        samples[4 * stride] = frost_native_u20(c >> 16 | d << 16, shift);
        samples[5 * stride] = frost_native_u20(d >> 4, shift);
        samples[6 * stride] = frost_native_u20(d >> 24 | e << 8, shift);
        samples[7 * stride] = frost_native_u20(e >> 12, shift);
    }
}
#endif
