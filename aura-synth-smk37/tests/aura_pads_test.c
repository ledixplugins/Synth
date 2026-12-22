/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão
 * The AURA PAD bank's player on the host. No argument: the checks. "render PAD TONE SECONDS": raw int16 stereo on stdout. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FS 44100u
static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
#include <math.h>
static int16_t SINE[1025];
#define PAD_POOL
#include "../firmware/src/aura_pads_dsp.h"

static int32_t o[64];
static int32_t peak, jump, last[2];
static void run(double s, FILE *f)
{
    long k, n = (long)(s * FS / 32);
    int i;
    for (k = 0; k < n; k++) {
        memset(o, 0, sizeof o);
        pad_render(o, 32, 4096);
        for (i = 0; i < 64; i++) {
            int32_t a = abs(o[i]), d = abs(o[i] - last[i & 1]);
            peak = a > peak ? a : peak;
            jump = d > jump ? d : jump;
            last[i & 1] = o[i];
            if (f) { int16_t v = (int16_t)o[i]; fwrite(&v, 2, 1, f); }
        }
    }
}
int main(int argc, char **argv)
{
    int p;
    for (p = 0; p < 1025; p++) SINE[p] = (int16_t)lrint(32767 * sin(p * 6.283185307179586 / 1024));
    if (argc == 5 && !strcmp(argv[1], "render")) {
        double s = atof(argv[4]);
        pad_play(atoi(argv[2]), atoi(argv[3]), 4000);
        run(s, stdout);
        pad_play(-1, 0, 4000);
        run(4.2, stdout);
        return 0;
    }
    CHECK(!pad_live());
    run(.1, 0); CHECK(peak == 0);                               /* off: adds nothing */
    for (p = 0; p < (int)AURA_NPAD; p++) {
        int t;
        CHECK(AURA_PADS[p].np <= PAD_NP && AURA_PADS[p].part + AURA_PADS[p].np <= sizeof AURA_PART / sizeof *AURA_PART);
        for (t = 0; t < 12; t++) {
            memset(pad_v, 0, sizeof pad_v); last[0] = last[1] = 0; peak = jump = 0;
            pad_play(p, t, 4000); run(20, 0);
            CHECK(peak < 32000); CHECK(peak > 3000);
            pad_play(-1, 0, 4000); run(4.1, 0);
            CHECK(!pad_live()); CHECK(last[0] == 0 && last[1] == 0);
        }
    }
    memset(pad_v, 0, sizeof pad_v);                             /* keys hammered: never a lost request, never a step */
    peak = jump = 0;
    for (p = 0; p < 400; p++) { pad_play(p % 19, p % 12, 4000); run(.02 + .013 * (p % 7), 0); }
    CHECK(peak < 32767); printf("hammered: peak %d, largest step %d\n", (int)peak, (int)jump);
    pad_play(3, 5, 4000); run(5, 0); CHECK(pad_live() && (pad_v[0].gain == PAD_ONE || pad_v[1].gain == PAD_ONE));
    pad_play(-1, 0, 4000); run(4.1, 0); CHECK(!pad_live());
    printf(bad ? "aura_pads_test: FAILED\n" : "aura_pads_test: ok\n");
    return bad;
}
