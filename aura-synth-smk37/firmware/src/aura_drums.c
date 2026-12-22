/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão */
#ifndef AURA_DRUMS_C
#define AURA_DRUMS_C
/* The DRUM KIT bank (SMK-37 Pro), the glue between the pads and the player (aura_drums_dsp.h). While it is on, the pads play the
 * two kits (the upper row one, the lower row the other) and the keys go on playing the preset in use. No piece sounding, the
 * audio path is one test of a counter: the synth's output is not touched. */
#if BOARD_SMK37
#include "aura_drums_dsp.h"
#define DRUMS_LEVEL 8u                                      /* the level's default, of 0..10 */
static volatile uint8_t drums_on AURA_OWN;                           /* the bank is in use (fmini_app.c) */
static volatile uint32_t drums_hold AURA_OWN;                        /* PATCH among the buttons: held, the pads are not the drums' */
static volatile uint8_t drums_kit AURA_OWN;                          /* the upper row's kit */
static volatile uint8_t drums_level AURA_OWN;                 /* 0..10 (fa_drums_sync sets it) */
static volatile uint32_t drums_lit[SMK_NPAD] AURA_OWN;               /* when each pad was struck, for its light */

static __attribute__((noinline)) void drums_pad(uint32_t p, uint32_t vel)   /* the audio interrupt (seq.c ext_keys_block) */
{
    if (!vel || p >= SMK_NPAD || trk[0].p[P_MUTE] || (fm1_in.buttons & drums_hold))
        return;                                             /* (MIDI ONLY; PATCH held: the pads choose the bank) */
    drums_lit[p] = fm1_ms | 1u;
    dkit_hit(((drums_kit + p / DKIT_NPC) % DKIT_NKIT) * DKIT_NPC + p % DKIT_NPC, vel & 127u,
             song.cpu_q8 > 215u ? 3u : DKIT_LIVE);          /* (84 % of the processor: the drums give way, never the synth) */
}
static __attribute__((noinline)) void drums_block(int32_t *out, uint32_t n)   /* audio.c, after the mix */
{
    static const uint16_t G[11] = {0, 817, 1029, 1295, 1631, 2053, 2584, 3254, 4096, 5157, 6492};   /* 2 dB a step, Q12 */
    static uint32_t wait AURA_OWN;
    if (wait)
        wait--;
    else if (song.cpu_q8 > 222u && dkit_n > 1u) {           /* 87 %, well before the synth would give a voice up (audio.c): one piece
                                                             * less every 50 ms while it lasts, the last one stays */
        dkit_ease();
        wait = 70u;
    }
    int32_t mg = fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12;
    dkit_render(out, n, (mg * (int32_t)G[drums_level % 11u]) >> 12);
}
static inline int drums_busy(void) { return dkit_n != 0u; }
#endif
#endif
