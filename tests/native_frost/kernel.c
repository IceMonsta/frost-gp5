/* The controller's NAM kernel against NAM-Loader's, on the chip's own instructions in the toolchain's simulator:
 * the whole model on noise, then single layers with any weights, shifts and values. Every bit must agree. */
#include <stddef.h>
#include <stdio.h>
#include "a2r.c"
#include "a2r_blob.c"
#include "test_model.h"
#include "nam_kernel.h"
static a2r_capture_t cap;
static a2r_state_t s1, s2;
static int32_t h1[36657], h2[36657], u[64], o1[64], o2[64], x[(14 * 239 + 64) * 3];
static uint32_t r = 1;
static int32_t rnd(void) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (int32_t)r; }
static unsigned differ(const int32_t *a, const int32_t *b, unsigned n) { unsigned bad = 0; while (n--) bad += *a++ != *b++; return bad; }
int main(void)
{
    static int32_t za[192], zb[192], xa[192], xb[192], ha[192], hb[192];
    unsigned model = 0, conv = 0, post = 0, i, b;
    if (a2r_capture_parse(&cap, frost_test_model, sizeof frost_test_model) || a2r_bind_range(&s1, &cap.m, 0, 23, h1, sizeof h1) ||
        a2r_bind_range(&s2, &cap.m, 0, 23, h2, sizeof h2)) return 3;
    for (b = 0; b < 120; b++) {
        for (i = 0; i < 64; i++) u[i] = rnd() >> (b % 7 + 2);
        a2r_run(&s1, u, 0, 0, o1, 1);
        nam_run(&s2, u, o2);
        model += differ(o1, o2, 64);
    }
    model += differ(h1, h2, 36657) + differ(s1.hbuf, s2.hbuf, sizeof s1.hbuf / 4);
    for (b = 0; b < 300; b++) {
        a2r_layer_rt_t *L = &s1.L[b % 23];
        for (i = 0; i < 75; i++) L->wpk[i] = (uint32_t)rnd();
        for (i = 0; i < 5; i++) L->l1p[i] = (uint32_t)rnd();
        for (i = 0; i < 3; i++) { L->b[i] = rnd() >> 3; L->mix[i] = rnd(); L->l1b[i] = rnd() >> 6; }
        L->sh_head = (int8_t)((uint32_t)rnd() % 31); L->sh_r = (int8_t)((int)((uint32_t)rnd() % 34) - 3);
        for (i = 0; i < sizeof x / 4; i++) x[i] = rnd() >> b % 5;       /* the loudest saturate */
        for (i = 0; i < 64; i++) u[i] = rnd();
        conv32(x, L->wpk, L, u, za, L->K, L->D);
        nam_layer(x, L, u, zb);
        conv += differ(za, zb, 192);
        for (i = 0; i < 192; i++) { za[i] = rnd() >> 5; ha[i] = hb[i] = rnd() >> 4; }
        post32(za, L, 655, x, xa, ha);
        nam_post(za, L, 655, x, xb, hb);
        post += differ(xa, xb, 192) + differ(ha, hb, 192);
        post32(za, L, 655, x, 0, ha);
        nam_post_last(za, L, 655, hb);
        post += differ(ha, hb, 192);
    }
    printf("NAM kernel, bits that differ: model %u, filters %u, activations %u\n%s\n", model, conv, post, model + conv + post ? "FAILED" : "PASSED");
    return model + conv + post != 0;
}
