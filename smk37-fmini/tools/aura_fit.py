#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Thiago R. Galvão (Ledix Plugins)
"""Fits a FMini-1 patch to the sound of an AURA Synth preset: renders candidates through the firmware's own DSP
(tests/hostsim.c) and the AURA reference (smk37 tests/aura_ref.js, the app's engine) and compares them.
  python3 tools/aura_fit.py AURA_REF.wav            # grid search of the cutoff and the contour
"""
import itertools, os, subprocess, sys, wave, pathlib
import numpy as np
HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
import gen_fmini_presets as G, fmini_bank
SR = 44100

def read(p):
    w = wave.open(str(p)); n = w.getnframes(); ch = w.getnchannels()
    d = np.frombuffer(w.readframes(n), dtype=np.int16).astype(float).reshape(-1, ch).mean(1)
    return d

def feat(x, t0, t1=0.6):
    """level in 50 ms steps over the note, and the spectrum (1/3-octave bands, dB) of its first 0.5 s"""
    seg = x[int(t0 * SR):int((t0 + t1) * SR)]
    env = [20 * np.log10(np.sqrt(np.mean(seg[i:i + 2205] ** 2)) + 1) for i in range(0, len(seg) - 2205, 2205)]
    w = seg[:int(0.5 * SR)] * np.hanning(int(0.5 * SR))
    sp = np.abs(np.fft.rfft(w, 1 << 16)) ** 2
    fr = np.fft.rfftfreq(1 << 16, 1 / SR)
    bands = []
    for c in 30 * 2 ** (np.arange(0, 33) / 3):
        m = (fr >= c / 2 ** (1 / 6)) & (fr < c * 2 ** (1 / 6))
        bands.append(10 * np.log10(sp[m].sum() + 1))
    return np.array(env), np.array(bands)

def dist(a, b):
    ea, ba = a; eb, bb = b
    n = min(len(ea), len(eb))
    off = np.mean(ea[:n] - eb[:n])                     # the level is trimmed later: compare the shapes
    return np.sqrt(np.mean((ea[:n] - eb[:n] - off) ** 2)), np.sqrt(np.mean((ba - bb - (np.mean(ba) - np.mean(bb))) ** 2))

def render(cands, hdr_backup):
    """cands: list of kwargs for Bank.add; they take slots 0..n-1 of the header, hostsim renders each"""
    b = fmini_bank.build(G.Bank())
    for i, kw in enumerate(cands):
        t = G.Bank(); t.add(**kw); b.p[i] = t.p[0]
    hdr = ROOT / "firmware" / "src" / "eng_fmini_presets.h"
    G.emit(b, hdr)
    out = ROOT / "build" / "fit"
    subprocess.check_call(["gcc", "-O2", "-w", "-I" + str(ROOT / "build/gen"), "-I" + str(ROOT / "firmware/src"), "-o", str(out / "hs"),
                           str(ROOT / "tests/hostsim.c"), "-lm"])
    res = []
    for i in range(len(cands)):
        env = dict(os.environ, NOTE="7", OCT="-1", SECS="2", PRESET="1", SENDS="0,0,0")
        subprocess.check_call([str(out / "hs"), "14", str(i), "1", str(out / ("c%d.wav" % i))], env=env, stderr=subprocess.DEVNULL)
        res.append(read(out / ("c%d.wav" % i)))
    return res


def harm(x, t0, w, f0=32.703, nh=9):
    """the first nh harmonics (dB re the fundamental, floor -60) in the window [t0, t0 + w] s, and the level of the window (dB)"""
    seg = x[int(t0 * SR):int((t0 + w) * SR)]
    sp = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), 1 << 18)); fr = np.fft.rfftfreq(1 << 18, 1 / SR)
    a = []
    for k in range(1, nh + 1):
        m = (fr > f0 * k * 0.97) & (fr < f0 * k * 1.03)
        a.append(sp[m].max() + 1e-9)
    a = 20 * np.log10(np.array(a))
    return np.maximum(a - a[0], -60), 20 * np.log10(np.sqrt(np.mean(seg ** 2)) + 1)

WINS = ((0.02, 0.08), (0.12, 0.12), (0.30, 0.25))

def hfeat(x, t0=0.05):
    return [harm(x, t0 + a, b) for a, b in WINS]

def hdist(a, b):
    """rms of the harmonic differences (dB) over the windows, and the level offset of each window"""
    d = [np.sqrt(np.mean((p[0] - q[0]) ** 2)) for p, q in zip(a, b)]
    lv = [p[1] - q[1] for p, q in zip(a, b)]
    return float(np.mean(d)), lv
