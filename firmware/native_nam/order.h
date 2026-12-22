#ifndef FROST_NATIVE_ORDER_H
#define FROST_NATIVE_ORDER_H
#include <stdint.h>

/* The order of the DSP's effects in one word: eight numbers of three bits, first effect lowest, then in bits 24 to 27 how
 * many of them come before the NAM. The cab always follows the NAM. Saved choices hold this word: never renumber. */
enum { FROST_FX_GATE, FROST_FX_WAH, FROST_FX_COMP, FROST_FX_DRIVE, FROST_FX_EQ, FROST_FX_CHORUS, FROST_FX_ECHO,
       FROST_FX_REVERB, FROST_FX };
#define FROST_ORDER_START UINT32_C(0x04FAC688)   /* as listed, four before the NAM */

static inline unsigned frost_order_front(uint32_t order)
{
    return order >> 24;
}

static inline unsigned frost_order_at(uint32_t order, unsigned place)
{
    return order >> 3 * place & 7u;
}

static inline int frost_order_valid(uint32_t order)
{
    unsigned seen = 0;
    for (unsigned place = 0; place < FROST_FX; ++place)
        seen |= 1u << frost_order_at(order, place);
    return seen == 255 && frost_order_front(order) <= FROST_FX;
}
#endif
