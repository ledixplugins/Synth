/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: o banco PADS, os pads do AURA Pad tocando sem fim por baixo do baixo.
 * © 2026 Thiago R. Galvão (Ledix Plugins).
 *
 * Cada pad é um trecho de ~3,6 s da gravação do AURA Pad (aura_pads.h, IMA ADPCM, 16 kHz, mono). Duas "cabeças" leem
 * o trecho em grãos de 1,6 s com janela seno, meio grão defasadas, cada grão começando num ponto sorteado: o som
 * segue sem emenda e sem repetição perceptível. O tom muda a velocidade de leitura (Dó gravado, -5 a +6 semitons).
 * Como o AURA Pad: entra e sai em 4 s, e trocar de pad ou de tom cruza os dois.
 *
 *   aura_pad_play(i)  aura_pad_stop()  aura_pad_set_tom(0..11)  aura_pad_vol (Q16)   no laço principal
 *   aura_pad_render(n) na interrupção de áudio (aura_render chama, AURA_PAD_RENDER): aura_pad_buf[0..n) em Q24 */
#pragma once
#include "aura_pads.h"

#define PAD_GRAIN 70560u                        /* 1,6 s em quadros de 44,1 kHz */
#define PAD_FADE_STEP 95                        /* Q24 por quadro: 4 s de 0 a 1 */

typedef struct { uint32_t blk, pos, frac, t; int32_t pred, idx, s0, s1; } padv_t;
typedef struct { int32_t pad, gain, target; uint32_t step; padv_t v[2]; } pslot_t;
#define NPS 3                                   /* 3 lugares: trocas rápidas de tom ou de pad nunca cortam um som no meio */
static pslot_t PS[NPS];
static volatile int32_t pad_req = -2;           /* -2 nada, -1 parar, 0.. tocar esse pad */
static volatile int32_t pad_tom_req = -1;       /* 0..11 (Dó..Si) quando muda */
static volatile int32_t aura_pad_vol = 52429;   /* 0,8 em Q16 (o padrão do AURA Pad) */
static volatile int32_t pad_now = -1;           /* o pad que está entrando ou tocando (para a tela e os pads) */
static int32_t pad_tom;
static uint32_t pad_rnd = 12345u;

static void aura_pad_play(int32_t i) { pad_req = i; }
static void aura_pad_stop(void) { pad_req = -1; }
static void aura_pad_set_tom(int32_t t) { pad_tom_req = ((t % 12) + 12) % 12; }

static const int16_t PAD_STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55,
    60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598,
    658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026,
    4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
    24623, 27086, 29794, 32767};
static const int8_t PAD_IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static int32_t pad_next(const uint8_t *d, padv_t *v)   /* a próxima amostra do trecho (Q15) */
{
    const uint8_t *b;
    uint32_t code;
    int32_t step, diff;
    if (v->pos >= AURA_PAD_BLOCK) { v->pos = 0; v->blk++; }
    if (v->blk >= AURA_PAD_NBLOCK) v->blk = 0;  /* (não acontece: o início é sorteado para caber) */
    b = d + v->blk * (4u + AURA_PAD_BLOCK / 2u);
    if (v->pos == 0) { v->pred = (int16_t)(b[0] | b[1] << 8); v->idx = b[2] > 88 ? 88 : b[2]; }
    code = (b[4u + v->pos / 2u] >> ((v->pos & 1u) * 4u)) & 15u;
    v->pos++;
    step = PAD_STEP[v->idx];
    diff = step >> 3;
    if (code & 4u) diff += step;
    if (code & 2u) diff += step >> 1;
    if (code & 1u) diff += step >> 2;
    v->pred += (code & 8u) ? -diff : diff;
    v->pred = v->pred > 32767 ? 32767 : v->pred < -32768 ? -32768 : v->pred;
    v->idx += PAD_IDX[code & 7u];
    v->idx = v->idx < 0 ? 0 : v->idx > 88 ? 88 : v->idx;
    return v->pred;
}
static void pad_grain(const pslot_t *s, padv_t *v, uint32_t t)   /* um grão novo, num ponto sorteado */
{
    uint32_t need = (uint32_t)(((uint64_t)PAD_GRAIN * s->step) >> 16) / AURA_PAD_BLOCK + 2u;
    uint32_t span = AURA_PAD_NBLOCK > need ? AURA_PAD_NBLOCK - need : 1u;
    pad_rnd = pad_rnd * 1664525u + 1013904223u;
    v->blk = (pad_rnd >> 8) % span; v->pos = 0; v->frac = 0; v->t = t;
    v->s0 = v->s1 = 0;
}
static uint32_t pad_step_for(int32_t tom)      /* 16 kHz -> 44,1 kHz, transposto: Dó..Fá# sobe, Sol..Si desce */
{
    int32_t semi = tom <= 6 ? tom : tom - 12;
    return (uint32_t)(((uint64_t)23777u * exp2_q16(semi * 65536 / 12)) >> 16);   /* 16000/44100 em Q16 = 23777 */
}
static void pad_start(int32_t pad)              /* o pad entra num lugar livre; os outros saem (cruzando) */
{
    uint32_t k, pick = 0;
    int32_t low = 0x7FFFFFFF;
    for (k = 0; k < NPS; k++) {                 /* um livre; se não houver (3 trocas em 4 s), o mais baixo */
        int32_t g = PS[k].gain + PS[k].target;
        if (g < low) { low = g; pick = k; }
    }
    for (k = 0; k < NPS; k++) PS[k].target = 0;
    {
        pslot_t *s = &PS[pick];
        s->pad = pad; s->gain = s->gain < 0 ? 0 : s->gain; s->target = ONE24; s->step = pad_step_for(pad_tom);
        if (low > 0) s->gain = 0;               /* (lugar ocupado: recomeça; raro, e já estava quase sem volume) */
        pad_grain(s, &s->v[0], 0);
        pad_grain(s, &s->v[1], PAD_GRAIN / 2u);
    }
    pad_now = pad;
}
/* nada soando: o firmware só grava na memória (o que para o áudio por ~50 ms) quando todos os pads estão em silêncio */
static int aura_pads_quiet(void) { uint32_t k; for (k = 0; k < NPS; k++) if (PS[k].gain || PS[k].target) return 0; return 1; }

static void aura_pad_render(uint32_t n)
{
    uint32_t i, k;
    int32_t req = pad_req, tr = pad_tom_req;
    if (tr >= 0) {                              /* o tom antes do pad: uma tecla manda os dois juntos */
        pad_tom_req = -1;
        if (tr != pad_tom) { pad_tom = tr; if (pad_now >= 0 && req == -2) pad_start(pad_now); }   /* o tom novo cruza com o velho */
    }
    if (req != -2) {
        pad_req = -2;
        if (req < 0) { uint32_t q; for (q = 0; q < NPS; q++) PS[q].target = 0; pad_now = -1; }
        else if (req < AURA_NPADS) pad_start(req);
    }
    for (i = 0; i < n; i++) aura_pad_buf[i] = 0;
    for (k = 0; k < NPS; k++) {
        pslot_t *s = &PS[k];
        const uint8_t *d;
        int32_t vol = aura_pad_vol;
        if (!s->gain && !s->target) continue;
        d = AURA_PAD_DATA + (uint32_t)s->pad * AURA_PAD_BYTES;
        for (i = 0; i < n; i++) {
            int32_t mix = 0, j;
            if (s->gain < s->target) { s->gain += PAD_FADE_STEP; if (s->gain > s->target) s->gain = s->target; }
            else if (s->gain > s->target) { s->gain -= PAD_FADE_STEP; if (s->gain < s->target) s->gain = s->target; }
            for (j = 0; j < 2; j++) {
                padv_t *v = &s->v[j];
                int32_t x, w;
                v->frac += s->step;
                while (v->frac >= 65536u) { v->frac -= 65536u; v->s0 = v->s1; v->s1 = pad_next(d, v); }
                x = v->s0 + (((v->s1 - v->s0) * (int32_t)(v->frac >> 1)) >> 15);
                w = sine15(v->t * 30434u);      /* meia volta em PAD_GRAIN quadros: janela seno, 0..1 */
                mix += (x * w) >> 15;
                if (++v->t >= PAD_GRAIN) pad_grain(s, v, 0);
            }
            aura_pad_buf[i] += m16(m24(mix << 9, s->gain), vol);
        }
        if (!s->gain && !s->target) s->pad = 0;
    }
}
