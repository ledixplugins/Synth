# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Thiago R. Galvão (Ledix Plugins)
"""AURA Synth 1.0.2: the PADS bank, slots 207..225: one FMini-1 patch for each pad of the AURA Pad app (catalog.json, the C pad).
The firmware has no sample player: each patch is built from the oscillators, the filter, the contour and the effects, and its
settings were fitted (tools/pads_fit.py) so that the steady sound of a held C3 has the same spectrum (1/3-octave bands) as the app's C pad;
the attack and the width (chorus) follow what was measured in the recording. The pads of the app play the root with its fifth and octave:
here the keyboard plays the notes, so a chord on the keys gives the same colour."""
from gen_fmini_presets import o, osc_off, co

# name (<= 12 characters), the app's pad it follows, and the patch (the keyword arguments of Bank.add)
PADS = [
    ("FOUNDATION", "base", dict(osc=(o("8", "PN", 100, 0), o("4", "PN", 70, 12), o("2", "SAW", 70, -4)),
        cutoff=534, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(360, 800, 127, 1500),
        send=(0, 100, 0, 60), rv=("PLATE", 115, 60), ch=("STEREO", 70, 0.3))),
    ("EMBRACE", "abba", dict(osc=(o("8", "PN", 127, 0), osc_off(), o("2", "PN", 70, 0)),
        cutoff=2420, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(1614, 800, 127, 1500),
        send=(0, 100, 0, 110), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
    ("REWIND", "reverse", dict(osc=(o("8", "PN", 127, 0), o("16", "PN", 80, 7), o("2", "SAW", 70, 7)),
        cutoff=792, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(400, 800, 127, 3000), vib=50, mflt=True, lfo=(0.25, "SIN", 0, "OFF"), noise=15, pink=True,
        send=(0, 100, 0, 95), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
    ("SYNTH GLOW", "synth", dict(osc=(o("8", "PN", 127, 0), o("8", "TRI", 50, -4), o("8", "PW", 100, 4)),
        cutoff=2208, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(2276, 800, 127, 1500), noise=8, pink=True,
        send=(0, 100, 0, 60), rv=("PLATE", 115, 60), ch=("STEREO", 70, 0.3))),
    ("RADIANCE", "agape-efx", dict(osc=(o("8", "PN", 100, 0), o("2", "PN", 70, 4), o("16", "PN", 80, -7)),
        cutoff=19331, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(1920, 800, 127, 3000),
        send=(0, 100, 0, 95), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
    ("ANALOG SOFT", "analog-2", dict(osc=(o("8", "PN", 127, 0), o("2", "SQR", 70, -7), o("4", "SIN", 70, -4)),
        cutoff=1631, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(556, 800, 127, 1500), noise=15, pink=False,
        send=(0, 40, 0, 60), rv=("PLATE", 115, 60), ch=("STEREO", 70, 0.3))),
    ("ANALOG DEEP", "analog", dict(osc=(o("8", "TRI", 100, 0), o("4", "SIN", 70, 4), o("8", "PN", 80, -12)),
        cutoff=741, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(360, 800, 127, 1500),
        send=(0, 100, 0, 60), rv=("PLATE", 115, 60), ch=("STEREO", 70, 0.3))),
    ("HORIZON EFX", "atmospheric-efx", dict(osc=(o("8", "PN", 100, 0), o("8", "PN", 100, 0), o("2", "TRI", 70, 0)),
        cutoff=1254, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(360, 800, 127, 3000), vib=50, mflt=True, lfo=(0.25, "SIN", 0, "OFF"),
        send=(0, 40, 0, 95), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
    ("ABYSS", "dark", dict(osc=(o("8", "PN", 127, 0), o("2", "SQR", 70, -7), o("4", "SIN", 70, -4)),
        cutoff=824, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(80, 800, 127, 3000), vib=20, mflt=True, lfo=(0.25, "SIN", 0, "OFF"), noise=15, pink=False,
        send=(0, 40, 0, 95), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
    ("GLORY EFX", "epic-efx", dict(osc=(o("8", "SAW", 100, 0), o("8", "SAW", 80, -12), o("4", "PN", 70, -12)),
        cutoff=20000, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(833, 800, 127, 3000),
        send=(0, 100, 0, 95), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
    ("PRISM", "glacial", dict(osc=(o("8", "TRI", 100, 0), o("4", "SIN", 70, 4), o("8", "PN", 80, -12)),
        cutoff=20000, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(1024, 800, 127, 3000),
        send=(0, 100, 0, 110), rv=("CLOUD", 115, 60), ch=("STEREO", 70, 0.3))),
    ("VEIL EFX", "haze-efx", dict(osc=(o("8", "PN", 100, 0), o("4", "PN", 70, 12), o("2", "SAW", 70, -4)),
        cutoff=2122, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(320, 800, 127, 3000), vib=127, mflt=True, lfo=(0.25, "SIN", 0, "OFF"),
        send=(0, 100, 0, 95), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
    ("PAD BREATHE", "heavens", dict(osc=(o("8", "PN", 127, 0), o("4", "TRI", 70, -7), o("2", "TRI", 70, -7)),
        cutoff=1742, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(80, 800, 127, 3000),
        send=(0, 100, 0, 110), rv=("CLOUD", 115, 60), ch=("STEREO", 70, 0.3))),
    ("GALE EFX", "pad-wind-efx", dict(osc=(o("8", "PN", 127, 0), o("8", "SIN", 50, -7), o("4", "SIN", 70, -7)),
        cutoff=2266, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(720, 800, 127, 3000),
        send=(0, 40, 0, 95), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
    ("WORSHIP SHM", "shimmer-worship-efx", dict(osc=(o("8", "SAW", 127, 0), o("8", "SIN", 100, 0), o("4", "SIN", 50, 7)),
        cutoff=10698, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(2276, 800, 127, 3000), noise=15, pink=True,
        send=(0, 100, 0, 110), rv=("CLOUD", 115, 60), ch=("STEREO", 70, 0.3))),
    ("SHIMMER CLS", "shimmer", dict(osc=(o("8", "PN", 100, 0), o("4", "PN", 70, 12), o("2", "SAW", 70, -4)),
        cutoff=1100, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(400, 800, 127, 3000),
        send=(0, 100, 0, 110), rv=("CLOUD", 115, 60), ch=("STEREO", 70, 0.3))),
    ("SHIMMER SFT", "shimmer-2", dict(osc=(o("8", "PN", 127, 0), o("16", "PN", 80, 7), o("2", "SAW", 70, 7)),
        cutoff=1528, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(1024, 800, 127, 3000), noise=15, pink=True,
        send=(0, 100, 0, 110), rv=("CLOUD", 115, 60), ch=("STEREO", 70, 0.3))),
    ("ARREBOL", "sky-bright", dict(osc=(o("8", "PN", 100, 0), o("8", "PN", 100, 0), o("2", "TRI", 70, 0)),
        cutoff=20000, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(1876, 800, 127, 3000),
        send=(0, 40, 0, 110), rv=("CLOUD", 115, 60), ch=("STEREO", 70, 0.3))),
    ("WORSHIP STD", "worship-pad", dict(osc=(o("8", "SAW", 127, 0), o("8", "SIN", 100, 0), o("4", "SIN", 50, 7)),
        cutoff=2873, emph=0.0, cntr=0, kbd=100, fenv=(0, 100, 127), env=(2777, 800, 127, 1500), noise=15, pink=True,
        send=(0, 100, 0, 110), rv=("HALL", 115, 60), ch=("STEREO", 70, 0.3))),
]


def pad_bank(b):
    for name, src, kw in PADS:
        kw = dict(kw)
        osc = kw.pop("osc")
        b.add(name, "pad", osc, poly=True, **kw)
