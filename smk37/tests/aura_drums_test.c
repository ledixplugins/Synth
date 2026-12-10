/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: o banco DRUMS no computador. Bate cada peça forte e fraco (cada uma tem que soar, a fraca
 * mais baixa), o hi-hat fechado corta o aberto, depois um ritmo de 8 compassos a 72 BPM com o pad por baixo (para
 * ouvir: DIR/drums.wav). Confere que não estoura e que o fim é silêncio. © 2026 Thiago R. Galvão (Ledix Plugins).
 *   cc -O2 -Ifirmware/src tests/aura_drums_test.c -o build/aura_drums_test && build/aura_drums_test build */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static void aura_pad_render(uint32_t n);
static void aura_drum_render(uint32_t n);
static int32_t aura_pad_buf[512];
#define AURA_PAD_RENDER(n) (aura_pad_render(n), aura_drum_render(n))
#include "aura_dsp.h"
#include "aura_pads_dsp.h"
#include "aura_drums_dsp.h"

static int16_t *buf;
static uint32_t pos, clipped;
static void run(uint32_t frames)                /* frames de 256 em 256 */
{
    int32_t blk[512];
    uint32_t i, n;
    while (frames) {
        n = frames < 256u ? frames : 256u;
        memset(blk, 0, sizeof blk);
        aura_render(blk, n);
        for (i = 0; i < n; i++) { int32_t v = blk[2u * i]; if (v > 32767 || v < -32767) clipped++;
            buf[pos++] = (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v); }
        frames -= n;
    }
}
static int32_t peak(uint32_t a, uint32_t b) { int32_t p = 0; for (; a < b; a++) { int32_t v = buf[a] < 0 ? -buf[a] : buf[a]; if (v > p) p = v; } return p; }
static void wav(const char *path, const int16_t *x, uint32_t n)
{
    FILE *f = fopen(path, "wb");
    uint32_t sr = AURA_SR, br = sr * 2u, sz = n * 2u, h36 = 36u + sz, fmt = 16;
    uint16_t one = 1, two = 2, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&h36, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f);
    fwrite(&one, 2, 1, f); fwrite(&one, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f);
    fwrite(&two, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&sz, 4, 1, f);
    fwrite(x, 2, n, f); fclose(f);
}
int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "build";
    uint32_t d, fails = 0, step = AURA_SR * 60u / 72u / 2u, b;   /* colcheia a 72 BPM */
    char path[256];
    buf = calloc(AURA_SR * 60u, 2u);
    aura_init();
    for (d = 0; d < AURA_NDRUMS; d++) {         /* cada peça: forte, depois fraca */
        uint32_t a = pos; int32_t pf, pw;
        aura_drum_hit(d, 127); run(AURA_SR / 2u); pf = peak(a, pos);
        a = pos; aura_drum_hit(d, 40); run(AURA_SR / 2u); pw = peak(a, pos);
        if (pf < 2000 || pw >= pf) { printf("PROBLEMA: %s forte %d, fraca %d\n", AURA_DRUM_NAMES[d], pf, pw); fails++; }
    }
    { uint32_t a; aura_drum_hit(3, 127); run(AURA_SR / 10u); aura_drum_hit(2, 1); a = pos + AURA_SR / 20u; run(AURA_SR / 5u);
      if (peak(a, pos) > 3000) { printf("PROBLEMA: o hi-hat fechado não cortou o aberto (%d)\n", peak(a, pos)); fails++; } }
    run(AURA_SR);
    aura_pad_set_tom(2); aura_pad_play(0);        /* o ritmo, com o pad em Ré por baixo */
    for (b = 0; b < 64u; b++) {
        if (b % 8u == 0u || b % 8u == 5u) aura_drum_hit(0, 120);
        if (b % 8u == 2u || b % 8u == 6u) aura_drum_hit(1, 110);
        aura_drum_hit(b % 8u == 7u ? 3 : 2, b & 1u ? 70 : 100);
        if (b == 0u) aura_drum_hit(7, 100);
        if (b == 60u) aura_drum_hit(4, 110);
        if (b == 61u) aura_drum_hit(5, 110);
        if (b == 62u) aura_drum_hit(6, 115);
        run(step);
    }
    aura_drum_hit(0, 127); aura_drum_hit(7, 120); aura_pad_stop();
    run(AURA_SR * 6u);
    if (peak(pos - AURA_SR / 2u, pos) > 30) { printf("PROBLEMA: o fim não é silêncio\n"); fails++; }
    if (clipped) { printf("PROBLEMA: %u amostras estouradas\n", clipped); fails++; }
    snprintf(path, sizeof path, "%s/drums.wav", dir);
    wav(path, buf, pos);
    printf("aura_drums_test: %d peças, %.1f s: %s\n", AURA_NDRUMS, (double)pos / AURA_SR, fails ? "com problemas" : "ok");
    return fails ? 1 : 0;
}
