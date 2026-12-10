#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only (o código; as gravações da bateria são do AURA Pad, veja LICENSING.md)
# AURA Synth para o SMK-37: o banco DRUMS, o Worship Kit do AURA Pad. Cada peça é lida do repositório
# ledixplugins/pad, cortada num tempo curto (com o final em rampa), passada para mono 11,025 kHz com o ganho de cada
# peça do catálogo do AURA Pad ("g") e comprimida em IMA ADPCM (o mesmo formato do banco PADS) em
# firmware/src/aura_drums.h: cabe no espaço que sobrou do firmware.
#   tools/gen_drums.py CAMINHO/DO/REPOSITORIO/pad
# © 2026 Thiago R. Galvão (Ledix Plugins).
import json
import subprocess
import sys
from pathlib import Path

import numpy as np

from gen_pads import BLOCK, adpcm_block

SRC = Path(__file__).resolve().parents[1]
SR = 11025
# (id no catálogo do AURA Pad, nome na tela, segundos que ficam)
KIT = [("kick-kit-3", "KICK", 0.45), ("snare-kit-3", "SNARE", 0.45), ("hihat-kit-3", "HI-HAT", 0.18),
       ("hihat-open-kit-3", "HI-HAT OPEN", 0.5), ("tom-1-kit-3", "TOM 1", 0.5), ("tom-2-kit-3", "TOM 2", 0.5),
       ("tom-3-kit-3", "TOM 3", 0.55), ("crash-kit-3", "CRASH", 1.4)]


def decode(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(SR), "-f", "s16le", "-"],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768


def main():
    pad = Path(sys.argv[1] if len(sys.argv) > 1 else "/tmp/pad")
    by = {d["id"]: d for d in json.loads((pad / "catalog.json").read_text())["drums"]}
    rev = subprocess.run(["git", "-C", str(pad), "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    data, offs, nblk, names = bytearray(), [], [], []
    for pid, name, secs in KIT:
        d = by[pid]
        x = decode(pad / d["file"]) * d["g"]
        nz = np.nonzero(np.abs(x) > 0.003)[0]
        x = x[nz[0] if len(nz) else 0:]                     # sem silêncio no começo: bate na hora
        n = min(len(x), int(secs * SR))
        x = x[:n].copy()
        tail = int(n * 0.35)                                 # o final desce em rampa, sem estalo
        x[n - tail:] *= np.linspace(1, 0, tail) ** 2
        peak = np.max(np.abs(x))
        if peak > 0.97:
            x *= 0.97 / peak
        blocks = (n + BLOCK - 1) // BLOCK
        y = np.zeros(blocks * BLOCK)
        y[:n] = x
        y = np.round(y * 32767).astype(np.int32)
        offs.append(len(data))
        nblk.append(blocks)
        for b in range(blocks):
            data += adpcm_block(y[b * BLOCK:(b + 1) * BLOCK])
        names.append(name)
        print(f"  {name:<12} {n / SR:.2f} s  pico {peak:.2f}")
    L = ["/* SPDX-License-Identifier: LicenseRef-AURA-Pad (as gravações; veja LICENSING.md) */",
         f"/* GERADO por smk37/tools/gen_drums.py a partir do AURA Pad (ledixplugins/pad {rev[:12]}): não edite à mão.",
         " * Gravações do AURA Pad © 2026 Thiago R. Galvão (Ledix Plugins), todos os direitos reservados. */",
         "#pragma once",
         f"#define AURA_NDRUMS {len(KIT)}", f"#define AURA_DRUM_SR {SR}",
         "static const char *const AURA_DRUM_NAMES[AURA_NDRUMS] = {" + ", ".join(f'"{n}"' for n in names) + "};",
         "static const uint32_t AURA_DRUM_OFF[AURA_NDRUMS] = {" + ", ".join(map(str, offs)) + "};",
         "static const uint16_t AURA_DRUM_NBLK[AURA_NDRUMS] = {" + ", ".join(map(str, nblk)) + "};",
         f"static const uint8_t AURA_DRUM_DATA[{len(data)}] = {{"]
    for i in range(0, len(data), 32):
        L.append("    " + ",".join(str(b) for b in data[i:i + 32]) + ",")
    L.append("};")
    (SRC / "firmware" / "src" / "aura_drums.h").write_text("\n".join(L) + "\n")
    print(f"gen_drums: Worship Kit, {len(KIT)} peças, {len(data)} B -> firmware/src/aura_drums.h")


if __name__ == "__main__":
    main()
