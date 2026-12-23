#ifndef FROST_NAM_KERNEL_H
#define FROST_NAM_KERNEL_H
/* The controller's version of NAM-Loader's a2r_run() for the whole model: the same bits in less time.
 * Included after a2r.c, whose layers, history and portable maths it uses. tests/native_frost/kernel.c compares the two. */
#include <stddef.h>
#if defined(__NDS32_EXT_DSP__)
#define NAM_SHIFT(a, s) ((int32_t)__nds32__kslraw_u((a), (s)))   /* a << s, or >> -s rounded; sra.u rounds a shift of 0 wrongly */
/* Four samples of a layer's sum over K taps (a multiple of 3): twelve sums, each touched once in twelve multiplies, and
 * every weight loaded once. In assembler because the compiler runs out of registers. The order within a sum is conv32's. */
typedef struct { const int32_t *x; const uint32_t *w; int stride, thirds; const int32_t *u; int32_t *z; int left; const int32_t *b; } nam_conv_t;
typedef char nam_b_then_mix[offsetof(a2r_layer_rt_t, mix) == offsetof(a2r_layer_rt_t, b) + 12 ? 1 : -1];
#define NAM_X(at) "lwi $r12,[$r20+(" #at "-8)]\n lwi $r13,[$r20+(" #at "+4)]\n lwi $r14,[$r20+(" #at "+16)]\n"
#define NAM_M(op, a, b, c, d, w) op " $r" #a ",$r12,$r" #w "\n " op " $r" #b ",$r13,$r" #w "\n " op " $r" #c ",$r14,$r" #w "\n " op " $r" #d ",$r16,$r" #w "\n"
#define NAM_LO "kmmawb.u"
#define NAM_HI "kmmawt.u"
static __attribute__((noinline)) void nam_conv(nam_conv_t *c)
{
    register nam_conv_t *at __asm__("$r25") = c;
    __asm__ volatile(
        "1: lwi $r20,[%0+16]\n lmw.bim $r12,[$r20],$r14,#0\n lwi.bi $r16,[$r20],#4\n swi $r20,[%0+16]\n"
        "lwi $r21,[%0+28]\n lmw.bim $r0,[$r21],$r2,#0\n lmw.bim $r17,[$r21],$r19,#0\n"
        "mov55 $r3,$r0\n mov55 $r4,$r1\n mov55 $r5,$r2\n mov55 $r6,$r0\n mov55 $r7,$r1\n mov55 $r8,$r2\n"
        "mov55 $r9,$r0\n mov55 $r10,$r1\n mov55 $r11,$r2\n"
        NAM_M("kmmac.u", 0, 3, 6, 9, 17) NAM_M("kmmac.u", 1, 4, 7, 10, 18) NAM_M("kmmac.u", 2, 5, 8, 11, 19)
        "lwi $r20,[%0+0]\n addi $r21,$r20,#48\n swi $r21,[%0+0]\n addi $r20,$r20,#8\n"
        "lwi $r21,[%0+4]\n lwi $r22,[%0+8]\n lwi $r23,[%0+12]\n"
        ".balign 4\n 2:\n .rept 3\n"
        "lwi $r17,[$r21+0]\n lwi $r18,[$r21+4]\n lwi $r19,[$r21+12]\n" NAM_X(0) "lwi $r16,[$r20+28]\n"
        NAM_M(NAM_LO, 0, 3, 6, 9, 17) NAM_M(NAM_HI, 1, 4, 7, 10, 18) NAM_M(NAM_LO, 2, 5, 8, 11, 19)
        "lwi $r24,[$r21+8]\n" NAM_X(4) "lwi $r16,[$r20+32]\n"
        NAM_M(NAM_HI, 0, 3, 6, 9, 17) NAM_M(NAM_LO, 1, 4, 7, 10, 24) NAM_M(NAM_HI, 2, 5, 8, 11, 19)
        "lwi $r17,[$r21+16]\n lwi $r13,[$r20+12]\n lwi $r14,[$r20+24]\n lwi $r16,[$r20+36]\n lw.bi $r12,[$r20],$r22\n addi $r21,$r21,#20\n"
        NAM_M(NAM_LO, 0, 3, 6, 9, 18) NAM_M(NAM_HI, 1, 4, 7, 10, 24) NAM_M(NAM_LO, 2, 5, 8, 11, 17)
        ".endr\n addi $r23,$r23,#-1\n bnez $r23,2b\n"
        "lwi $r20,[%0+20]\n smw.bim $r0,[$r20],$r11,#0\n swi $r20,[%0+20]\n"
        "lwi $r21,[%0+24]\n addi $r21,$r21,#-1\n swi $r21,[%0+24]\n bnez $r21,1b\n"
        : : "r"(at) : "$r0", "$r1", "$r2", "$r3", "$r4", "$r5", "$r6", "$r7", "$r8", "$r9", "$r10", "$r11", "$r12", "$r13", "$r14",
          "$r16", "$r17", "$r18", "$r19", "$r20", "$r21", "$r22", "$r23", "$r24", "memory");
}
static void nam_layer(const int32_t *x, const a2r_layer_rt_t *L, const int32_t *u, int32_t *z)
{
    nam_conv_t c = { x, L->wpk, C * L->D * 4, L->K / 3, u, z, B / 4, L->b };
    if (L->K % 3) conv32(x, L->wpk, L, u, z, L->K, L->D); else nam_conv(&c);
}
#else
static int32_t NAM_SHIFT(int32_t a, int s) { return s >= 0 ? sat32((int64_t)a << s) : (int32_t)(((int64_t)a + (1LL << (-s - 1))) >> -s); }
static void nam_layer(const int32_t *x, const a2r_layer_rt_t *L, const int32_t *u, int32_t *z) { conv32(x, L->wpk, L, u, z, L->K, L->D); }
#endif
/* The slope is below one, so the larger of a and slope x a is the LeakyReLU: no branch. */
#define NAM_LEAKY(a) do { int32_t s_ = SMMWB(a, slope); a = a > s_ ? a : s_; } while (0)
static void nam_post(const int32_t *z, const a2r_layer_rt_t *L, uint32_t slope, const int32_t *x, int32_t *xo, int32_t *head)
{
    const int down = -L->sh_head, up = -L->sh_r;
    const uint32_t p0 = L->l1p[0], p1 = L->l1p[1], p2 = L->l1p[2], p3 = L->l1p[3], p4 = L->l1p[4];
    const int32_t b0 = L->l1b[0], b1 = L->l1b[1], b2 = L->l1b[2];
    for (int t = B; t > 0; t--) {
        int32_t a0 = *z++, a1 = *z++, a2 = *z++, r0 = b0, r1 = b1, r2 = b2;
        NAM_LEAKY(a0); NAM_LEAKY(a1); NAM_LEAKY(a2);
        r0 = KMB(r0, a0, p0); r1 = KMT(r1, a0, p1); r2 = KMB(r2, a0, p3);
        r0 = KMT(r0, a1, p0); r1 = KMB(r1, a1, p2); r2 = KMT(r2, a1, p3);
        r0 = KMB(r0, a2, p1); r1 = KMT(r1, a2, p2); r2 = KMB(r2, a2, p4);
        head[0] += NAM_SHIFT(a0, down); head[1] += NAM_SHIFT(a1, down); head[2] += NAM_SHIFT(a2, down); head += C;
        *xo++ = *x++ + NAM_SHIFT(r0, up); *xo++ = *x++ + NAM_SHIFT(r1, up); *xo++ = *x++ + NAM_SHIFT(r2, up);
    }
}
static void nam_post_last(const int32_t *z, const a2r_layer_rt_t *L, uint32_t slope, int32_t *head)
{
    const int down = -L->sh_head;
    for (int n = B * C; n > 0; n--) { int32_t a = *z++; NAM_LEAKY(a); *head++ += NAM_SHIFT(a, down); }
}
static void nam_run(a2r_state_t *s, const int32_t *u, int32_t *out)
{
    const a2r_model_t *m = s->m;
    const int kh = m->kh, nl = m->nl;
    int32_t *head = &s->hbuf[(kh - 1) * C], *x = room(&s->L[0]);
    const uint32_t slope = (uint32_t)m->slope_q16;
    wzero(head, B * C);
    for (int t = 0; t < B; t++) {
        const int32_t v = u[t];
        x[C * t] = KMM(0, m->rech[0], v); x[C * t + 1] = KMM(0, m->rech[1], v); x[C * t + 2] = KMM(0, m->rech[2], v);
    }
    for (int l = 0; l < nl; l++) {
        a2r_layer_rt_t *L = &s->L[l];
        nam_layer(x - C * (L->K - 1) * L->D, L, u, g_z);
        L->pos += B;
        if (l + 1 < nl) { int32_t *xo = room(L + 1); nam_post(g_z, L, slope, x, xo, head); x = xo; }
        else nam_post_last(g_z, L, slope, head);
    }
    for (int t = 0; t < B; t++) {
        const int32_t *h = &s->hbuf[t * C];
        const int16_t *w = m->hw, *w1 = w + kh, *w2 = w1 + kh;
        int64_t y = 0;
        for (int j = kh; j > 0; j--) { y += (int64_t)*w++ * *h++; y += (int64_t)*w1++ * *h++; y += (int64_t)*w2++ * *h++; }
        float v = ((float)(int32_t)(y >> 21) * 2097152.0f + (float)(int32_t)(y & 0x1FFFFF)) * s->out_k + s->out_b;
        out[t] = v >= 2147483520.0f ? 2147483647 : v <= -2147483648.0f ? (int32_t)0x80000000 : (int32_t)v;
    }
    wcopy(s->hbuf, &s->hbuf[B * C], (kh - 1) * C);
}
#endif
