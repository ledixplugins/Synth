/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão */
#ifndef FMINI_BANKS_C
#define FMINI_BANKS_C
/* AURA Keys BANKS (the owner's): five banks, A to E, of up to 8 presets each, a name of up to 8 letters each. A bank only
 * holds the NUMBERS of presets (0..199), it copies nothing: the sound code never reads it. With the banks mode on, < and >
 * walk the bank's presets instead of the whole list (fmini_app.c: PATCH held turns the mode on and off).
 * Kept in the flash settings record, in favorites.factory rows 10 to 12 (96 bytes; engines 10..12 have no favourites in
 * this firmware, as rows 7 to 9 which GLOBAL's settings use; row 14 is the MIDI LEARN map, row 15 the settings):
 *   0 magic, 1 version, 2 mode on (0/1), 3 the bank in use, 4..8 how many presets each bank holds,
 *   9..48 the presets (5 x 8, one byte each), 49..88 the names (5 x 8, 0 ends a shorter one).
 *   89 the pad of the AURA PAD bank (below), 90 the DRUM KIT bank's level + 1 (0: the default), 91 the kit of its upper row, 92 the
 *   AURA PAD bank's level + 1, 93 BK_PAT when the drums of the sequence are kept (aura_drums.c drums_pat, 64 x 16 bits, low byte
 *   first, in rows 0, 2, 3 and 13: engines this firmware does not have). A record that does not read back as valid is ignored: no banks (the mode off), the rest of the settings untouched. */
#define BK_N 5u
#define BK_SLOTS 8u
#define BK_PADS BK_N                                       /* SMK-37 Pro: the bank after E, fixed: AURA PAD (aura_pads.c) */
#define BK_DRUMS (BK_N + 1u)                               /* and the one after it: DRUM KIT (aura_drums.c) */
#define BK_NAME 8u
#define BK_ROW 10u
#define BK_MAGIC 0xB8u
#define BK_VER 1u
#define BK_SIZE (9u + BK_N * BK_SLOTS + BK_N * BK_NAME)
typedef char bk_fits[BK_SIZE <= 96u ? 1 : -1];

static uint8_t bk_on, bk_cur;                              /* the mode, and the bank in use */
static uint8_t bk_pad;                                     /* AURA PAD: the pad chosen */
#ifndef AURA_OWN
#define AURA_OWN __attribute__((section(".bss.aura")))   /* (aura_drums_dsp.h) */
#endif
static uint8_t bk_dlev AURA_OWN, bk_dkit AURA_OWN;                           /* DRUM KIT: bytes 90 and 91 */
static uint8_t bk_plev AURA_OWN;                           /* AURA PAD: byte 92 */
#define BK_PAT 0xD7u
static uint8_t *bk_pat(uint32_t i)                         /* step i of the sequence's drums */
{
    static const uint8_t R[4] = {0, 2, 3, 13};
    return &favorites.factory[R[(i >> 4) & 3u]][(i & 15u) * 2u];
}
static uint8_t bk_later;                                   /* a change of the panel's waits for silence (bk_poll) */
static uint32_t bk_quiet_t;
static int autosave_quiet(void);                           /* (project.c) no transport, no key, no button, no voice */
static uint8_t bk_cnt[BK_N];
static uint8_t bk_slot[BK_N][BK_SLOTS];
static char bk_name[BK_N][BK_NAME + 1u];                   /* "" = the default name, BANK A.. */

static uint8_t *bk_byte(uint32_t i) { return &favorites.factory[BK_ROW + i / 32u][i % 32u]; }

static void bk_clear(void)
{
    memset(bk_cnt, 0, sizeof bk_cnt);
    memset(bk_slot, 0, sizeof bk_slot);
    memset(bk_name, 0, sizeof bk_name);
    bk_on = 0;
    bk_cur = 0;
    bk_pad = 0;
    bk_dlev = bk_dkit = bk_plev = 0;
}
static int bk_pads(void) { return BOARD_SMK37 && bk_on && bk_cur == BK_PADS; }
static int bk_drums(void) { return BOARD_SMK37 && bk_on && bk_cur == BK_DRUMS; }
/* the name shown: its own, or BANK A.. */
static void bk_title(uint32_t b, char *out)
{
    if (b == BK_PADS || b == BK_DRUMS) {
        str_cpy(out, b == BK_PADS ? "AURA PAD" : "DRUM KIT", BK_NAME + 1u);
        return;
    }
    if (b < BK_N && bk_name[b][0]) {
        str_cpy(out, bk_name[b], BK_NAME + 1u);
        return;
    }
    str_cpy(out, "BANK A", 7);
    out[5] = (char)('A' + (b < BK_N ? b : 0u));
}
static int32_t bk_find(uint32_t b, uint32_t slot)          /* the place of a preset in a bank, -1 none */
{
    uint32_t i;
    for (i = 0; b < BK_N && i < bk_cnt[b]; i++)
        if (bk_slot[b][i] == slot)
            return (int32_t)i;
    return -1;
}
/* the next preset of the bank in use after (d > 0) or before (d < 0) base: only the presets of the list (< fb_count());
 * base outside the bank: the first one (d > 0) or the last. -1: the bank has none */
static int32_t bk_step(int32_t base, int32_t d)
{
    uint8_t v[BK_SLOTS];
    uint32_t i, nv = 0, m = fb_count();
    int32_t at = -1;
    for (i = 0; bk_cur < BK_N && i < bk_cnt[bk_cur]; i++)
        if (bk_slot[bk_cur][i] < m) {
            if ((int32_t)bk_slot[bk_cur][i] == base)
                at = (int32_t)nv;
            v[nv++] = bk_slot[bk_cur][i];
        }
    if (!nv)
        return -1;
    if (at < 0)
        return v[d > 0 ? 0u : nv - 1u];
    return v[(uint32_t)((at + (d > 0 ? 1 : (int32_t)nv - 1)) % (int32_t)nv)];
}
/* 0 added, 1 the bank is full, 2 already in it, 3 not a preset of the list */
static uint32_t bk_add(uint32_t slot)
{
    if (slot >= fb_count() || slot >= 200u || bk_cur >= BK_N)
        return 3u;
    if (bk_find(bk_cur, slot) >= 0)
        return 2u;
    if (bk_cnt[bk_cur] >= BK_SLOTS)
        return 1u;
    bk_slot[bk_cur][bk_cnt[bk_cur]++] = (uint8_t)slot;
    return 0u;
}
/* 0 removed, 1 it was not in the bank */
static uint32_t bk_del(uint32_t slot)
{
    int32_t at = bk_find(bk_cur, slot);
    uint32_t i;
    if (at < 0)
        return 1u;
    for (i = (uint32_t)at; i + 1u < bk_cnt[bk_cur]; i++)
        bk_slot[bk_cur][i] = bk_slot[bk_cur][i + 1u];
    bk_cnt[bk_cur]--;
    return 0u;
}
static void bk_record(void)                                /* to the settings record in RAM */
{
    uint32_t b, i, k = 0;
    *bk_byte(0) = BK_MAGIC;
    *bk_byte(1) = BK_VER;
    *bk_byte(2) = bk_on;
    *bk_byte(3) = bk_cur;
    *bk_byte(89) = bk_pad;
    *bk_byte(90) = bk_dlev;
    *bk_byte(91) = bk_dkit;
    *bk_byte(92) = bk_plev;
#if BOARD_SMK37
    *bk_byte(93) = BK_PAT;
    for (i = 0; i < NSTEP; i++) {
        bk_pat(i)[0] = (uint8_t)drums_pat[i];
        bk_pat(i)[1] = (uint8_t)(drums_pat[i] >> 8);
    }
#endif
    for (b = 0; b < BK_N; b++)
        *bk_byte(4u + b) = bk_cnt[b];
    for (b = 0; b < BK_N; b++)
        for (i = 0; i < BK_SLOTS; i++)
            *bk_byte(9u + k++) = bk_slot[b][i];
    for (b = 0; b < BK_N; b++)
        for (i = 0; i < BK_NAME; i++)
            *bk_byte(49u + b * BK_NAME + i) = (uint8_t)bk_name[b][i];
}
static void bk_store(void)                                 /* the record, and the flash at once (the editor, FACTORY RESET) */
{
    bk_later = 0;
    bk_record();
    settings_save();
}
/* The panel's changes (PATCH: they are made while playing). A flash write stops the audio for ~40 ms, and settings_save only
 * waits for the transport, not for the notes: here it waits until nothing has sounded or been touched for BK_QUIET_MS */
#define BK_QUIET_MS 2000u
static void bk_store_later(void)
{
    bk_record();
    bk_later = 1;
    bk_quiet_t = fm1_ms;
}
static void bk_poll(void)                                  /* main loop, every pass */
{
    if (!bk_later)
        return;
    if (!autosave_quiet())
        bk_quiet_t = fm1_ms;
    else if ((uint32_t)(fm1_ms - bk_quiet_t) >= BK_QUIET_MS) {
        bk_later = 0;
        settings_save();
    }
}
static void bk_load(void)
{
    uint32_t b, i, k = 0;
    bk_clear();
#if BOARD_SMK37
    for (i = 0; i < NSTEP; i++)
        drums_pat[i] = *bk_byte(0) == BK_MAGIC && *bk_byte(93) == BK_PAT ? (uint16_t)(bk_pat(i)[0] | bk_pat(i)[1] << 8) : 0u;
#endif
    if (*bk_byte(0) != BK_MAGIC || *bk_byte(1) != BK_VER)
        return;
    for (b = 0; b < BK_N; b++) {
        uint32_t n = *bk_byte(4u + b), j;
        bk_cnt[b] = 0;
        for (i = 0; i < BK_SLOTS; i++, k++) {
            uint32_t s = *bk_byte(9u + k);
            if (i < n && s < 200u && bk_find(b, s) < 0)
                bk_slot[b][bk_cnt[b]++] = (uint8_t)s;
        }
        for (j = 0; j < BK_NAME; j++) {
            uint32_t c = *bk_byte(49u + b * BK_NAME + j);
            if (c < 32u || c > 126u)
                break;
            bk_name[b][j] = (char)c;
        }
        bk_name[b][j] = 0;
    }
    bk_cur = *bk_byte(3) < BK_N + (BOARD_SMK37 ? 2u : 0u) ? *bk_byte(3) : 0u;
    bk_pad = *bk_byte(89);
    bk_dlev = *bk_byte(90) <= 11u ? *bk_byte(90) : 0u;
    bk_plev = *bk_byte(92) <= 11u ? *bk_byte(92) : 0u;
    bk_dkit = *bk_byte(91) <= 1u ? *bk_byte(91) : 0u;
    bk_on = *bk_byte(2) == 1u;
}
#endif
