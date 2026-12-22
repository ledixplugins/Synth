#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão
"""The AURA PAD bank's recipes, firmware/src/aura_pads.h, measured on the AURA Pad app's recordings (the ledixplugins/pad repository):
of each pad's middle tone, the partials that carry it (frequency, level, how each wanders) and the noise left between them. No
sample of the recordings is kept.
    python3 tools/gen_pads.py PATH/TO/pad          (needs ffmpeg, numpy, scipy, a C compiler)"""
import json, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
from scipy.ndimage import uniform_filter1d, percentile_filter

ROOT = Path(__file__).resolve().parents[1]
FS, NP, NK, LUFS = 22050, 48, 8, -13.5
# the app's recordings change octave at a different tone in each pad: the last tone (0 C .. 11 B) that goes up from C; the ones after
# it are an octave lower. The recipe is measured 6 semitones under it, so no tone is more than 6 semitones away from the recording
TOP = {"base": 11, "abba": 11, "reverse": 9, "synth": 4, "agape-efx": 11, "analog-2": 8, "analog": 11, "atmospheric-efx": 8, "dark": 11,
       "epic-efx": 11, "glacial": 11, "haze-efx": 9, "heavens": 8, "pad-wind-efx": 8, "shimmer-worship-efx": 6, "shimmer": 11,
       "shimmer-2": 11, "sky-bright": 8, "worship-pad": 8}
TONES = ["C", "Cs", "D", "Ds", "E", "F", "Fs", "G", "Gs", "A", "As", "B"]
T = np.array([11025, 7600, 5240, 3612, 2490, 1717, 1184, 816, 563, 388, 267, 184, 127, 88, 60, 42]) * 16 / FS     # the walk's times, s


def load(path):
    r = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "2", "-ar", str(FS), "-f", "f32le", "-"], check=True, capture_output=True).stdout
    x = np.frombuffer(r, np.float32).reshape(-1, 2).astype(np.float64)
    return x[5 * FS:-3 * FS]


def kw(f):                                      # the ear's weight (BS.1770, near enough), power
    return 10 ** (np.interp(np.log2(np.maximum(f, 10)), np.log2([20, 40, 80, 160, 1000, 2000, 4000, 11000]), [-14, -5, -1.4, -.4, 0, 2.5, 3.8, 4]) / 10)


def kloud(x, sr):                               # LUFS (stereo)
    from scipy.signal import lfilter, resample_poly
    y = resample_poly(x, 48000 // 300, sr // 300, axis=0)
    y = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], y, axis=0)
    y = lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], y, axis=0)
    return -0.691 + 10 * np.log10((y ** 2).mean(0).sum())


def measure(x):
    N = len(x); X = np.fft.rfft(x * np.hanning(N)[:, None], axis=0) / N * 2 * 1.633
    f = np.fft.rfftfreq(N, 1 / FS); df = f[1]
    P = (np.abs(X) ** 2).mean(1)                # power a line (its sum = twice the signal's power)
    S = P                                       # one hump a peak: smoothed 1.6 Hz wide, and .5 % of the frequency higher up
    for lo, wd in ((0, 1.6), (320, 2.6), (640, 4), (1280, 7), (2560, 13), (5120, 25)):
        w = max(3, int(round(wd / df)) | 1)
        S = np.where(f >= lo, uniform_filter1d(uniform_filter1d(P, w), w), S)
    floor = percentile_filter(S[::max(1, int(1 / df))], 25, 61).repeat(max(1, int(1 / df)))[:len(S)]
    floor = np.r_[floor, np.full(len(S) - len(floor), floor[-1])]
    fw = percentile_filter(S[::max(1, int(1 / df))], 20, 301).repeat(max(1, int(1 / df)))[:len(S)]; fw = np.r_[fw, np.full(len(S) - len(fw), fw[-1])]
    floor = np.where(f > 900, np.minimum(floor, fw), floor)      # (up there the humps are wide)
    left = S.copy(); left[f < 28] = 0; left[f > 9500] = 0
    W = kw(f) * np.clip(f / 300, 1, 12) ** 1.3; taken = np.zeros(len(P), bool); parts = []
    top = None
    for _ in range(400):
        c = int(np.argmax(left * W))
        if left[c] <= 0 or len(parts) >= NP: break
        lim = max(5, .02 * f[c]); a = b = c; lo = left[c]
        while a > 0 and f[c] - f[a] < lim and left[a - 1] > .012 * left[c] and left[a - 1] < 1.6 * lo: a -= 1; lo = min(lo, left[a])
        lo = left[c]
        while b < len(P) - 2 and f[b] - f[c] < lim and left[b + 1] > .012 * left[c] and left[b + 1] < 1.6 * lo: b += 1; lo = min(lo, left[b])
        a, b = max(a - 1, 0), b + 2
        e = P[a:b].sum() - (floor[a:b]).sum() * .5
        left[a:b] = 0
        if top is None: top = e * W[c]
        if e <= 0 or S[c] < 4 * floor[c] or any(abs(np.log2(h[0] / f[c])) < .3 and e < h[1] ** 2 * 10 ** -3.2 for h in parts) or e * W[c] < top * 10 ** -5.8: continue
        taken[a:b] = True
        q = P[a:b]; fc = (q * f[a:b]).sum() / q.sum(); bw = np.sqrt((q * (f[a:b] - fc) ** 2).sum() / q.sum())
        cv = []
        for ch in range(2):                     # its own envelope
            Z = np.zeros(1 << 11, complex); m = min(b - a, 1 << 11); Z[:m] = (X[a:b, ch])[:m] * 1
            z = np.abs(np.fft.ifft(Z)); h = np.hanning(len(z)); k = h > .25; z = z[k] / h[k]
            cv.append(z.std() / z.mean())
        d = min(1., np.mean(cv) / .5)
        parts.append((fc, np.sqrt(e), d, max(bw, .02), e * W[c]))
    # the noise between them: a smooth spectrum, 8 poles
    R = np.where(taken, np.nan, P)
    edges = np.r_[0, np.geomspace(60, FS / 2, 60)]; g = []
    for a, b in zip(edges, edges[1:]):
        m = R[(f >= a) & (f < b)]; m = m[~np.isnan(m)]; g.append((np.percentile(uniform_filter1d(m, 9), 35) * 1.25 if b < 900 else m.mean()) if len(m) > 30 else np.nan)
    g = np.array(g); c = (edges[:-1] + edges[1:]) / 2; ok = ~np.isnan(g)
    D = np.exp(np.interp(f, c[ok], np.log(g[ok] + 1e-20))) * np.minimum(1, (f / 90) ** 2) 
    best = None                                 # the noise's darkness: a one-pole filter twice, then 8 poles for the rest
    w = 2 * np.pi * f / FS; hp = np.abs(1 - 243 / 256 * np.exp(-1j * w)) ** 2; H = (f > 60) & (f < 9500); lw = 1 / np.maximum(f[H], 200)
    for dk in range(0, 16):
        p = dk / 16; F = hp * ((1 - p) ** 2 / np.abs(1 - p * np.exp(-1j * w)) ** 2) ** 2
        r = np.fft.irfft(D / F)[:NK + 1].copy(); r[0] *= 1 + 1e-7
        A, e, ks = np.array([1.]), r[0], []
        for i in range(1, NK + 1):
            k = float(np.clip(round(-np.dot(A, r[i:0:-1]) / e * 2048), -2000, 2000)) / 2048; ks.append(int(k * 2048))
            A = np.r_[A, 0] + k * np.r_[0, A[::-1]]; e *= 1 - k * k
        q = F[H][::97] / np.abs(np.exp(-1j * np.outer(w[H][::97], np.arange(NK + 1))) @ A) ** 2
        t = D[H][::97]; dd = 10 * np.log10(q / t); u = lw[::97] * np.maximum(10 * np.log10(t / t.max()) + 70, 0) + 1e-9
        m = (dd * u).sum() / u.sum(); err = (np.abs(dd - m) * u).sum() / u.sum()
        if best is None or err < best[0] - .02:
            best = (err, dk, ks, 10 ** (-m / 20))
    err, dk, ks, ng = best
    noise = ng * np.sqrt(len(P)) * np.sqrt(3) * .7071      # a uniform source has a third of its peak's power
    print(f"   noise fit {err:.1f} dB, dark {dk}", end=" ")
    parts.sort()
    return parts, ks, dk, noise, D.sum() / P.sum()


def main():
    pad = Path(sys.argv[1])
    cat = json.loads((pad / "catalog.json").read_text())["pads"]
    rev = subprocess.run(["git", "-C", str(pad), "rev-parse", "--short=12", "HEAD"], capture_output=True, text=True).stdout.strip()
    pt, rows = [], []
    for p in cat:
        x = load(pad / p["files"][TONES[(TOP[p["id"]] - 6) % 12]])
        parts, ks, dk, noise, nr = measure(x)
        g = .22 / max(a for _, a, *_ in parts); noise *= g
        q = []
        for fc, a, d, bw, _ in parts:
            lv = int(np.clip(round(-20 * np.log10(a * g) / .375), 24, 240))
            q.append((int(round(6144 * np.log2(fc / 16))), lv, int(round(d * 15)) << 4 | int(np.argmin(np.abs(np.log(T / (.33 / bw)))))))
        rows.append([p["name"].upper(), len(pt), len(q), 4096, int(np.clip(round(noise * 4096), 0, 65535)), TOP[p["id"]], dk, ks]); pt += q
        print(f"{rows[-1][0]:20} {len(q)} partials, noise {10 * np.log10(nr + 1e-9):6.1f} dB, wander {np.mean([a[2] for a in parts]):.2f}")

    def write():
        out = ["/* SPDX-License-Identifier: GPL-3.0-only",
               f" * Generated by tools/gen_pads.py, measured on the AURA Pad recordings (ledixplugins/pad {rev}): do not edit by hand.",
               " * Recipes, no recording in them (LICENSING.md). */", "#pragma once",
               f"static const pad_part_t AURA_PART[{len(pt)}] = {{"]
        out += ["    " + " ".join(f"{{{a}, {b}, {c}}}," for a, b, c in pt[i:i + 8]) for i in range(0, len(pt), 8)]
        out += ["};", f"#define AURA_NPAD {len(rows)}u", "static const pad_info_t AURA_PADS[AURA_NPAD] = {"]
        out += [f'    {{"{n}", {o}u, {c}u, {g}u, {z}u, {t}, {d}, {{{", ".join(map(str, k))}}}}},' for n, o, c, g, z, t, d, k in rows]
        (ROOT / "firmware/src/aura_pads.h").write_text("\n".join(out + ["};", ""]))
    with tempfile.TemporaryDirectory() as tmp:  # the level: each one played by the firmware's own code, and set to LUFS
        for turn in range(2):
            write()
            subprocess.run(["cc", "-O2", "-w", "-o", f"{tmp}/t", str(ROOT / "tests/aura_pads_test.c"), "-lm"], check=True)
            for i, r in enumerate(rows):
                y = np.frombuffer(subprocess.run([f"{tmp}/t", "render", str(i), str((r[5] - 6) % 12), "24"], capture_output=True, check=True).stdout, np.int16).reshape(-1, 2) / 32768
                y = y[5 * 44100:23 * 44100]; l = kloud(y, 44100); r[3] = int(min(65535, round(r[3] * 10 ** ((LUFS - l) / 20))))
                if turn: print(f"{r[0]:20} {l:.1f} LUFS, peak {np.abs(y).max():.2f}, gain {r[3]}")
        write()
    print(len(pt) * 4 + len(rows) * 32, "bytes")


main()
