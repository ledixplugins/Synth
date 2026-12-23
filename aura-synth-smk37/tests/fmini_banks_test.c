/* SPDX-License-Identifier: GPL-3.0-only
 * AURA Keys banks (firmware/src/fmini_banks.c, the editor's cmd 90 in editor_fmini.c, PATCH in fmini_app.c fa_bk_patch):
 * the data module and the editor reply on stubs, and PATCH's tap / hold / combo logic extracted from fmini_app.c.
 * Build (tests/run_tests.sh): the two .inc files are sed extractions of editor_fmini.c and fmini_app.c, -I their directory. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static struct { uint8_t factory[16][32]; uint32_t user, filter; } favorites;
static int saves;
static void settings_save(void) { saves++; }
#define BOARD_SMK37 1
static uint32_t fb_count(void) { return 28; }
static uint32_t fm1_ms;
static int quiet = 1;
static int autosave_quiet(void) { return quiet; }
static void str_cpy(char *d, const char *s, unsigned max)
{
    unsigned i = 0;
    while (s[i] && i + 1 < max) { d[i] = s[i]; i++; }
    d[i] = 0;
}
static unsigned str_len(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
#define NSTEP 64u
static uint16_t drums_pat[NSTEP];
#include "../firmware/src/fmini_banks.c"
/* the editor's reply */
static uint8_t ed_out[512]; static unsigned ed_n;
static void ed_b(uint32_t v) { ed_out[ed_n++] = (uint8_t)(v & 0x7F); }
static struct { int force; } ui;
#include "banks_ed.inc"
/* PATCH */
static struct { uint32_t buttons; } fm1_in;
static struct { uint8_t btn[16]; } panel;
enum { B_HOME = 0 };
enum { SMK_BTN_LEFT = 2, SMK_BTN_RIGHT = 3 };
static uint8_t fa_gl, fa_sv, fa_sq, fa_ar, fa_sc;
static int16_t fa_pp_pend = -1;
static uint32_t cur_slot = 3;
static uint32_t fa_cur_slot(void) { return cur_slot; }
static int homes; static char shown1[40], shown2[40];
static void fa_home(void) { homes++; }
static uint8_t drums_level; static uint32_t fa_dr_t;
static uint32_t fa_dr_level(void) { return bk_dlev ? bk_dlev - 1u : 8u; }
static uint8_t pads_level, pads_used, pads_cmd; static int8_t pads_tone = -1;
static uint32_t fa_pad_level(void) { return bk_plev ? bk_plev - 1u : 8u; }
static void fa_bp_show(const char *a, const char *b, int d) { str_cpy(shown1, a, 40); str_cpy(shown2, b, 40); }
#include "banks_patch.inc"
static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)
static void frame(uint32_t pressed, uint32_t down, uint32_t ms) { fm1_ms = ms; fm1_in.buttons = down; fa_bk_patch(pressed); }
int main(void)
{
    uint32_t i;
    panel.btn[B_HOME] = 5;
    bk_clear();
    CHECK(bk_step(3, 1) == -1);                       /* an empty bank moves nothing */
    CHECK(bk_add(3) == 0 && bk_add(3) == 2 && bk_add(10) == 0 && bk_add(27) == 0 && bk_add(28) == 3);
    for (i = 0; i < 5; i++) bk_add(11 + i);           /* 3, 10, 27, 11..15: 8 in */
    CHECK(bk_cnt[0] == 8 && bk_add(20) == 1);          /* full */
    CHECK(bk_step(3, 1) == 10 && bk_step(10, -1) == 3 && bk_step(3, -1) == 15 && bk_step(15, 1) == 3);
    CHECK(bk_step(0, 1) == 3 && bk_step(0, -1) == 15);   /* outside the bank: the first / the last */
    CHECK(bk_del(10) == 0 && bk_del(10) == 1 && bk_cnt[0] == 7 && bk_slot[0][1] == 27);
    strcpy(bk_name[1], "WORSHIP"); bk_cur = 1; bk_on = 1;
    { char t[16]; bk_title(0, t); CHECK(!strcmp(t, "BANK A")); bk_title(1, t); CHECK(!strcmp(t, "WORSHIP")); }
    bk_cur = 0; bk_store();
    { uint8_t a[2 + 5 * 25]; uint8_t keep[96]; memcpy(keep, &favorites.factory[10][0], 96);
      bk_clear(); bk_load();                          /* the record reads back as it was stored */
      CHECK(bk_cnt[0] == 7 && bk_slot[0][0] == 3 && bk_on == 1 && !strcmp(bk_name[1], "WORSHIP"));
      /* the editor: GET, then PUT what it read */
      ed_n = 0; ed_fmini_banks(0, 0);
      CHECK(ed_out[0] == 0 && ed_out[1] == 1 && ed_n == 3 + 5 * 25);
      memcpy(a, ed_out + 1, 2 + 5 * 25);               /* mode, bank, the five banks: the PUT body */
      a[0] = 0; a[1] = 2; ed_n = 0; ed_fmini_banks(a, sizeof a);
      CHECK(ed_out[0] == 0 && bk_on == 0 && bk_cur == 2 && bk_cnt[0] == 7 && !strcmp(bk_name[1], "WORSHIP"));
      a[2 + 8] = 9; ed_n = 0; ed_fmini_banks(a, sizeof a); CHECK(ed_out[0] == 1 && bk_cur == 2);   /* 9 presets: refused, nothing changed */
      a[2 + 8] = 7; a[2 + 9] = 127; a[2 + 10] = 127; ed_n = 0; ed_fmini_banks(a, sizeof a); CHECK(ed_out[0] == 1);   /* a preset past 199 */
      ed_n = 0; ed_fmini_banks(a, 5); CHECK(ed_out[0] == 1);
      (void)keep; }
    /* a damaged record: ignored, mode off */
    favorites.factory[10][0] = 0; bk_load(); CHECK(bk_on == 0 && bk_cnt[0] == 0);
    favorites.factory[10][0] = BK_MAGIC; favorites.factory[10][1] = 1; favorites.factory[10][4] = 3; favorites.factory[10][9] = 250; favorites.factory[10][10] = 7; favorites.factory[10][11] = 7;
    bk_load(); CHECK(bk_cnt[0] == 1 && bk_slot[0][0] == 7);   /* 250 dropped, the duplicate 7 dropped */
    /* PATCH: a tap with the mode off does nothing here (HOME is on the press, in fa_buttons); held 0.5 s turns it on */
    bk_clear(); bk_add(3); bk_add(4); homes = 0; saves = 0;
    frame(1u << 5, 1u << 5, 1000); frame(0, 1u << 5, 1300); CHECK(!bk_on); frame(0, 1u << 5, 1500); CHECK(bk_on && saves == 0 && bk_later);
    CHECK(favorites.factory[10][2] == 1);              /* the record in RAM is up to date, the flash waits for silence */
    quiet = 0; fm1_ms = 9000; bk_poll(); CHECK(saves == 0);   /* a note sounds: never */
    quiet = 1; fm1_ms = 10900; bk_poll(); CHECK(saves == 0);  /* 1.9 s of silence: not yet */
    fm1_ms = 11000; bk_poll(); CHECK(saves == 1 && !bk_later); fm1_ms = 20000; bk_poll(); CHECK(saves == 1);   /* 2 s: once */
    frame(0, 0, 1600); CHECK(bk_on && bk_cur == 0);    /* let go after the hold: not a tap */
    /* a tap with the mode on: the next bank with presets (only A has: stays) */
    bk_cur = 1; bk_cnt[2] = 1; bk_slot[2][0] = 9;
    frame(1u << 5, 1u << 5, 2000); frame(0, 0, 2100); CHECK(bk_cur == 2);
    frame(1u << 5, 1u << 5, 2200); frame(0, 0, 2300); CHECK(bk_cur == BK_PADS);   /* C, then AURA PAD (D and E are empty) */
    frame(1u << 5, 1u << 5, 2320); frame(0, 0, 2360); CHECK(bk_cur == BK_DRUMS && !strcmp(shown2, "DRUM KIT"));
    bk_cnt[0] = 1; frame(1u << 5, 1u << 5, 2400); frame(0, 0, 2500); CHECK(bk_cur == 0);   /* and round to A */
    /* combo: PATCH held + > adds, + < removes; no tap, no mode change */
    bk_clear(); bk_on = 1; cur_slot = 6;
    frame(1u << 5, 1u << 5, 3000); frame(1u << SMK_BTN_RIGHT, (1u << 5) | (1u << SMK_BTN_RIGHT), 3100);
    CHECK(bk_cnt[0] == 1 && bk_slot[0][0] == 6 && !strcmp(shown1, "ADDED"));
    frame(0, 1u << 5, 3700); CHECK(bk_on == 1);        /* held past 0.5 s after a combo: the mode stays */
    frame(0, 0, 3800);
    frame(1u << 5, 1u << 5, 4000); frame(1u << SMK_BTN_LEFT, (1u << 5) | (1u << SMK_BTN_LEFT), 4100);
    CHECK(bk_cnt[0] == 0 && !strcmp(shown1, "REMOVED")); frame(0, 0, 4200);
    /* PATCH held + pads 1..5: the bank A..E, an empty one too; the other pads do nothing; without PATCH the pads are free */
    bk_clear(); bk_on = 1; cur_slot = 6; CHECK(fa_bk_pads(2u) == 0 && bk_cur == 0);
    frame(1u << 5, 1u << 5, 5000); CHECK(fa_bk_pads(1u << 9) == 1 && bk_cur == 0);
    CHECK(fa_bk_pads(1u << 3) == 1 && bk_cur == 3 && !strcmp(shown1, "BANK") && !strcmp(shown2, "BANK D 0"));
    frame(0, 1u << 5, 5900); CHECK(bk_on == 1); CHECK(fa_bk_pads(1u) == 1 && bk_cur == 3);   /* one action a press */
    frame(0, 0, 6000); CHECK(bk_cur == 3);             /* let go: not a tap */
    frame(1u << 5, 1u << 5, 6100); frame(1u << SMK_BTN_RIGHT, (1u << 5) | (1u << SMK_BTN_RIGHT), 6200); frame(0, 0, 6300);
    CHECK(bk_cnt[3] == 1 && bk_slot[3][0] == 6);       /* and it takes presets */
    fa_sv = 1; frame(1u << 5, 1u << 5, 6400); CHECK(fa_bk_pads(1u) == 1 && bk_cur == 3); frame(0, 0, 6500); fa_sv = 0;
    /* the AURA PAD bank: PATCH held + pad 6 turns it on, a tap goes A..E (with presets), AURA PAD, and round; nothing is added to it */
    bk_clear(); bk_cur = 1; bk_add(4); bk_cur = 0; bk_add(3);
    frame(1u << 5, 1u << 5, 7000); CHECK(fa_bk_pads(1u << 5) == 1 && bk_pads() && !strcmp(shown2, "AURA PAD")); frame(0, 0, 7100); CHECK(bk_pads());
    frame(1u << 5, 1u << 5, 7200); frame(1u << SMK_BTN_RIGHT, (1u << 5) | (1u << SMK_BTN_RIGHT), 7300); frame(0, 0, 7400);
    CHECK(bk_pads() && pads_level == 9 && fa_pad_level() == 9);   /* PATCH + > there: the pad's level */
    CHECK(bk_add(9) == 3u && bk_cnt[0] == 1 && bk_cnt[1] == 1);
    bk_pad = 17; bk_store(); bk_clear(); bk_load(); CHECK(bk_pads() && bk_pad == 17);
    bk_cur = BK_DRUMS; frame(1u << 5, 1u << 5, 8000); frame(0, 0, 8100); CHECK(bk_cur == 0);
    frame(1u << 5, 1u << 5, 8200); frame(0, 0, 8300); CHECK(bk_cur == 1);
    frame(1u << 5, 1u << 5, 8400); frame(0, 0, 8500); CHECK(bk_cur == BK_PADS);
    /* DRUM KIT: PATCH held + pad 7; PATCH + > / < is its level, 0..10, more than once a press; nothing is added; kept */
    frame(1u << 5, 1u << 5, 8600); CHECK(fa_bk_pads(1u << 6) == 1 && bk_drums() && !bk_pads()); frame(0, 0, 8650); CHECK(bk_drums());
    frame(1u << 5, 1u << 5, 8700);
    for (i = 0; i < 4; i++) { frame(1u << SMK_BTN_RIGHT, (1u << 5) | (1u << SMK_BTN_RIGHT), 8710 + i); CHECK(drums_level == (i < 2 ? 9 + i : 10)); }
    for (i = 0; i < 12; i++) frame(1u << SMK_BTN_LEFT, (1u << 5) | (1u << SMK_BTN_LEFT), 8720 + i);
    CHECK(drums_level == 0 && fa_dr_level() == 0 && bk_cnt[0] == 1 && bk_cnt[1] == 1); frame(0, 0, 8800); CHECK(bk_drums());
    CHECK(bk_step(3, 1) == -1 && bk_add(9) == 3u && bk_del(3) == 1u);
    for (i = 0; i < NSTEP; i++) drums_pat[i] = (uint16_t)(i * 1021u);
    bk_dkit = 1; bk_store(); bk_clear(); memset(drums_pat, 0, sizeof drums_pat); bk_load();
    CHECK(bk_drums() && bk_dkit == 1 && fa_dr_level() == 0 && fa_pad_level() == 9);
    for (i = 0; i < NSTEP; i++) CHECK(drums_pat[i] == (uint16_t)(i * 1021u));   /* the sequence's drums come back */
    *bk_byte(93) = 0; bk_load(); for (i = 0; i < NSTEP; i++) CHECK(drums_pat[i] == 0);   /* a record of before: none */
    bk_store();
    /* a pad sounding under another bank: PATCH held needs 1.5 s, a key under it is no tap and no hold, pad 8 stops the pad */
    pads_tone = 4; frame(1u << 5, 1u << 5, 8810); frame(0, 1u << 5, 9400); CHECK(bk_on); pads_used = 1; frame(0, 1u << 5, 9500); frame(0, 1u << 5, 10900); CHECK(bk_on);
    frame(0, 0, 10910); CHECK(bk_drums()); frame(1u << 5, 1u << 5, 11000); CHECK(!pads_used && fa_bk_pads(1u << 7) == 1 && pads_cmd == 2);
    frame(0, 0, 11100); CHECK(bk_drums()); pads_tone = -1;
    ed_n = 0; ed_fmini_banks(0, 0); CHECK(ed_out[2] == 0);
    frame(1u << 5, 1u << 5, 12000); frame(0, 1u << 5, 12600); CHECK(!bk_on); frame(0, 0, 12700); CHECK(!bk_on);
    printf(bad ? "fmini_banks_test: %d FAILED\n" : "fmini_banks_test: ok\n", bad);
    return bad != 0;
}
