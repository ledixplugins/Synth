/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão */
#ifndef AURA_PADS_C
#define AURA_PADS_C
/* The AURA PAD bank (SMK-37 Pro), the glue between the panel, the keys and the player (aura_pads_dsp.h). While it is on, a key
 * plays no note: it chooses the TONE of the pad, and the same tone again stops it (the AURA Pad app's way). Left sounding, the pad
 * goes on under the presets and the drums: there, PATCH held makes a key its tone, and PATCH + pad 8 stops it. Off and faded out,
 * the audio path is one test of two flags: the synth's output is not touched. */
#if BOARD_SMK37
#include "aura_pads_dsp.h"
static volatile uint8_t pads_on;                            /* the bank is in use (fmini_app.c) */
static volatile uint8_t pads_sel;                           /* the pad chosen */
static volatile int8_t pads_tone = -1;                      /* the tone sounding, 0 C .. 11 B; -1 none */
static volatile uint8_t pads_level AURA_OWN;                /* 0..10 (fa_pads_sync sets it) */
static volatile uint8_t pads_used AURA_OWN;                 /* a key has set the tone (PATCH held: it was no tap) */
static int32_t pads_mg AURA_OWN;                            /* the level now: it slides to the new one */
static volatile uint8_t pads_cmd;                           /* main loop -> interrupt: 1 the pad changed, 2 stop */

static __attribute__((noinline)) void pads_key(uint32_t note)   /* the audio interrupt (seq.c input_on) */
{
    int32_t tone = ((int32_t)note + glo_transpose + 120) % 12;
    pads_used = 1;
    if (trk[0].p[P_MUTE])                                   /* MIDI ONLY: the keys are the computer's alone */
        return;
    if (tone == pads_tone) {
        pads_tone = -1;
        pad_play(-1, 0, PAD_FADE_S * 1000u);
    } else {
        pads_tone = (int8_t)tone;
        pad_play((int32_t)pads_sel, tone, PAD_FADE_S * 1000u);
    }
}
static __attribute__((noinline)) void pads_block(int32_t *out, uint32_t n)   /* audio.c, after the mix */
{
    static const uint16_t G[11] = {0, 817, 1029, 1295, 1631, 2053, 2584, 3254, 4096, 5157, 6492};   /* 2 dB a step, Q12 */
    int32_t mg = ((fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12) * (int32_t)G[pads_level % 11u]) >> 12;
    uint32_t c = pads_cmd;
    pads_cmd = 0;
    if (c & 2u) {
        pads_tone = -1;
        pad_play(-1, 0, 3000u);
    } else if ((c & 1u) && pads_tone >= 0)
        pad_play((int32_t)pads_sel, pads_tone, PAD_FADE_S * 1000u);
    pads_mg += (mg - pads_mg) / 16;
    if (mg - pads_mg < 16 && pads_mg - mg < 16)
        pads_mg = mg;
    pad_render(out, n, pads_mg);
}
static inline int pads_busy(void) { return pads_cmd || pad_live(); }
#endif
#endif
