/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: o banco DRUMS, o Worship Kit do AURA Pad nos pads de cima. © 2026 Thiago R. Galvão
 * (Ledix Plugins). As peças (aura_drums.h) são IMA ADPCM a 11,025 kHz, como os PADS (pad_next serve aos dois).
 * 4 vozes; a mesma peça batida de novo recomeça na mesma voz; o hi-hat fechado corta o aberto, como numa bateria.
 *
 *   aura_drum_hit(peça, velocidade)  aura_drum_vol (Q16)   no laço principal
 *   aura_drum_render(n)              na interrupção, depois de aura_pad_render: soma em aura_pad_buf (Q24) */
#pragma once
#include "aura_drums.h"

#define DQ 16u
static volatile uint32_t dq[DQ], dq_w, dq_r;
static volatile int32_t aura_drum_vol = 58982;  /* 0,9 em Q16 (o padrão do AURA Pad) */
typedef struct { padv_t v; int32_t drum, gain, choke; uint32_t left; } drumv_t;
static drumv_t DV[4];

static void aura_drum_hit(uint32_t drum, uint32_t vel)
{
    uint32_t w = dq_w;
    if (drum >= AURA_NDRUMS || w - dq_r >= DQ) return;
    dq[w % DQ] = drum << 8 | (vel & 127u);
    dq_w = w + 1u;
}
static void drum_start(uint32_t drum, uint32_t vel)
{
    uint32_t k, pick = 0, best = 0xFFFFFFFFu;
    for (k = 0; k < 4u; k++) {                  /* a mesma peça, senão uma livre, senão a que está mais no fim */
        uint32_t score = DV[k].drum == (int32_t)drum && DV[k].left ? 0u : DV[k].left;
        if (score < best) { best = score; pick = k; }
    }
    if (drum == 2u)                             /* hi-hat fechado: o aberto para em ~10 ms */
        for (k = 0; k < 4u; k++) if (DV[k].drum == 3 && DV[k].left) DV[k].choke = 1;
    DV[pick].drum = (int32_t)drum;
    DV[pick].v.blk = 0; DV[pick].v.pos = 0; DV[pick].v.frac = 0; DV[pick].v.s0 = DV[pick].v.s1 = 0;
    DV[pick].left = (uint32_t)AURA_DRUM_NBLK[drum] * AURA_PAD_BLOCK * 4u;   /* quadros de 44,1 kHz (11,025 x 4) */
    DV[pick].gain = (int32_t)(vel * vel * 32767u / (127u * 127u));        /* a força da batida, em curva */
    if (DV[pick].gain < 2000) DV[pick].gain = 2000;
    DV[pick].choke = 0;
}
static int aura_drums_quiet(void) { uint32_t k; if (dq_r != dq_w) return 0; for (k = 0; k < 4u; k++) if (DV[k].left) return 0; return 1; }
static void aura_drum_render(uint32_t n)
{
    uint32_t i, k;
    int32_t vol = aura_drum_vol;
    while (dq_r != dq_w) { uint32_t e = dq[dq_r % DQ]; dq_r++; drum_start(e >> 8, e & 127u); }
    for (k = 0; k < 4u; k++) {
        drumv_t *d = &DV[k];
        const uint8_t *data;
        if (!d->left) continue;
        data = AURA_DRUM_DATA + AURA_DRUM_OFF[d->drum];
        for (i = 0; i < n && d->left; i++, d->left--) {
            int32_t x;
            d->v.frac += 16384u;                /* 11,025 kHz lidos a 44,1 kHz */
            if (d->v.frac >= 65536u) { d->v.frac -= 65536u; d->v.s0 = d->v.s1;
                d->v.s1 = d->v.blk + (d->v.pos >= AURA_PAD_BLOCK ? 1u : 0u) < AURA_DRUM_NBLK[d->drum] ? pad_next(data, &d->v) : 0; }   /* (nunca lê a peça seguinte) */
            if (d->choke) { d->gain -= d->gain >> 6; if (d->gain < 64) { d->left = 1; d->gain = 0; } }
            x = d->v.s0 + (((d->v.s1 - d->v.s0) * (int32_t)(d->v.frac >> 1)) >> 15);
            aura_pad_buf[i] += m16(((x * d->gain) >> 15) << 9, vol);
        }
    }
}
