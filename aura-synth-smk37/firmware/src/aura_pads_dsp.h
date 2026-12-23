/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão */
#ifndef AURA_PADS_DSP_H
#define AURA_PADS_DSP_H
/* The AURA PAD bank's player: endless pads made from recipes (aura_pads.h, about 200 bytes each), measured on the AURA Pad app's
 * recordings by tools/gen_pads.py. It shares nothing with the synth engine: it adds to the finished output, and only while the
 * bank is on or fading (audio.c).
 *
 * A recipe = up to PAD_NP partials and a noise. A partial = its frequency, its level, how much of it wanders and how fast: a steady
 * tone plus a slow random walk of its own in each channel, as the recording's chorus and reverb made it. The noise = white
 * noise through an all-pole lattice of 8. No sample is kept, so no loop is heard. Made at FS / 2, then doubled by a half-band filter.
 * The key only sets the tone (-5 .. +6 semitones from the recording), in the octave the app plays it. Host and firmware compile this same file. */
#define PAD_NP 48u
#define PAD_NK 8u
#define PAD_FADE_S 4u                                       /* in and out, as the app's default */
#define PAD_ONE (1 << 24)
#ifndef PAD_POOL
#define PAD_POOL __attribute__((section(".pool")))
#endif

typedef struct { uint16_t f; uint8_t lv, mo; } pad_part_t;  /* 16 Hz x 2^(f / 6144); -3/8 dB a step; wander: how much (high nibble), how fast */
typedef struct {
    const char *name;
    uint16_t part, np, gain, noise;                         /* the first partial, how many; Q12; the noise's level, Q12 */
    int8_t top;                                             /* the last tone (0 C .. 11 B) of the upper octave; recorded 6 under it */
    uint8_t dark;                                           /* the noise's two one-pole filters, Q4 */
    int16_t k[PAD_NK];                                      /* the lattice, Q11 */
} pad_info_t;
#include "aura_pads.h"

typedef struct {
    uint32_t ph, inc, base;                                 /* of 2^32 a cycle */
    int32_t m[4], d[4];                                     /* left cos, sin, right cos, sin: Q15 x 2^12, and their step a block */
    uint32_t left;                                          /* blocks to the next target */
} pad_osc_t;
typedef struct {
    pad_osc_t os[PAD_NP];
    int32_t zn[2][PAD_NK + 1u], hb[2][6], nz[2][3];                   /* the lattices, the half-band filters */
    int32_t gain, target, rate;                             /* the fade, Q24: gain goes to target, rate a sample */
    int8_t pad, tone;
} pad_voice_t;

static pad_voice_t pad_v[2] PAD_POOL;
static uint32_t pad_rnd = 0x2545F491u;
static int8_t pad_wait = -1, pad_wait_tone;                 /* a voice asked for while both are busy */

static int32_t pad_rand(void)                               /* -32768 .. 32767 */
{
    pad_rnd ^= pad_rnd << 13;
    pad_rnd ^= pad_rnd >> 17;
    pad_rnd ^= pad_rnd << 5;
    return (int32_t)pad_rnd >> 16;
}
static inline int32_t pad_sin(uint32_t ph) { return SINE[(ph + 0x200000u) >> 22]; }   /* (the nearest: 60 dB under each partial) */
static uint32_t pad_exp2(uint32_t x)                        /* 2^(x / 6144) x 2^16, x < 6144 x 15 */
{
    static const uint32_t E[17] = {65536, 68438, 71468, 74632, 77936, 81386, 84990, 88752, 92682, 96785, 101070, 105545, 110218,
        115098, 120194, 125515, 131072};
    uint32_t o = x / 6144u, r = x % 6144u, k = r / 384u;
    return (E[k] + (E[k + 1u] - E[k]) * (r % 384u) / 384u) << o;
}
/* the next target of a partial's walk. first: it is there already */
static void pad_aim(const pad_part_t *q, pad_osc_t *o, int first)
{
    static const uint16_t T[16] = {11025, 7600, 5240, 3612, 2490, 1717, 1184, 816, 563, 388, 267, 184, 127, 88, 60, 42};   /* blocks: 8 s .. 30 ms */
    uint32_t a = pad_exp2(6144u * 15u - 1u - (uint32_t)q->lv * 383u) >> 16;                    /* Q15 */
    int32_t w = (int32_t)(q->mo >> 4), i, still = 15 - w, n = (int32_t)T[q->mo & 15u];
    n = n * 3 / 4 + (int32_t)(((uint32_t)(pad_rand() + 32768) * (uint32_t)n) >> 17);
    if (o->base < 24000000u && w > 4)
        still = 11, w = 4;                                  /* (the lowest octave stays firm: the bass does not come and go) */
    for (i = 0; i < 4; i++) {
        /* the tone: cos on the left, a quarter turn on the right; the walk: two sums of two (nearly normal), their mean power kept */
        int32_t t = i == 0 || i == 3 ? still * 2184 : 0, r = ((pad_rand() + pad_rand()) * w) / 15, v;
        if (o->base < 40000000u && i >= 2) {                /* under 200 Hz both channels are one */
            o->m[i] = first ? o->m[i - 2] : o->m[i];
            v = o->m[i - 2] + o->d[i - 2] * n;
        } else
            v = (int32_t)(((int64_t)(t + r) * (int32_t)a) >> 3);
        if (first)
            o->m[i] = v;
        o->d[i] = (v - o->m[i]) / n;
    }
    o->left = (uint32_t)n;
    /* what does not wander in level wanders in pitch, a little */
    o->inc = o->base + (uint32_t)(((int64_t)pad_rand() * still * (450000000 / (int32_t)T[q->mo & 15u])) >> 21);
    if (first) {
        o->ph = (uint32_t)pad_rand() << 16;
        for (i = 0; i < 4; i++)
            o->d[i] = 0;
        o->left = (uint32_t)n / 4u + 1u;
    }
}
static void pad_begin(pad_voice_t *v, int32_t pad, int32_t tone)
{
    const pad_info_t *in = &AURA_PADS[pad];
    uint32_t i, k = (uint32_t)(tone <= in->top ? tone + 11 - in->top : tone - 1 - in->top);   /* 0..11: -5 .. +6 semitones */
    v->pad = (int8_t)pad;
    v->tone = (int8_t)tone;
    for (i = 0; i < in->np; i++) {
        const pad_part_t *q = &AURA_PART[in->part + i];
        v->os[i].base = (uint32_t)(((uint64_t)pad_exp2((uint32_t)q->f + k * 512u) * 2334799u) >> 16);   /* 16 Hz x 2^(-5/12) at FS / 2 */
        pad_aim(q, &v->os[i], 1);
    }
    for (i = 0; i <= PAD_NK; i++)
        v->zn[0][i] = v->zn[1][i] = 0;
    for (i = 0; i < 3u; i++)
        v->nz[0][i] = v->nz[1][i] = 0;
    for (i = 0; i < 6u; i++)
        v->hb[0][i] = v->hb[1][i] = 0;
    v->gain = 0;
    v->target = PAD_ONE;
    v->rate = PAD_ONE / (int32_t)(PAD_FADE_S * FS);
}
/* the audio interrupt's. pad < 0: everything fades, in ms. Else this pad on this tone, the one sounding crosses out under it */
static void pad_play(int32_t pad, int32_t tone, uint32_t ms)
{
    uint32_t i, k = 2;
    pad_wait = -1;
    for (i = 0; i < 2u; i++) {
        pad_v[i].target = 0;
        pad_v[i].rate = PAD_ONE / (int32_t)(ms * (FS / 1000u)) + 1;
        if (!pad_v[i].gain)
            k = i;
    }
    if (pad < 0)
        return;
    if (k < 2u) {
        pad_begin(&pad_v[k], pad, tone);
        return;
    }
    k = pad_v[0].gain < pad_v[1].gain ? 0u : 1u;            /* both busy: the quieter ends in 60 ms at most, then this one starts */
    pad_v[k].rate = PAD_ONE / (int32_t)(FS * 60u / 1000u) + 1;
    pad_wait = (int8_t)pad;
    pad_wait_tone = (int8_t)tone;
}
static int pad_live(void) { return pad_v[0].gain | pad_v[0].target | pad_v[1].gain | pad_v[1].target | (pad_wait >= 0); }

/* adds n (even, <= 32) frames to the finished output, Q15; mg = MASTER, Q12 */
static void pad_render(int32_t *out, uint32_t n, int32_t mg)
{
    static const int16_t H[3] = {19900, -4650, 1134};       /* the half-band filter's odd taps, Q15 (they add to 1/2) */
    uint32_t k, i, j, c, h = n / 2u;
    for (k = 0; k < 2u; k++) {
        pad_voice_t *v = &pad_v[k];
        const pad_info_t *in = &AURA_PADS[v->pad];
        int32_t g0 = v->gain, g1, a, da, x[2][16];
        if (!g0 && !v->target)
            continue;
        g1 = v->target > g0 ? g0 + v->rate * (int32_t)n : g0 - v->rate * (int32_t)n;
        if (v->target > g0 ? g1 > v->target : g1 < v->target)
            g1 = v->target;
        v->gain = g1;
        a = (int32_t)(((int64_t)(g0 >> 9) * (int32_t)in->gain * mg) >> 24);     /* Q15 */
        da = ((int32_t)(((int64_t)(g1 >> 9) * (int32_t)in->gain * mg) >> 24) - a) * 65536 / (int32_t)n;
        for (c = 0; c < 2u; c++)                            /* the noise */
            for (i = 0; i < h; i++) {
                int32_t r = pad_rand(), f, *z = v->zn[c];
                f = (r - ((v->nz[c][0] * 243) >> 8)) * 8;    /* (no rumble: a zero near 0 Hz) */
                v->nz[c][0] = r;
                f = v->nz[c][1] += (((f - v->nz[c][1]) >> 4) * (16 - (int32_t)in->dark));
                f = v->nz[c][2] += (((f - v->nz[c][2]) >> 4) * (16 - (int32_t)in->dark));
                f = (int32_t)(((int64_t)f * (int32_t)in->noise) >> 13);
                for (j = PAD_NK; j-- > 0u;) {               /* (Q17: 32 bits hold it) */
                    f -= (z[j] * in->k[j] + 1024) >> 11;
                    z[j + 1u] = z[j] + ((f * in->k[j] + 1024) >> 11);
                }
                f = f > 524287 ? 524287 : f < -524287 ? -524287 : f;
                z[0] = f;
                x[c][i] = f * 4;                            /* Q19 */
            }
        for (j = 0; j < in->np; j++) {
            pad_osc_t *o = &v->os[j];
            int32_t m0 = o->m[0] >> 12, m1 = o->m[1] >> 12, m2 = o->m[2] >> 12, m3 = o->m[3] >> 12;
            uint32_t ph = o->ph, inc = o->inc;
            if (o->base < 40000000u)                        /* under 200 Hz both channels are one */
                for (i = 0; i < h; i++) {
                    int32_t y = (pad_sin(ph + 0x40000000u) * m0 + pad_sin(ph) * m1) >> 11;
                    x[0][i] += y;
                    x[1][i] += y;
                    ph += inc;
                }
            else
                for (i = 0; i < h; i++) {
                    int32_t s = pad_sin(ph), q = pad_sin(ph + 0x40000000u);
                    x[0][i] += (q * m0 + s * m1) >> 11;
                    x[1][i] += (q * m2 + s * m3) >> 11;
                    ph += inc;
                }
            o->ph = ph;
            for (i = 0; i < 4u; i++)
                o->m[i] += o->d[i];
            if (!--o->left)
                pad_aim(&AURA_PART[in->part + j], o, 0);
        }
        for (c = 0; c < 2u; c++) {
            int32_t *b = v->hb[c];
            for (i = 0; i < h; i++) {
                int32_t s = x[c][i], y, w0 = a + ((da * (int32_t)(2u * i)) >> 16), w1 = a + ((da * (int32_t)(2u * i + 1u)) >> 16);
                y = (int32_t)(((int64_t)(b[2] + b[3]) * H[0] + (int64_t)(b[1] + b[4]) * H[1] + (int64_t)(b[0] + s) * H[2]) >> 15);
                out[4u * i + c] += (int32_t)(((int64_t)b[2] * w0) >> 19);
                out[4u * i + 2u + c] += (int32_t)(((int64_t)y * w1) >> 19);
                b[0] = b[1];                                /* (b: the oldest first) */
                b[1] = b[2];
                b[2] = b[3];
                b[3] = b[4];
                b[4] = s;
            }
        }
        if (!v->gain && !v->target && pad_wait >= 0) {
            pad_begin(v, pad_wait, pad_wait_tone);
            pad_wait = -1;
        }
    }
    for (i = 0; i < 2u * n; i++)
        out[i] = out[i] > 32767 ? 32767 : out[i] < -32768 ? -32768 : out[i];
}
#endif
