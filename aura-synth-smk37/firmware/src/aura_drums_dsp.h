/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão */
#ifndef AURA_DRUMS_DSP_H
#define AURA_DRUMS_DSP_H
/* The DRUM KIT bank's player: pieces made from recipes (aura_drums.h, about 500 bytes each), measured on the AURA Pad app's own drum
 * kits by tools/gen_drums.py. As the pads' player (aura_pads_dsp.h) it shares nothing with the synth engine: it adds to the
 * finished output, and only while a piece sounds. No sample is kept.
 *
 * A recipe = a body (one tone whose pitch and level follow lines: a kick, a tom), modes (tones that ring down, each its own way:
 * two-pole resonators started at their phase) and a noise (white noise through an all-pole lattice whose shape and level move: the skin,
 * the snares, the cymbals' wash). Host and firmware compile this same file. */
#define DKIT_NK 12u
#define DKIT_NM 24u                                         /* modes a piece, at most */
#define DKIT_NV 6u                                          /* voices: DKIT_LIVE play, the others end */
#define DKIT_LIVE 5u
#define DKIT_CUT 192u                                       /* a voice cut short fades in this many frames (4 ms) */
#ifndef DKIT_POOL
#define DKIT_POOL __attribute__((section(".pool")))
#endif
/* a variable of this bank keeps its own place: the compiler joins the small ones of the whole program, and a new one among them would
 * change the instructions of the synth's functions (not their results). So those stay as they were */
#ifndef AURA_OWN
#define AURA_OWN __attribute__((section(".bss.aura")))
#endif

typedef struct { uint16_t f, lv; } dkit_body_t;             /* 16 Hz x 2^(f / 6144); 1/8 dB under 0 */
typedef struct { int32_t c, r, y1, y2, life; } dkit_mode_t;       /* y = c y1 - r y2: 2 r cos w and r^2 (Q29); the two samples before (Q26);
                                                             * life: the blocks until it is 76 dB under full scale, where it ends */
typedef struct { uint8_t lv; int8_t k[DKIT_NK]; } dkit_noise_t;   /* 1/2 dB under 0 (what comes out); k = s (2 - |s|), s in Q7 */
typedef struct {
    const char *name;
    uint16_t body, mode, noise, gain;                       /* the first of each; Q12 */
    uint8_t nbody, nmode, nnoise, choke;                    /* choke: this piece ends the piece of that number + 1 (0 none) */
    uint8_t bstep, nstep;                                   /* its points: 3 blocks of 32 frames apart at the start, then a quarter (body) or
                                                             * three eighths (noise) of the time gone, never more than this x 8 */
    uint16_t phase;                                         /* the body's */
} dkit_piece_t;
#include "aura_drums.h"

typedef struct { uint32_t i, t, len, t0; } dkit_line_t;     /* the last point, blocks since it, to the next, its time */
typedef struct {
    int32_t y[DKIT_NM][2];
    int32_t z[DKIT_NK + 1u], ks[DKIT_NK];
    int32_t ba, na, gain;                                   /* the body's and the noise's level now, Q15; the velocity, Q12 */
    uint32_t ph, nm;                                        /* the body's phase; the modes still ringing */
    dkit_line_t lb, ln;                                     /* the body's place in its points, the noise's */
    uint32_t blk;                                           /* blocks since it was struck */
    uint32_t cut, age;                                      /* frames left of its end (0: none asked) */
    int8_t piece;                                           /* -1: free */
} dkit_voice_t;

static dkit_voice_t dkit_v[DKIT_NV] DKIT_POOL;
static uint32_t dkit_age AURA_OWN;
static uint32_t dkit_n AURA_OWN;                            /* the voices in use: 0 = the player is not called */
static uint32_t dkit_rnd AURA_OWN;

static int32_t dkit_sin(uint32_t ph)
{
    uint32_t k = ph >> 22;
    int32_t a = SINE[k];
    return a + (((SINE[k + 1u] - a) * (int32_t)((ph >> 7) & 32767u)) >> 15);
}
static uint32_t dkit_exp2(uint32_t x)                       /* 2^(x / 6144) x 2^16, x < 6144 x 15 */
{
    static const uint32_t E[17] = {65536, 68438, 71468, 74632, 77936, 81386, 84990, 88752, 92682, 96785, 101070, 105545, 110218,
        115098, 120194, 125515, 131072};
    uint32_t o = x / 6144u, r = x % 6144u, k = r / 384u;
    return (E[k] + (E[k + 1u] - E[k]) * (r % 384u) / 384u) << o;
}
static int32_t dkit_db(int32_t lv)                          /* 1/8 dB under 0 (Q4) -> Q15 */
{
    int32_t x = 92159 - ((lv * 8171) >> 10);                /* 6144 / 6.0206 / 8 / 16 = 7.97 */
    return x <= 0 ? 0 : (int32_t)(dkit_exp2((uint32_t)x) >> 16);
}
static void dkit_next(dkit_line_t *l, uint32_t num, uint32_t cap)
{
    uint32_t d = (l->t0 * num) >> 3;
    l->len = d < 3u ? 3u : d > cap * 8u ? cap * 8u : d;
}
static void dkit_step(dkit_line_t *l, uint32_t np, uint32_t num, uint32_t cap)   /* a block on */
{
    if (l->i + 1u < np && ++l->t >= l->len) {
        l->t0 += l->len;
        l->t = 0;
        l->i++;
        dkit_next(l, num, cap);
    }
}
static uint32_t dkit_root(uint32_t x)
{
    uint32_t r = 0, b;
    for (b = 1u << 15; b; b >>= 1)
        if ((r + b) * (r + b) <= x)
            r += b;
    return r;
}
/* the levels the voice moves to at its place in the points, the body's pitch, the lattice and the level that its noise needs to come out right */
static void dkit_move(dkit_voice_t *v, const dkit_piece_t *pc, int32_t *ba, int32_t *na, uint32_t *inc)
{
    uint32_t i, pw = 1u << 30;
    *ba = *na = 0;
    *inc = 0;
    if (v->lb.i + 1u < pc->nbody) {
        const dkit_body_t *p = &DKIT_BODY[pc->body + v->lb.i];
        int32_t t = (int32_t)v->lb.t, len = (int32_t)v->lb.len, f = (int32_t)p->f + ((int32_t)p[1].f - (int32_t)p->f) * t / len;
        *ba = dkit_db((int32_t)p->lv * 16 + ((int32_t)p[1].lv - (int32_t)p->lv) * 16 * t / len);
        *inc = (uint32_t)(((uint64_t)dkit_exp2((uint32_t)f) * 1558265u) >> 16);   /* 16 Hz at FS */
    }
    if (v->ln.i + 1u < pc->nnoise) {
        const dkit_noise_t *p = &DKIT_NOISE[pc->noise + v->ln.i];
        int32_t t = (int32_t)v->ln.t, len = (int32_t)v->ln.len;
        for (i = 0; i < DKIT_NK; i++) {
            int32_t s = p->k[i] * 16 + (p[1].k[i] - p->k[i]) * 16 * t / len;   /* Q11 */
            s = (s * (4096 - (s < 0 ? -s : s))) >> 11;
            v->ks[i] = s;
            pw = (uint32_t)(((uint64_t)pw * (4194304u - (uint32_t)(s * s))) >> 22);
        }
        *na = (int32_t)(((int64_t)dkit_db((int32_t)p->lv * 64 + ((int32_t)p[1].lv - (int32_t)p->lv) * 64 * t / len) * (int32_t)dkit_root(pw)) >> 13);   /* Q17 */
    }
}
static void dkit_end(dkit_voice_t *v)
{
    if (!v->cut)
        v->cut = DKIT_CUT;
}
/* the audio interrupt's: a piece struck, vel 1..127. The app's velocity curve, 0.35 + 0.65 v^0.7. live = how many may play */
static void dkit_hit(uint32_t piece, uint32_t vel, uint32_t live)
{
    static const uint16_t VC[9] = {1434, 2055, 2443, 2774, 3073, 3350, 3611, 3859, 4096};   /* Q12, every 16 */
    const dkit_piece_t *pc = &DKIT_PIECES[piece];
    dkit_voice_t *v = 0;
    uint32_t i, n = 0, same = 0;
    dkit_voice_t *old = 0, *twin = 0, *dying = 0;
    for (i = 0; i < DKIT_NV; i++) {
        dkit_voice_t *w = &dkit_v[i];
        if (w->piece < 0 || !w->age) {
            v = w;
            continue;
        }
        if (w->cut) {
            if (!dying || w->cut < dying->cut)
                dying = w;
            continue;
        }
        if (pc->choke && w->piece == (int32_t)pc->choke - 1) {
            dkit_end(w);
            continue;
        }
        n++;
        if (!old || w->age < old->age)
            old = w;
        if (w->piece == (int32_t)piece && (!twin || w->age < twin->age))
            twin = w;
        same += w->piece == (int32_t)piece;
    }
    if (same >= 2u)                                         /* (a roll: the piece's last two hits ring, not more) */
        dkit_end(twin);
    else if (n >= live && old)
        dkit_end(old);
    if (!v)
        v = dying ? dying : old;
    if (!v->age || v->piece < 0)
        dkit_n++;
    v->piece = (int8_t)piece;
    v->age = ++dkit_age;
    v->cut = 0;
    v->gain = VC[vel >> 4] + (int32_t)(((uint32_t)(VC[(vel >> 4) + 1u] - VC[vel >> 4]) * (vel & 15u)) >> 4);
    for (i = 0; i < pc->nmode; i++) {
        v->y[i][0] = DKIT_MODES[pc->mode + i].y1;
        v->y[i][1] = DKIT_MODES[pc->mode + i].y2;
    }
    v->nm = pc->nmode;
    v->blk = 0;
    for (i = 0; i <= DKIT_NK; i++)
        v->z[i] = 0;
    v->ph = (uint32_t)pc->phase << 16;
    v->lb.i = v->lb.t = v->lb.t0 = v->ln.i = v->ln.t = v->ln.t0 = 0;
    dkit_next(&v->lb, 2u, pc->bstep);
    dkit_next(&v->ln, 3u, pc->nstep);
    {
        uint32_t inc;
        dkit_move(v, pc, &v->ba, &v->na, &inc);
    }
}
static void dkit_ease(void)                                 /* the processor is short: the oldest piece ends */
{
    dkit_voice_t *o = 0;
    uint32_t i;
    for (i = 0; i < DKIT_NV; i++) {
        dkit_voice_t *w = &dkit_v[i];
        if (w->age && w->piece >= 0 && !w->cut && (!o || w->age < o->age))
            o = w;
    }
    if (o)
        dkit_end(o);
}
static __attribute__((unused)) void dkit_stop(void)                                 /* everything ends in 4 ms */
{
    uint32_t i;
    for (i = 0; i < DKIT_NV; i++)
        if (dkit_v[i].age && dkit_v[i].piece >= 0)
            dkit_end(&dkit_v[i]);
}
/* adds n (even, <= 32) frames to the finished output, Q15; mg = the level, Q12. The output is never touched where no piece sounds, and
 * the synth's part of the sum never is: near full scale the drums alone bend into the room it leaves */
static void dkit_render(int32_t *out, uint32_t n, int32_t mg)
{
    int32_t mix[32], x[32];
    uint32_t k, i, j;
    if (!dkit_rnd)
        dkit_rnd = 0x2545F491u;
    for (i = 0; i < n; i++)
        mix[i] = 0;
    for (k = 0; k < DKIT_NV; k++) {
        dkit_voice_t *v = &dkit_v[k];
        const dkit_piece_t *pc;
        int32_t c0 = 32767, c1 = 32767, ba, na, g, dg;
        uint32_t inc;
        if (!v->age || v->piece < 0)
            continue;
        pc = &DKIT_PIECES[v->piece];
        if (v->cut) {
            c0 = (int32_t)(v->cut * 32767u / DKIT_CUT);
            v->cut = v->cut > n ? v->cut - n : 0u;
            c1 = (int32_t)(v->cut * 32767u / DKIT_CUT);
            if (!v->cut)
                v->piece = -1;                              /* (this is its last block) */
        }
        for (i = 0; i < n; i++)
            x[i] = 0;                                       /* Q19 */
        for (j = 0; j < v->nm; j++) {                       /* the modes, the longest first */
            const dkit_mode_t *m = &DKIT_MODES[pc->mode + j];
            int32_t y1 = v->y[j][0], y2 = v->y[j][1], c = m->c, r = m->r, *p = x;
            for (i = n / 2u; i; i--) {                      /* (two samples a turn: nothing to move) */
                y2 = (int32_t)(((int64_t)c * y1 - (int64_t)r * y2) >> 29);
                *p++ += y2 >> 7;
                y1 = (int32_t)(((int64_t)c * y2 - (int64_t)r * y1) >> 29);
                *p++ += y1 >> 7;
            }
            v->y[j][0] = y1;
            v->y[j][1] = y2;
        }
        v->blk++;
        while (v->nm && (int32_t)v->blk >= DKIT_MODES[pc->mode + v->nm - 1u].life)
            v->nm--;
        dkit_step(&v->lb, pc->nbody, 2u, pc->bstep);
        dkit_step(&v->ln, pc->nnoise, 3u, pc->nstep);
        dkit_move(v, pc, &ba, &na, &inc);
        if (ba | v->ba)
            for (i = 0; i < n; i++) {
                x[i] += (int32_t)(((int64_t)dkit_sin(v->ph) * (v->ba * 32 + (ba - v->ba) * (int32_t)i)) >> 16);
                v->ph += inc;
            }
        if (na | v->na) {
            int32_t dn = na - v->na;
            for (i = 0; i < n; i++) {
                int32_t f, *z = v->z;
                dkit_rnd ^= dkit_rnd << 13;
                dkit_rnd ^= dkit_rnd >> 17;
                dkit_rnd ^= dkit_rnd << 5;
                f = (((int32_t)dkit_rnd >> 18) * ((v->na >> 2) + ((dn * (int32_t)i) >> 7))) >> 11;   /* Q17; |f| stays under 2^20 */
                for (j = DKIT_NK; j-- > 0u;) {
                    f -= (z[j] * v->ks[j] + 1024) >> 11;
                    z[j + 1u] = z[j] + ((f * v->ks[j] + 1024) >> 11);
                }
                f = f > 524287 ? 524287 : f < -524287 ? -524287 : f;
                z[0] = f;
                x[i] += f * 4;
            }
        }
        v->ba = ba;
        v->na = na;
        g = (int32_t)(((uint32_t)v->gain * pc->gain) >> 12);
        dg = (int32_t)(((int64_t)g * (c1 - c0)) / (int32_t)n);
        for (i = 0; i < n; i++)
            mix[i] += (int32_t)(((int64_t)x[i] * (g * (c0 >> 3) + (dg >> 3) * (int32_t)i)) >> 28);
        if (v->piece < 0 || (!v->nm && !ba && !na && v->lb.i + 1u >= pc->nbody && v->ln.i + 1u >= pc->nnoise)) {
            v->piece = -1;
            v->age = 0;
            dkit_n--;
        }
    }
    for (i = 0; i < 2u * n; i++) {
        int32_t s = out[i], d = (int32_t)(((int64_t)mix[i >> 1] * mg) >> 12), a = d < 0 ? -d : d, h = d < 0 ? 32768 + s : 32767 - s;
        if (!d)
            continue;
        if (h < 0)
            h = 0;
        if (2 * a > h)                                      /* half the room left is straight, then it bends and never fills it */
            a = h - (int32_t)((uint32_t)h * (uint32_t)h / (4u * (uint32_t)a));
        out[i] = d < 0 ? s - a : s + a;
    }
}
#endif
