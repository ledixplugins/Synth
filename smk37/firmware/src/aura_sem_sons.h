/* SPDX-License-Identifier: GPL-3.0-only
 * AURA Synth para o SMK-37: a versão sem gravações (sem os bancos PADS e DRUMS), para quem compila só com o código livre.
 * Entra no lugar de aura_pads_dsp.h e aura_drums_dsp.h quando AURA_SEM_SONS está definido ou quando os dados das
 * gravações (aura_pads.h, aura_drums.h, que não são GPL) não estão na pasta. © 2026 Thiago R. Galvão (Ledix Plugins). */
#define AURA_NPADS 1
#define AURA_NDRUMS 1
#define AURA_SONS 0
static const char *const AURA_PAD_NAMES[1] = {""};
static const uint8_t AURA_PAD_FAM[1] = {0};
static const char *const AURA_DRUM_NAMES[1] = {""};
static volatile int32_t aura_pad_vol, aura_drum_vol, pad_now = -1;
static void aura_pad_play(int32_t i) { (void)i; }
static void aura_pad_stop(void) {}
static void aura_pad_set_tom(int32_t t) { (void)t; }
static int aura_pads_quiet(void) { return 1; }
static void aura_drum_hit(uint32_t d, uint32_t v) { (void)d; (void)v; }
static int aura_drums_quiet(void) { return 1; }
