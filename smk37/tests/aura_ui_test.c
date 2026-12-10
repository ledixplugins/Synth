/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: desenha as telas de firmware/src/aura_ui.h numa imagem (PPM), com uma cópia simples das
 * primitivas do gfx.c (canvas em RGB565 trocado, como no visor). © 2026 Thiago R. Galvão (Ledix Plugins).
 *   cc -O2 -Ifirmware/src -Ifirmware/gen tests/aura_ui_test.c -o build/aura_ui_test && build/aura_ui_test build/telas */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "aura_dsp.h"
#include "aura_drums.h"
#define RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
typedef struct { uint8_t h, pad, first, last; const uint8_t *adv, *bw; const uint16_t *off; const uint8_t *data; } felucca_font_t;
#include "felucca_font.h"
static uint16_t fb[240 * 240], cv_px[240 * 124];   /* (o CV_MAX do gfx.c) */
static uint32_t cv_w, cv_h;
static inline uint16_t swap16(uint32_t c) { return (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8)); }
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ uint32_t i, j; for (j = y; j < y + h && j < 240u; j++) for (i = x; i < x + w && i < 240u; i++) fb[j * 240u + i] = c; }
static void cv_begin(uint32_t w, uint32_t h, uint16_t bg) { uint32_t i; if (w * h > 240u * 124u) { fprintf(stderr, "canvas grande demais: %ux%u\n", w, h); exit(1); } cv_w = w; cv_h = h; for (i = 0; i < w * h; i++) cv_px[i] = swap16(bg); }
static void cv_pset(int32_t x, int32_t y, uint16_t c) { if ((uint32_t)x < cv_w && (uint32_t)y < cv_h) cv_px[(uint32_t)y * cv_w + (uint32_t)x] = swap16(c); }
static void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { int32_t i, j; for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) cv_pset(i, j, c); }
static void cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) { int32_t e2 = 2 * err; cv_pset(x0, y0, c); if (x0 == x1 && y0 == y1) break; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; } }
}
static void cv_blit(uint32_t x, uint32_t y) { uint32_t i, j; for (j = 0; j < cv_h; j++) for (i = 0; i < cv_w; i++) if (x + i < 240u && y + j < 240u) fb[(y + j) * 240u + x + i] = swap16(cv_px[j * cv_w + i]); }
static uint32_t glyph(const felucca_font_t *f, uint32_t ch)
{ if (ch >= 'a' && ch <= 'z' && f->last < 'a') ch -= 32u; if (ch < f->first || ch > f->last) ch = '?'; return ch - f->first; }
static int32_t text_w(const felucca_font_t *f, const char *s) { int32_t w = 0; for (; *s; s++) w += f->adv[glyph(f, (uint8_t)*s)]; return w; }
#include "aura_ui.h"

static void save(const char *dir, const char *name)
{
    char path[256]; FILE *f; uint32_t i;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb"); fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) { uint16_t c = fb[i]; uint8_t rgb[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63u) << 2), (uint8_t)((c & 31u) << 3)}; fwrite(rgb, 1, 3, f); }
    fclose(f);
}
static void base(void) { static int ini; if (!ini) { ini = 1; ui_init(); } lcd_fill(0, 0, 240, 240, UI_BG); ui_wood(); ui_brand(); }
static int32_t lin(int32_t v, int32_t lo, int32_t hi) { return (v - lo) / ((hi - lo) / 1000); }
static int32_t sq(int32_t v, int32_t lo, int32_t hi) { int32_t r = 0; uint32_t n = (uint32_t)(v - lo) / (uint32_t)((hi - lo) / 1000) * 1000u; while ((uint32_t)(r + 1) * (uint32_t)(r + 1) <= n) r++; return r; }
static void main_screen(uint32_t i, const char *flash)
{
    const aura_patch_t *c = &AURA_FACTORY[i];
    base();
    char num[4] = {(char)('0' + (i + 1u) / 10u), (char)('0' + (i + 1u) % 10u), 0, 0};
    ui_screen(num, AURA_NAMES[i], c->wave, flash != 0, flash, i / 16u == 0 ? "OCT +0  BANCO 1/6" : "OCT +0  BANCO 2/6");
    ui_filter(c, lin(c->cut, 0, 65536), lin(c->res, 0, 65536), lin(c->fenv, 0, 4 * 65536), lin(c->drv, 0, 65536));
    ui_bottom(c, lin(c->sub, 0, 65536), sq(c->glide, 0, 400000), sq(c->a, 2000, 1000000), sq(c->d, 20000, 2000000), lin(c->s, 0, 65536), sq(c->r, 20000, 2000000));
}
int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "build";
    main_screen(0, 0); save(dir, "1-principal");
    main_screen(19, 0); save(dir, "2-funk");
    main_screen(0, "CUTOFF 43 Hz"); save(dir, "3-knob");
    base(); ui_screen("01", AURA_NAMES[0], AURA_FACTORY[0].wave, 0, 0, "OCT +0  BANCO 1/6"); ui_global(0, 18, "1.1"); save(dir, "4-global");
    main_screen(0, 0); ui_screen("01", AURA_NAMES[0], AURA_FACTORY[0].wave, 0, 0, "PADS   TOM D   TOCANDO"); ui_bottom_pads(80, 2, "WORSHIP SHIMMER EFX", 1); save(dir, "5-pads");
    main_screen(0, 0); ui_screen("01", AURA_NAMES[0], AURA_FACTORY[0].wave, 0, 0, "DRUMS   WORSHIP KIT"); ui_bottom_drums(90, "SNARE"); save(dir, "6-drums");
    main_screen(20, 0); ui_screen("U1", "MEU FUNK", AURA_FACTORY[20].wave, 0, 0, "OCT +0  BANCO USER"); save(dir, "7-user");
    puts("aura_ui_test: 7 telas");
    return 0;
}
