/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão */
#ifndef AURA_PADS_DSP_H
#define AURA_PADS_DSP_H
/* The AURA PAD bank's player: endless pads from short excerpts of the AURA Pad app's own recordings (aura_pads.h). It shares
 * nothing with the synth engine: it adds to the finished output, and only while the bank is on or fading (audio.c).
 *
 * One excerpt = segments of PAD_SEG samples, mono, at its own rate. A segment: the 8 samples before it (int16), then PAD_SEG / 32
 * blocks of 13 bytes: a step index and 32 codes of 3 bits. A sample = the pad's 8-tap linear prediction + (2 code + 1) step / 2.
 * A voice = four heads (two for the left, two for the right) that read grains of PAD_GRAIN_MS starting at random segments, under
 * sine windows half a grain apart: no seam, no audible period, and a wide image from the mono excerpt.
 * The key only sets the tone (-5 .. +6 semitones from the recording), in the octave the app plays it. Host and firmware compile this same file. */
#define PAD_SEG 1024u
#define PAD_TAPS 8u
#define PAD_SEG_BYTES (2u * PAD_TAPS + PAD_SEG / 32u * 13u)
#define PAD_GRAIN_MS 1200u
#define PAD_FADE_S 4u                                       /* in and out, as the app's default */
#define PAD_ONE (1 << 24)

typedef struct {
    const char *name;
    uint32_t off, nseg, rate, gain;                         /* the first byte, segments, Hz, Q12 */
    int32_t top;                                            /* the last tone (0 C .. 11 B) of the upper octave; recorded 6 under it */
    int16_t lpc[PAD_TAPS];                                  /* Q11, the newest sample first */
} pad_info_t;
#ifndef PAD_CODEC_ONLY
#include "aura_pads.h"
#endif

typedef struct {
    const uint8_t *p;                                       /* the next block */
    uint32_t left, pos, frac, w;                            /* blocks left in the segment; in buf; Q16; the window's phase (31 bits) */
    int16_t h[4];                                           /* the four samples around the read point */
    int16_t buf[32 + PAD_TAPS];                             /* PAD_TAPS of history, then the block */
} pad_head_t;
typedef struct {
    pad_head_t hd[4];
    int32_t gain, target, rate;                             /* the fade, Q24: gain goes to target, rate a sample */
    uint32_t step, wstep;                                   /* Q16 source samples a frame; the window's phase a frame */
    int8_t pad, tone;
} pad_voice_t;

static pad_voice_t pad_v[2];
static uint32_t pad_rnd = 0x2545F491u;
static int8_t pad_wait = -1, pad_wait_tone;                 /* a voice asked for while both are busy */

static void pad_block(const int16_t *lpc, const uint8_t *p, int16_t *buf)
{
    static const uint16_t FR[4] = {16384, 19484, 23170, 27554};   /* 2^(k/4), Q14 */
    int32_t step = (int32_t)(((uint32_t)FR[p[0] & 3u] << (p[0] >> 2)) >> 12), i, j;
    uint32_t bits = 0, nb = 0;
    const uint8_t *q = p + 1;
    int16_t *o = buf + PAD_TAPS;
    for (i = 0; i < (int32_t)PAD_TAPS; i++)
        buf[i] = buf[32 + i];
    for (i = 0; i < 32; i++) {
        int64_t acc = 1024;
        int32_t c, y;
        for (j = 0; j < (int32_t)PAD_TAPS; j++)
            acc += (int64_t)((int32_t)lpc[j] * (int32_t)o[i - 1 - j]);
        while (nb < 3u) {
            bits |= (uint32_t)*q++ << nb;
            nb += 8u;
        }
        c = (int32_t)(bits & 7u) - 4;
        bits >>= 3;
        nb -= 3u;
        y = (int32_t)(acc >> 11) + (((2 * c + 1) * step) >> 1);
        o[i] = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
    }
}

#ifndef PAD_CODEC_ONLY
static void pad_push(const pad_info_t *in, pad_head_t *d)   /* one source sample on */
{
    if (d->pos == 32u) {
        if (!d->left) {
            d->p += 2u * PAD_TAPS;                          /* (the decoder's own history goes on into the next segment) */
            d->left = PAD_SEG / 32u;
        }
        pad_block(in->lpc, d->p, d->buf);
        d->p += 13u;
        d->left--;
        d->pos = 0;
    }
    d->h[0] = d->h[1];
    d->h[1] = d->h[2];
    d->h[2] = d->h[3];
    d->h[3] = d->buf[PAD_TAPS + d->pos++];
}
static void pad_grain(const pad_info_t *in, pad_head_t *d, uint32_t w)
{
    uint32_t need = (in->rate * PAD_GRAIN_MS / 1000u + 8u) / PAD_SEG + 1u, i;
    pad_rnd ^= pad_rnd << 13;
    pad_rnd ^= pad_rnd >> 17;
    pad_rnd ^= pad_rnd << 5;
    d->p = AURA_PAD_DATA + in->off + ((pad_rnd >> 8) % (in->nseg - need + 1u)) * PAD_SEG_BYTES;
    for (i = 0; i < PAD_TAPS; i++)
        d->buf[32u + i] = (int16_t)(d->p[2u * i] | d->p[2u * i + 1u] << 8);
    d->p += 2u * PAD_TAPS;
    d->left = PAD_SEG / 32u;
    d->pos = 32u;
    d->frac = 0;
    d->w = w;
    for (i = 0; i < 4u; i++)
        pad_push(in, d);
}
static void pad_begin(pad_voice_t *v, int32_t pad, int32_t tone)
{
    static const uint32_t R[12] = {49097, 52016, 55109, 58386, 61858, 65536, 69433, 73562, 77936, 82570, 87480, 92682};   /* 2^(k/12), k = -5..6, Q16 */
    const pad_info_t *in = &AURA_PADS[pad];
    uint32_t i, k = (uint32_t)(tone <= in->top ? tone + 11 - in->top : tone - 1 - in->top);
    v->pad = (int8_t)pad;
    v->tone = (int8_t)tone;
    v->step = (uint32_t)((uint64_t)R[k] * in->rate / FS);
    v->wstep = (uint32_t)(((uint64_t)v->step << 15) / (in->rate * PAD_GRAIN_MS / 1000u));
    for (i = 0; i < 4u; i++)
        pad_grain(in, &v->hd[i], (i & 1u) << 30);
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

static int32_t pad_win(uint32_t w)                          /* sin(pi w / 2^31), Q15 */
{
    static const int16_t S[33] = {0, 1608, 3212, 4808, 6393, 7962, 9512, 11039, 12539, 14010, 15446, 16846, 18204, 19519, 20787,
        22005, 23170, 24279, 25329, 26319, 27245, 28105, 28898, 29621, 30273, 30852, 31356, 31785, 32137, 32412, 32609, 32728, 32767};
    uint32_t x = w & 0x7FFFFFFFu, k;
    if (x > 0x40000000u)
        x = 0x80000000u - x;
    k = x >> 25;
    return k >= 32u ? 32767 : S[k] + (int32_t)(((S[k + 1u] - S[k]) * (int32_t)((x >> 10) & 32767u)) >> 15);
}
/* adds n (<= 32) frames to the finished output, Q15; mg = MASTER, Q12 */
static void pad_render(int32_t *out, uint32_t n, int32_t mg)
{
    uint32_t k, i, j;
    for (k = 0; k < 2u; k++) {
        pad_voice_t *v = &pad_v[k];
        const pad_info_t *in = &AURA_PADS[v->pad];
        int32_t g0 = v->gain, g1, a, da;
        if (!g0 && !v->target)
            continue;
        g1 = v->target > g0 ? g0 + v->rate * (int32_t)n : g0 - v->rate * (int32_t)n;
        if (v->target > g0 ? g1 > v->target : g1 < v->target)
            g1 = v->target;
        v->gain = g1;
        a = (int32_t)(((int64_t)(g0 >> 9) * (int32_t)in->gain * mg) >> 24);     /* Q15 */
        da = ((int32_t)(((int64_t)(g1 >> 9) * (int32_t)in->gain * mg) >> 24) - a) * 65536 / (int32_t)n;
        for (j = 0; j < 4u; j++) {
            pad_head_t *d = &v->hd[j];
            int32_t w = pad_win(d->w), dw = (pad_win(d->w + v->wstep * n > 0x7FFFFFFFu ? 0x7FFFFFFFu : d->w + v->wstep * n) - w) * 65536 / (int32_t)n;
            int32_t *o = out + (j >> 1);
            for (i = 0; i < n; i++) {
                int32_t f = (int32_t)(d->frac >> 1), s0 = d->h[0], s1 = d->h[1], s2 = d->h[2], s3 = d->h[3], c1, c2, c3, x;
                c1 = (s2 - s0) >> 1;                        /* Catmull-Rom */
                c3 = ((s3 - s0) >> 1) + ((3 * (s1 - s2)) >> 1);
                c2 = s0 - s1 + c1 - c3;
                x = (int32_t)(((int64_t)c3 * f) >> 15) + c2;
                x = (int32_t)(((int64_t)x * f) >> 15) + c1;
                x = (int32_t)(((int64_t)x * f) >> 15) + s1;
                x = (int32_t)(((int64_t)x * (w + ((dw * (int32_t)i) >> 16))) >> 15);
                o[2u * i] += (int32_t)(((int64_t)x * (a + ((da * (int32_t)i) >> 16))) >> 15);
                d->frac += v->step;
                while (d->frac >= 65536u) {
                    d->frac -= 65536u;
                    pad_push(in, d);
                }
            }
            d->w += v->wstep * n;
            if (d->w >= 0x7FFFFFFFu - v->wstep * 32u)       /* (its window is at the end: a new grain) */
                pad_grain(in, d, 0);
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
#endif
