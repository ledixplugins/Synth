#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# AURA Synth para o SMK-37: monta o repositório da versão livre (sem as gravações dos bancos PADS e DRUMS, que não são
# GPL), o que vai para o The Firmware Hub. Copia esta pasta sem os dados das gravações nem as ferramentas que leem o app
# pago (tools/gen_aura.js, tests/aura_ref.js, aura_compare.js), põe na raiz o fmhub.json, a imagem do cartão, o
# README, as novidades e o workflow de hub/, e troca o topo do LICENSING.md.
# © 2026 Thiago R. Galvão (Ledix Plugins).
#   tools/export_livre.py PASTA_DO_REPOSITORIO
import shutil
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
FORA = {"firmware/src/aura_pads.h", "firmware/src/aura_drums.h", "firmware/src/aura_pads_dsp.h",
        "firmware/src/aura_drums_dsp.h", "tools/gen_pads.py", "tools/gen_drums.py", "tools/gen_aura.js",
        "tools/export_livre.py", "tests/aura_pads_test.c", "tests/aura_drums_test.c", "tests/aura_ref.js",
        "tests/aura_compare.js", "README.md", "NOVIDADES.md"}


def main():
    if len(sys.argv) != 2:
        raise SystemExit("uso: tools/export_livre.py PASTA")
    out = Path(sys.argv[1])
    for p in out.iterdir() if out.exists() else []:     # tudo menos o .git
        if p.name != ".git":
            shutil.rmtree(p) if p.is_dir() else p.unlink()
    out.mkdir(parents=True, exist_ok=True)
    for f in sorted(SRC.rglob("*")):
        r = f.relative_to(SRC).as_posix()
        if f.is_dir() or r in FORA or r.split("/")[0] in ("build", "hub") or "__pycache__" in r:
            continue
        (out / r).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(f, out / r)
    h = SRC / "hub"
    shutil.copy2(h / "fmhub.json", out / "fmhub.json")
    shutil.copy2(h / "README.md", out / "README.md")
    shutil.copy2(h / "NOVIDADES.md", out / "NOVIDADES.md")
    (out / "docs").mkdir(exist_ok=True)
    shutil.copy2(h / "card.png", out / "docs/card.png")
    (out / ".github/workflows").mkdir(parents=True, exist_ok=True)
    shutil.copy2(h / "build.yml", out / ".github/workflows/build.yml")
    lic = (SRC / "LICENSING.md").read_text(encoding="utf-8")
    a, b = lic.index("\n\n") + 2, lic.index("\n\n\nDinghy is free")
    (out / "LICENSING.md").write_text(lic[:a] + (h / "LICENSING-topo.md").read_text(encoding="utf-8").strip() + lic[b:],
                                      encoding="utf-8")
    for f in out.rglob("*"):                         # nada das gravações pode ter sobrado
        if f.is_file() and ".git" not in f.parts and f.suffix in (".h", ".c", ".py", ".js", ".html", ".md", ".json"):
            t = f.read_text(encoding="utf-8", errors="replace")
            if "AURA_PAD_DATA" in t or "AURA_DRUM_DATA" in t:
                raise SystemExit(f"export_livre: {f} ainda tem dados de gravação")
    print(f"export_livre: {out}")


main()
