#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Ledix Plugins, Thiago R. Galvão
"""The DRUM KIT bank's recipes, firmware/src/aura_drums.h, measured on the AURA Pad app's drum kits (the ledixplugins/pad repository):
of each piece its body (the pitch and level of its lowest tone), the modes that ring in it and the noise left, as shapes and
levels in time. No sample of the recordings is kept.
    python3 tools/gen_drums.py PATH/TO/pad          (needs ffmpeg, numpy, scipy)"""
import json, subprocess, sys
from pathlib import Path
import numpy as np
from scipy.optimize import minimize
from scipy.signal import firwin, fftconvolve, hilbert

ROOT = Path(__file__).resolve().parents[1]
FS, BL, NK = 44100, 32, 12
LEVEL = 0.62                                    # the app's levelled sounds -> full scale: a full kick peaks near -2 dB


def points(num, cap, end):                      # as dkit_next places them, blocks
    t = [0]
    while t[-1] * BL < end * FS: t.append(t[-1] + min(max(3, t[-1] * num >> 3), cap * 8))
    return t


# piece: name on the screen, body (0 none, or everything under so many Hz), modes at most, how long (s), the widest distance of its points (body, noise; 8 blocks: 5.8 ms)
KITS = [
    ("WORSHIP KIT", [
        ("kick-kit-3", "KICK", 330, 16, 1.0, (3, 40)), ("snare-kit-3", "SNARE", 420, 20, .9, (3, 40)), ("hihat-kit-3", "HI-HAT", 0, 12, .9, (3, 40)),
        ("hihat-open-kit-3", "OPEN HAT", 0, 24, 2.3, (3, 60)), ("tom-1-kit-3", "TOM 1", 420, 16, 1.5, (3, 40)), ("tom-2-kit-3", "TOM 2", 420, 16, 1.4, (3, 40)),
        ("tom-3-kit-3", "TOM 3", 420, 16, 1.6, (3, 40)), ("crash-kit-3", "CRASH", 0, 24, 5.5, (3, 90))]),
    ("WORSHIP FX", [
        ("sub-kick-fxkit-4", "SUB KICK", 330, 20, 2.0, (3, 60)), ("boom-fxkit-4", "BOOM", 330, 12, 2.4, (4, 60)), ("perc-fxkit-4", "PERC", 0, 24, 4.0, (3, 80)),
        ("wood-fxkit-4", "WOOD", 420, 24, 3.4, (3, 80)), ("tumb-fxkit-4", "TUMB", 0, 24, 1.8, (3, 60)), ("blop-fxkit-4", "BLOP", 1000, 16, 6.0, (5, 90)),
        ("noise-fxkit-4", "NOISE", 0, 0, 4.2, (3, 90)), ("swell-fxkit-4", "SWELL", 0, 0, 7.6, (3, 48))])]


def load(path):
    r = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(FS), "-f", "f32le", "-"], check=True, capture_output=True).stdout
    return np.frombuffer(r, np.float32).astype(np.float64)


def take(pad, d, pid):                          # the app's sound at the app's level; it speaks at once
    x = load(pad / d["file"])[int(d.get("o", 0) * FS):] * d["g"] * LEVEL
    return x if pid[:5] == "swell" else x[max(0, int(np.argmax(np.abs(x) > .02 * np.abs(x).max())) - 6):]


def kw(f):
    return 10 ** (np.interp(np.log2(np.maximum(f, 10)), np.log2([20, 40, 80, 160, 1000, 2000, 4000, 16000]), [-14, -5, -1.4, -.4, 0, 2.5, 3.8, 3]) / 10)


def body(x, hz, pts):
    """the tone under hz -> points (f, dB), its phase, what is left. Fitted to the wave itself"""
    n = len(x); h = firwin(1201, hz, fs=FS)
    y = fftconvolve(np.pad(x, 600), h, "same")[600:-600]
    z = hilbert(np.pad(y, 4000))[4000:-4000]; ph = np.unwrap(np.angle(z)) + np.pi / 2; a = np.abs(z)
    t = np.minimum(np.array(pts) * BL, n - 1); m = len(t); grid = np.arange(n)
    hats = np.stack([np.interp(grid, t, np.eye(m)[i]) for i in range(m)])
    # the pitch: straight lines whose sum follows the phase (weighted by the level); the level: lines too
    C = np.vstack([np.cumsum(hats, 1) - hats[:, :1], np.ones(n)]).T * 2 * np.pi / FS; C[:, -1] = 1
    w = np.sqrt(np.convolve(a ** 2, np.ones(65) / 65, "same")) + 1e-9; w = w / w.max(); q = slice(0, n, 2)
    reg = np.zeros((m - 2, m + 1))
    for i in range(m - 2): reg[i, i:i + 3] = [1, -2, 1]
    v = np.linalg.lstsq(np.vstack([C[q] * w[q, None], reg * 2e-2]), np.r_[(ph * w)[q], np.zeros(m - 2)], rcond=None)[0]
    f = np.round(6144 * np.log2(np.clip(v[:m], 16.1, 1500) / 16)).astype(int); p = v[-1] % (2 * np.pi)
    F = np.interp(grid, t, 16 * 2 ** (f / 6144)); q = 2 * np.pi * (np.cumsum(F) - F[0]) / FS + p
    c = np.sin(q); L = np.maximum(np.array([np.dot(y * c * h, np.ones(n)) / (np.dot(c * c * h, np.ones(n)) + 1e-9) for h in hats]), 1e-5)
    e = lambda A: ((10 ** (np.interp(grid, t, A) / 20) * c - y)[::3] ** 2).sum()
    A = minimize(e, 20 * np.log10(L), method="L-BFGS-B", options={"maxiter": 80, "maxfun": 4000}).x
    A = np.round(np.clip(-A * 8, 0, 760)).astype(int)
    out = 10 ** (-np.interp(grid, t, A) / 160) * c
    return list(zip(f, A)), int(p / 2 / np.pi * 65536) & 65535, x - out, 10 * np.log10(((out - y) ** 2).sum() / (y ** 2).sum())


def modes(x, most):
    """tones that ring down, one after another the one that explains most (as heard); then all their levels and phases together"""
    N = 1 << 17; L = min(len(x), N); r = x[:L].copy(); n = np.arange(L); f = np.fft.rfftfreq(N, 1 / FS); W = kw(f) * (f > 45) * (f < 15000)
    D = np.r_[np.geomspace(1.2, 120, 9), 220, 400, 750]; got = []

    def basis(fd):
        e = np.exp(-fd[1] * n / FS); return np.stack([e * np.cos(2 * np.pi * fd[0] * n / FS), e * np.sin(2 * np.pi * fd[0] * n / FS)])

    def gain(fd):
        if not (40 < fd[0] < 15500 and 1 < fd[1] < 1200): return 0
        B = basis(fd); return -float((np.dot(B, r) ** 2 / (B ** 2).sum(1)).sum())
    e0 = (np.abs(np.fft.rfft(r, N)) ** 2 * W).sum()
    while len(got) < most:
        best = (0,)
        for d in D:
            w = np.exp(-d * n / FS); X = np.abs(np.fft.rfft(r * w, N)) ** 2 / ((w ** 2).sum() / 2); q = X * W
            k = int(np.argmax(q)); a, b = max(0, k - 600), k + 600
            if (X[k] > (14 if f[k] > 420 else 3) * np.median(X[a:b]) or X[k] * 2 / N * (N / 2) > .1 * N * ((r * w) ** 2).sum() / N) and q[k] > best[0]: best = (q[k], f[k], d)     # (a peak of a noise is not a mode)
        if best[0] < e0 / N * 2 * 3e-5: break
        s = minimize(gain, best[1:], method="Nelder-Mead", options={"initial_simplex": [[best[1], best[2]], [best[1] + .3 * best[2] / 6 + .1, best[2]], [best[1], best[2] * 1.3]], "maxiter": 60})
        fd = s.x if s.fun < 0 else best[1:]
        B = basis(fd); c = np.linalg.lstsq(B.T, r, rcond=None)[0]; r -= c @ B; got.append(tuple(fd))
    if not got: return [], x
    B = np.concatenate([basis(g) for g in got]); G = B @ B.T; c = np.linalg.solve(G + np.eye(len(G)) * 1e-6 * np.trace(G) / len(G), B @ x[:L])
    out, y = [], np.zeros(len(x)); m = np.arange(len(x))
    for (fr, d), (cs, sn) in zip(got, c.reshape(-1, 2)):
        a, ph = np.hypot(cs, sn), np.arctan2(cs, sn); w = 2 * np.pi * fr / FS; rr = np.exp(-d / FS)
        s = lambda k: a * rr ** k * np.sin(w * k + ph)
        out.append((d, np.log(a + 1e-9) / d, [int(round(2 * rr * np.cos(w) * 2 ** 29)), int(round(rr * rr * 2 ** 29)), int(round(s(-1) * 2 ** 26)), int(round(s(-2) * 2 ** 26)), max(1, int(np.ceil(np.log(max(a, 1e-9) * 10 ** (76 / 20)) / d * FS / BL)))]))
        y += a * np.exp(-d * m / FS) * np.sin(w * m + ph)
    out.sort(key=lambda o: -o[2][4])                      # the longest first
    return [o[2] for o in out], x - y


def noise(x, pts):
    """the shape (reflection coefficients) and the level of what is left, at each point"""
    out = []; P2 = np.cumsum(np.r_[0, x ** 2]); n = len(x)
    for i, p in enumerate(pts):
        c = p * BL; a = c - (c - pts[i - 1] * BL) // 2 if i else 0; b = c + (pts[i + 1] * BL - c) // 2 if i + 1 < len(pts) else c + 64
        a, b = min(a, n - 65), min(b, n); lv = (P2[b] - P2[a]) / max(b - a, 1)
        if b - a < 400: a, b = max(0, c - 100), min(n, max(c + 300, b))
        s = x[a:b] * np.hanning(b - a + 2)[1:-1]
        r = np.correlate(s, s, "full")[len(s) - 1:len(s) + NK]; r = np.pad(r, (0, NK + 1 - len(r))) + 1e-16; r *= np.exp(-.5 * (2 * np.pi * 130 / FS * np.arange(NK + 1)) ** 2); r[0] *= 1 + 1e-5
        A, e, ks = np.array([1.]), r[0], []
        for j in range(1, NK + 1):
            k = np.clip(-np.dot(A, r[j:0:-1]) / e, -.999, .999); q = int(np.clip(round(np.sign(k) * (1 - np.sqrt(1 - abs(k))) * 128), -124, 124))
            ks.append(q); A = np.r_[A, 0] + k * np.r_[0, A[::-1]]; e *= 1 - k * k
        db = 10 * np.log10(lv * 3 + 1e-14)
        out.append((int(np.clip(round(-db * 2), 0, 255)), ks))
    return out


def main():
    pad = Path(sys.argv[1])
    cat = {d["id"]: d for d in json.loads((pad / "catalog.json").read_text())["drums"]}
    rev = subprocess.run(["git", "-C", str(pad), "rev-parse", "--short=12", "HEAD"], capture_output=True, text=True).stdout.strip()
    B, M, Z, rows = [], [], [], []
    for kit, ps in KITS:
        for pid, name, hz, most, dur, step in ps:
            x = take(pad, cat[pid], pid); x = np.pad(x, (0, max(0, int(dur * FS) + 4000 - len(x))))
            bp, zp = points(2, step[0], dur), points(3, step[1], dur)
            b, ph, r, fit = body(x, hz, bp) if hz else ([], 0, x, 0)
            m, r2 = modes(r, most) if most else ([], r)
            if hz == 330 and name != "KICK": r2 = r2 - fftconvolve(np.pad(r2, 600), firwin(1201, 300, fs=FS), "same")[600:-600]   # (all lows: no noise there)
            z = noise(r2, zp)
            if b: b[-1] = (b[-1][0], 760)
            z[-1] = (255, z[-1][1])
            while len(z) > 2 and z[-2][0] > 156: z.pop(); z[-1] = (255, z[-1][1])
            while len(b) > 2 and b[-2][1] > 610: b.pop(); b[-1] = (b[-1][0], 760)
            e = lambda s: 10 * np.log10((s ** 2).sum() / (x ** 2).sum())
            rows.append((name, len(B), len(M), len(Z), 4096, len(b), len(m), len(z), 4 if name == "HI-HAT" else 0, step[0], step[1], ph))
            B += b; M += m; Z += z
            print(f"{name:10} body {len(b):2} ({fit:5.1f} dB)  modes {len(m):2}  noise {len(z):2} points; left after the body {e(r):5.1f} dB, after the modes {e(r2):5.1f}  {len(b)*4+len(m)*20+len(z)*13} B")
    out = ["/* SPDX-License-Identifier: GPL-3.0-only",
           f" * Generated by tools/gen_drums.py, measured on the AURA Pad drum kits (ledixplugins/pad {rev}): do not edit by hand.",
           " * Recipes, no recording in them (LICENSING.md). */", "#pragma once",
           f"static const dkit_body_t DKIT_BODY[{len(B)}] = {{"]
    out += ["    " + " ".join(f"{{{a}, {b}}}," for a, b in B[i:i + 10]) for i in range(0, len(B), 10)]
    out += ["};", f"static const dkit_mode_t DKIT_MODES[{len(M)}] = {{"] + ["    " + " ".join("{" + ", ".join(map(str, m)) + "}," for m in M[i:i + 3]) for i in range(0, len(M), 3)]
    out += ["};", f"static const dkit_noise_t DKIT_NOISE[{len(Z)}] = {{"] + ["    " + " ".join(f"{{{a}, {{{', '.join(map(str, k))}}}}}," for a, k in Z[i:i + 3]) for i in range(0, len(Z), 3)]
    out += ["};", f"#define DKIT_NKIT {len(KITS)}u", "#define DKIT_NPC 8u", "static const dkit_piece_t DKIT_PIECES[DKIT_NKIT * DKIT_NPC] = {"]
    out += [f'    {{"{r[0]}", ' + ", ".join(f"{v}u" for v in r[1:]) + "}," for r in rows]
    out += ["};", "static const char *const DKIT_KITS[DKIT_NKIT] = {" + ", ".join(f'"{k}"' for k, _ in KITS) + "};", ""]
    (ROOT / "firmware/src/aura_drums.h").write_text("\n".join(out))
    print(len(B) * 4 + len(M) * 20 + len(Z) * 13 + len(rows) * 24, "bytes")


main()
