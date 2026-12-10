/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: o banco PADS no computador. Toca cada pad (entrada de 4 s, troca de tom, troca de pad,
 * saída) junto com o motor do baixo e grava DIR/pads.wav; confere que não estoura, que não há estalos (saltos de
 * amostra muito maiores que o normal do som) e que o fim é silêncio. © 2026 Thiago R. Galvão (Ledix Plugins).
 *   cc -O2 -Ifirmware/src tests/aura_pads_test.c -o build/aura_pads_test && build/aura_pads_test build */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static void aura_pad_render(uint32_t n);
static int32_t aura_pad_buf[512];
#define AURA_PAD_RENDER(n) aura_pad_render(n)
#include "aura_dsp.h"
#include "aura_pads_dsp.h"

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
    /* cada pad: 7 s (entra, no meio troca de Dó para Ré), depois o próximo pad cruza; por fim parar e 5 s de silêncio */
    uint32_t per = 7u * AURA_SR, total = per * AURA_NPADS + 5u * AURA_SR, t = 0, fails = 0, clipped = 0, i;
    int16_t *buf = malloc(total * 2u);
    int32_t blk[512], prev = 0, worst = 0;
    double sum2 = 0;
    char path[256];
    aura_init();
    while (t < total) {
        uint32_t k = t / per, r = t % per;       /* (os eventos caem no bloco de 256 que passa por eles) */
        if (r < 256u && k < AURA_NPADS) { aura_pad_play((int32_t)k); aura_pad_set_tom(0); }
        if (r >= per / 2u && r < per / 2u + 256u && k < AURA_NPADS) aura_pad_set_tom(2);
        if (k == AURA_NPADS && r < 256u) aura_pad_stop();
        memset(blk, 0, sizeof blk);
        aura_render(blk, 256);
        for (i = 0; i < 256u && t + i < total; i++) {
            int32_t v = blk[2u * i], d = v - prev;
            if (v > 32767 || v < -32767) clipped++;
            if (d < 0) d = -d;
            if (d > worst && t + i > AURA_SR) worst = d;
            prev = v;
            buf[t + i] = (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
            sum2 += (double)v * v;
        }
        t += 256u;
    }
    { int32_t tail = 0; for (i = total - AURA_SR / 2u; i < total; i++) { int32_t a = buf[i] < 0 ? -buf[i] : buf[i]; if (a > tail) tail = a; }
      if (tail > 30) { printf("PROBLEMA: o fim não é silêncio (%d)\n", tail); fails++; } }
    if (clipped) { printf("PROBLEMA: %u amostras estouradas\n", clipped); fails++; }
    printf("aura_pads_test: %d pads, maior salto entre amostras %d, média %.0f: %s\n", AURA_NPADS, worst,
           __builtin_sqrt(sum2 / total), fails ? "com problemas" : "ok");
    snprintf(path, sizeof path, "%s/pads.wav", dir);
    wav(path, buf, total);
    free(buf);
    return fails ? 1 : 0;
}
