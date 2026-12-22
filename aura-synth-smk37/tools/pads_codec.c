/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão
 * The encoder of the AURA PAD bank (gen_pads.py runs it): float mono on stdin -> 8 int16 (the predictor, Q11), then the segments of
 * aura_pads_dsp.h, on stdout; the signal-to-noise ratio on stderr. It decodes with the firmware's own pad_block. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define PAD_CODEC_ONLY
#include "../firmware/src/aura_pads_dsp.h"
#define P 8
int main(void)
{
    static float x[1 << 21];
    long n = (long)fread(x, 4, 1 << 21, stdin), i;
    double r[P + 1] = {0}, a[P + 1] = {0}, e, en = 0, sg = 0;
    int16_t lpc[P], buf[32 + P] = {0};
    int ls = 20, j, k, b;
    n -= n % (long)PAD_SEG;
    for (k = 0; k <= P; k++)
        for (i = k; i < n; i++)
            r[k] += x[i] * x[i - k];
    r[0] *= 1 + 1e-5;
    e = r[0];
    for (i = 1; i <= P; i++) {
        double t[P + 1], q = r[i];
        for (j = 1; j < i; j++)
            q -= a[j] * r[i - j];
        q /= e;
        memcpy(t, a, sizeof t);
        a[i] = q;
        for (j = 1; j < i; j++)
            a[j] = t[j] - q * t[i - j];
        e *= 1 - q * q;
    }
    for (j = 0; j < P; j++)
        lpc[j] = (int16_t)lrint(a[j + 1] * 2048);
    fwrite(lpc, 2, P, stdout);
    for (i = 0; i < n; i += 32) {
        double be = 1e30;
        uint8_t bb[13] = {0};
        int16_t keep[32 + P];
        if (i % (long)PAD_SEG == 0)
            fwrite(buf + 32, 2, P, stdout);
        for (b = 8; b < 60; b++) {                          /* every step size, closed loop */
            static const uint16_t FR[4] = {16384, 19484, 23170, 27554};
            int32_t st = (int32_t)(((uint32_t)FR[b & 3] << (b >> 2)) >> 12);
            int16_t o[32 + P];
            uint8_t bk[13] = {(uint8_t)b};
            double er = 0;
            memcpy(o, buf + 32, 2 * P);
            for (j = 0; j < 32; j++) {
                int64_t acc = 1024;
                int32_t pr, c, y;
                double t = x[i + j] * 32767.0;
                for (k = 0; k < P; k++)
                    acc += (int64_t)lpc[k] * o[P + j - 1 - k];
                pr = (int32_t)(acc >> 11);
                c = (int32_t)floor((t - pr) / st);
                c = c < -4 ? -4 : c > 3 ? 3 : c;
                y = pr + (((2 * c + 1) * st) >> 1);
                o[P + j] = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
                er += (t - o[P + j]) * (t - o[P + j]);
                bk[1 + 3 * j / 8] |= (uint8_t)((c + 4) << (3 * j % 8));
                if (3 * j % 8 > 5)
                    bk[2 + 3 * j / 8] |= (uint8_t)((c + 4) >> (8 - 3 * j % 8));
            }
            if (er < be) {
                be = er;
                memcpy(bb, bk, 13);
                memcpy(keep, o, sizeof o);
                ls = b;
            }
        }
        pad_block(lpc, bb, buf);
        if (memcmp(buf, keep, sizeof keep)) {
            fprintf(stderr, "the decoder does not agree at %ld\n", i);
            return 1;
        }
        fwrite(bb, 1, 13, stdout);
        en += be;
        for (j = 0; j < 32; j++)
            sg += pow(x[i + j] * 32767.0, 2);
    }
    fprintf(stderr, "%.1f", 10 * log10(sg / en));
    (void)ls;
    return 0;
}
