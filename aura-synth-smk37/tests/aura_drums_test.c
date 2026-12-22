/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão
 * The DRUM KIT bank's player on the host. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FS 44100u
static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
#include <math.h>
static int16_t SINE[1025];
#define DKIT_POOL
#include "../firmware/src/aura_drums_dsp.h"

static int32_t o[64], peak, jump, last;
static void run(double s, int32_t dc)
{
    long k, n = (long)(s * FS / 32);
    int i;
    for (k = 0; k < n; k++) {
        for (i = 0; i < 64; i++)
            o[i] = dc;
        if (dkit_n)
            dkit_render(o, 32, 4096);
        for (i = 0; i < 64; i += 2) {
            int32_t a = abs(o[i]), d = abs(o[i] - last);
            CHECK(o[i] == o[i + 1] && o[i] >= -32768 && o[i] <= 32767);
            peak = a > peak ? a : peak;
            jump = d > jump ? d : jump;
            last = o[i];
        }
    }
}
int main(void)
{
    uint32_t p, i, n;
    for (i = 0; i < 1025; i++) SINE[i] = (int16_t)lrint(32767 * sin(i * 6.283185307179586 / 1024));
    run(.1, 0); CHECK(peak == 0);
    for (p = 0; p < DKIT_NKIT * DKIT_NPC; p++) {
        const dkit_piece_t *q = &DKIT_PIECES[p];
        CHECK(q->nmode <= DKIT_NM && q->bstep && q->nstep && q->nbody + q->nnoise + q->nmode > 3);
        CHECK(q->body + q->nbody <= sizeof DKIT_BODY / sizeof *DKIT_BODY && q->mode + q->nmode <= sizeof DKIT_MODES / sizeof *DKIT_MODES);
        CHECK(q->noise + q->nnoise <= sizeof DKIT_NOISE / sizeof *DKIT_NOISE);
    }
    for (p = 0; p < DKIT_NKIT * DKIT_NPC; p++) {
        int32_t was = 0;
        for (i = 1; i < 128; i += 42) {                     /* louder with the velocity; each one ends by itself, in silence */
            peak = 0; last = 0;
            dkit_hit(p, i, DKIT_LIVE); CHECK(dkit_n == 1); run(9, 0);
            CHECK(peak * 5 > was * 4 && peak < 32000 && dkit_n == 0 && last == 0); was = peak;
        }
        CHECK(was > 8000);
    }
    for (i = 0; i < 4000; i++) {                            /* everything at once, for a minute and a half */
        dkit_hit((i * 7 + i / 5) % 16, 1 + i * 37 % 127, i % 900 > 700 ? 3 : DKIT_LIVE);
        for (p = n = 0; p < DKIT_NV; p++) n += dkit_v[p].age && dkit_v[p].piece >= 0;
        CHECK(n == dkit_n && n <= DKIT_NV);
        run(.001 * (i % 47), i & 64 ? 20000 : -9000);
    }
    dkit_stop(); run(.01, 0); CHECK(dkit_n == 0); last = 0;
    dkit_hit(3, 127, DKIT_LIVE); run(.2, 0); dkit_hit(2, 90, DKIT_LIVE); run(.01, 0);   /* the closed hat ends the open one */
    for (p = n = 0; p < DKIT_NV; p++) n += dkit_v[p].age && dkit_v[p].piece == 3;
    CHECK(n == 0 && dkit_n == 1); run(3, 0);
    for (i = 0; i < 30; i++) { dkit_hit(0, 100, DKIT_LIVE); run(.012, 0); }   /* a roll keeps two hits */
    for (p = n = 0; p < DKIT_NV; p++) n += dkit_v[p].age && dkit_v[p].piece == 0 && !dkit_v[p].cut;
    CHECK(n == 2); run(3, 0); CHECK(dkit_n == 0);
    o[0] = 32767; for (i = 0; i < 64; i++) o[i] = i & 2 ? 32767 : -32768;      /* a synth at full scale: it stays, nothing wraps */
    dkit_hit(0, 127, DKIT_LIVE); dkit_render(o, 32, 6492);
    for (i = 0; i < 64; i++) CHECK(o[i] >= -32768 && o[i] <= 32767);
    printf(bad ? "aura_drums_test: FAILED\n" : "aura_drums_test: ok\n");
    return bad;
}
