/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão */
#ifndef AURA_DRUMS_C
#define AURA_DRUMS_C
/* The DRUM KIT bank (SMK-37 Pro), the glue between the pads and the player (aura_drums_dsp.h). While it is on, the pads play the
 * two kits (the upper row one, the lower row the other) and the keys go on playing the preset in use. No piece sounding, the
 * audio path only looks at the sequence's position and a counter: the synth's output is not touched. */
#if BOARD_SMK37
#include "aura_drums_dsp.h"
#define DRUMS_LEVEL 8u                                      /* the level's default, of 0..10 */
static volatile uint8_t drums_on AURA_OWN;                           /* the bank is in use (fmini_app.c) */
static volatile uint32_t drums_hold AURA_OWN;                        /* PATCH among the buttons: held, the pads are not the drums' */
static volatile uint8_t drums_kit AURA_OWN;                          /* the upper row's kit */
static volatile uint8_t drums_level AURA_OWN;                 /* 0..10 (fa_drums_sync sets it) */
static volatile uint32_t drums_lit[SMK_NPAD] AURA_OWN;               /* when each pad was struck, for its light */

/* The drums of the sequence (SEQ): 16 bits a step, bit = the piece (0..7 the first kit, 8..15 the second), beside the notes of
 * track 1's steps and on their clock (length, rate, swing, mode). They play with the sequence from any bank. The settings keep them
 * (fmini_banks.c). REC armed in the DRUM KIT bank writes them: playing, a hit goes to the nearest step; stopped, step by step
 * (fmini_app.c fa_seq_drum) */
static uint16_t drums_pat[NSTEP] DKIT_POOL;
static volatile uint8_t drums_rec AURA_OWN, drums_new AURA_OWN;   /* REC armed here; the pattern changed (the main loop keeps it) */
static uint32_t drums_pos AURA_OWN;                         /* seq_pos a block ago */
static uint16_t drums_skip AURA_OWN;                        /* hits written ahead of their step: they have sounded */
static uint8_t drums_skip_i AURA_OWN;
static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx);
static void fa_seq_drum(uint32_t piece);

static void drums_strike(uint32_t piece, uint32_t vel)
{
    if (!trk[0].p[P_MUTE])                                  /* (MIDI ONLY: silent) */
        dkit_hit(piece, vel, song.cpu_q8 > 215u ? 3u : DKIT_LIVE);   /* (84 % of the processor: the drums give way, never the synth) */
}
static void drums_overdub(uint32_t piece)
{
    track_t *t = &trk[0];
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, i = t->seq_idx % len;
    uint32_t cur = step_samples(t, div_samples((uint32_t)t->p[P_SDIV]), t->seq_idx);
    if (t->seq_pos < cur && t->seq_pos > cur / 2u) {        /* nearer the step to come */
        int8_t d = t->seq_dir;
        i = seq_next_in((uint32_t)t->p[P_SMODE], i, len, &d) % len;
        if (drums_skip_i != i)
            drums_skip = 0;
        drums_skip_i = (uint8_t)i;
        drums_skip |= (uint16_t)(1u << piece);
    }
    drums_pat[i % NSTEP] |= (uint16_t)(1u << piece);
    drums_new = 1;
}
static __attribute__((noinline)) void drums_pad(uint32_t p, uint32_t vel)   /* the audio interrupt (seq.c ext_keys_block) */
{
    uint32_t piece;
    if (!vel || p >= SMK_NPAD || (fm1_in.buttons & drums_hold))   /* (PATCH held: the pads choose the bank) */
        return;
    drums_lit[p] = fm1_ms | 1u;
    piece = ((drums_kit + p / DKIT_NPC) % DKIT_NKIT) * DKIT_NPC + p % DKIT_NPC;
    drums_strike(piece, vel & 127u);
    if (drums_rec) {
        if (song.playing)
            drums_overdub(piece);
        else
            fa_seq_drum(piece);
    }
}
/* MIDI IN on channel 10 while the bank is in use: the notes the pads send (36..43 the lower row, 44..51 the upper one) */
static __attribute__((noinline)) void drums_midi(uint32_t note, uint32_t vel)
{
    if (note >= 36u && note < 52u)
        drums_pad(note < 44u ? note - 36u + 8u : note - 44u, vel);
}
/* every block, after the mix (audio.c): a step of the sequence has begun when its position went back */
static __attribute__((noinline)) void drums_tick(void)
{
    const track_t *t = &trk[0];
    uint32_t pos = t->seq_pos, i, b;
    if (!song.playing) {
        drums_pos = 0xFFFFFFFFu;
        drums_skip = 0;
        return;
    }
    if (pos < drums_pos && pos < 0x7FFFFFFFu) {
        i = t->seq_idx % NSTEP;
        b = drums_pat[i];
        if (i == drums_skip_i) {
            b &= ~(uint32_t)drums_skip;
            drums_skip = 0;
        }
        for (i = 0; b; i++, b >>= 1)
            if (b & 1u)
                drums_strike(i, 100u);
    }
    drums_pos = pos;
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
