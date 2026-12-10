#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only (o código; as gravações dos pads são do AURA Pad, veja LICENSING.md)
# AURA Synth para o SMK-37: o banco PADS. Lê as gravações do AURA Pad (repositório ledixplugins/pad, a nota Dó de
# cada pad), escolhe o trecho mais estável de cada uma, passa para mono 16 kHz e comprime em IMA ADPCM de 4 bits
# (blocos de 256 amostras), em firmware/src/aura_pads.h. No teclado, aura_pads_dsp.h toca esse trecho sem fim
# (grãos longos que se cruzam em pontos sorteados) e transpõe para o tom escolhido.
#   tools/gen_pads.py CAMINHO/DO/REPOSITORIO/pad
# Precisa de ffmpeg e numpy. © 2026 Thiago R. Galvão (Ledix Plugins).
import json
import subprocess
import sys
from pathlib import Path

import numpy as np

SRC = Path(__file__).resolve().parents[1]
SR = 16000
BLOCK = 256                                  # amostras por bloco; bloco = 4 bytes de cabeçalho + 128 de dados
NBLOCK = 227                                 # ~3,6 s por pad: 16 pads cabem no espaço livre do firmware
# os 16 do banco, na ordem dos pads (a família dá a cor): os 19 do AURA Pad menos Analog Soft, Shimmer Soft e Gale EFX
ORDER = ["abba", "worship-pad", "base", "synth", "analog", "glacial", "heavens", "shimmer-worship-efx", "shimmer",
         "sky-bright", "reverse", "agape-efx", "atmospheric-efx", "dark", "epic-efx", "haze-efx"]
FAMILY = {"Worship": 0, "Analog": 1, "Shimmer": 2, "Dark": 3}

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
        107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
        876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871,
        5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
        27086, 29794, 32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]


def adpcm_block(x):
    """256 amostras -> 132 bytes: preditor (int16), índice, 0, e 256 códigos de 4 bits (o mesmo decodificador do C)"""
    pred, idx = int(x[0]), 20
    out = bytearray(pred.to_bytes(2, "little", signed=True) + bytes([idx, 0]))
    codes = []
    for s in x:
        step = STEP[idx]
        d = int(s) - pred
        code = 0
        if d < 0:
            code, d = 8, -d
        diff = step >> 3
        if d >= step: code |= 4; d -= step; diff += step
        if d >= step >> 1: code |= 2; d -= step >> 1; diff += step >> 1
        if d >= step >> 2: code |= 1; diff += step >> 2
        pred = max(-32768, min(32767, pred - diff if code & 8 else pred + diff))
        idx = max(0, min(88, idx + IDX[code & 7]))
        codes.append(code)
    for i in range(0, BLOCK, 2):
        out.append(codes[i] | codes[i + 1] << 4)
    return bytes(out)


def decode(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(SR), "-f", "s16le", "-"],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768


def excerpt(x):
    """o trecho de NBLOCK*BLOCK amostras com o volume mais constante, entre 5 s e o fim menos 3 s"""
    n = NBLOCK * BLOCK
    win = SR // 10
    rms = np.sqrt(np.convolve(x * x, np.ones(win) / win, mode="valid"))
    best, start = None, 5 * SR
    for s in range(5 * SR, len(x) - n - 3 * SR, SR // 4):
        r = rms[s:s + n - win:win]
        score = np.std(np.log(r + 1e-6)) - 0.3 * np.log(np.mean(r) + 1e-6)
        if best is None or score < best:
            best, start = score, s
    y = x[start:start + n].copy()
    y *= 10 ** (-16 / 20) / np.sqrt(np.mean(y * y))            # -16 dBFS de média
    peak = np.max(np.abs(y))
    if peak > 0.95:
        y *= 0.95 / peak
    return np.round(y * 32767).astype(np.int32), start / SR


def main():
    pad = Path(sys.argv[1] if len(sys.argv) > 1 else "/tmp/pad")
    cat = {p["id"]: p for p in json.loads((pad / "catalog.json").read_text())["pads"]}
    rev = subprocess.run(["git", "-C", str(pad), "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    data, names, fams, offs = bytearray(), [], [], []
    for pid in ORDER:
        p = cat[pid]
        y, at = excerpt(decode(pad / p["files"]["C"]))
        offs.append(len(data))
        for b in range(NBLOCK):
            data += adpcm_block(y[b * BLOCK:(b + 1) * BLOCK])
        names.append(p["name"].upper())
        fams.append(FAMILY[p["category"]])
        print(f"  {p['name']:<22} {p['category']:<8} trecho em {at:.2f} s")
    L = ["/* SPDX-License-Identifier: LicenseRef-AURA-Pad (as gravações; veja LICENSING.md) */",
         f"/* GERADO por smk37/tools/gen_pads.py a partir do AURA Pad (ledixplugins/pad {rev[:12]}): não edite à mão.",
         " * Gravações do AURA Pad © 2026 Thiago R. Galvão (Ledix Plugins), todos os direitos reservados. */",
         "#pragma once",
         f"#define AURA_NPADS {len(ORDER)}", f"#define AURA_PAD_SR {SR}", f"#define AURA_PAD_BLOCK {BLOCK}",
         f"#define AURA_PAD_NBLOCK {NBLOCK}", f"#define AURA_PAD_BYTES {NBLOCK * (4 + BLOCK // 2)}",
         "static const char *const AURA_PAD_NAMES[AURA_NPADS] = {" + ", ".join(f'"{n}"' for n in names) + "};",
         "static const uint8_t AURA_PAD_FAM[AURA_NPADS] = {" + ", ".join(map(str, fams)) + "};   /* 0 worship 1 analog 2 shimmer 3 dark */",
         f"static const uint8_t AURA_PAD_DATA[{len(data)}] = {{"]
    for i in range(0, len(data), 32):
        L.append("    " + ",".join(str(b) for b in data[i:i + 32]) + ",")
    L.append("};")
    (SRC / "firmware" / "src" / "aura_pads.h").write_text("\n".join(L) + "\n")
    print(f"gen_pads: {len(ORDER)} pads, {len(data)} B -> firmware/src/aura_pads.h")


if __name__ == "__main__":
    main()
