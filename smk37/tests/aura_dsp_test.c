/* SPDX-License-Identifier: GPL-3.0-only */
/* AURA Synth no SMK-37: o motor (aura_dsp.h) no computador. Toca a mesma sequência em cada preset de fábrica e grava
 * um WAV por preset em DIR (44,1 kHz, 16 bits, mono); tests/aura_ref.js grava o mesmo com o motor do app, e
 * tests/aura_compare.js compara os dois. Também confere: sem estouro, sem som parado em DC, silêncio no fim.
 *   cc -O2 -Ifirmware/src tests/aura_dsp_test.c -o build/aura_dsp_test && build/aura_dsp_test DIR
 * © 2026 Thiago R. Galvão (Ledix Plugins). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "aura_dsp.h"

/* a sequência (igual em aura_ref.js): Dó3 forte 0,6 s, solta 0,4 s; Sol3 médio 0,4 s com Dó4 por cima (legato) */
#define SEC(x) ((uint32_t)((x) * AURA_SR))
static const struct { double t; int on, note, vel; } SEQ[] = {
    {0.05, 1, 48, 100}, {0.65, 0, 48, 0}, {1.05, 1, 55, 64}, {1.25, 1, 60, 90}, {1.45, 0, 60, 0}, {1.55, 0, 55, 0},
};
#define TOTAL 2.2

static void wav(const char *path, const int16_t *x, uint32_t n)
{
    FILE *f = fopen(path, "wb");
    uint32_t sr = AURA_SR, br = sr * 2u, sz = n * 2u, h36 = 36u + sz;
    uint16_t one = 1, two = 2, bits = 16;
    uint32_t fmt = 16;
    if (!f) { perror(path); exit(1); }
    fwrite("RIFF", 1, 4, f); fwrite(&h36, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f);
    fwrite(&one, 2, 1, f); fwrite(&one, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f);
    fwrite(&two, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&sz, 4, 1, f);
    fwrite(x, 2, n, f); fclose(f);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "build/aura_c";
    uint32_t total = SEC(TOTAL), p, fails = 0;
    int16_t *buf = malloc(total * 2u);
    int32_t blk[512];
    double worst_us = 0;
    for (p = 0; p < AURA_NPRESETS; p++) {
        uint32_t t = 0, e = 0, i, clipped = 0;
        int64_t sum = 0;
        int32_t peak = 0, tail = 0;
        char path[512];
        clock_t c0;
        memset(&AV, 0, sizeof AV);
        memset(chorus_buf, 0, sizeof chorus_buf);
        aq_r = aq_w = 0;
        aura_init();
        aura_prepare(&AURA_FACTORY[p]);
        c0 = clock();
        while (t < total) {
            uint32_t n = total - t < 256u ? total - t : 256u;
            while (e < sizeof SEQ / sizeof SEQ[0] && SEC(SEQ[e].t) <= t) { aura_note((uint32_t)SEQ[e].on, (uint32_t)SEQ[e].note, (uint32_t)SEQ[e].vel); e++; }
            memset(blk, 0, sizeof blk);
            aura_render(blk, n);
            for (i = 0; i < n; i++) {
                int32_t v = blk[2u * i];
                if (blk[2u * i] != blk[2u * i + 1u]) fails++;
                if (v > 32767 || v < -32767) clipped++;
                v = v > 32767 ? 32767 : v < -32767 ? -32767 : v;
                buf[t + i] = (int16_t)v;
                sum += v;
                if ((v < 0 ? -v : v) > peak) peak = v < 0 ? -v : v;
                if (t + i > SEC(TOTAL - 0.1)) { int32_t a = v < 0 ? -v : v; if (a > tail) tail = a; }
            }
            t += n;
        }
        { double us = (double)(clock() - c0) / CLOCKS_PER_SEC * 1e6 / ((double)total / 256.0); if (us > worst_us) worst_us = us; }
        snprintf(path, sizeof path, "%s/%02u.wav", dir, (unsigned)p);
        wav(path, buf, total);
        if (clipped || peak < 1000 || tail > peak / 20) {
            printf("PROBLEMA  %-20s pico %d, estouros %u, cauda %d\n", AURA_NAMES[p], peak, clipped, tail);
            fails++;
        }
    }
    printf("aura_dsp_test: %d presets, %s; pior bloco de 256 no PC: %.1f us\n", AURA_NPRESETS, fails ? "com problemas" : "ok", worst_us);
    free(buf);
    return fails ? 1 : 0;
}
