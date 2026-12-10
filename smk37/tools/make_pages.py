#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# AURA Synth para o SMK-37: monta as duas páginas de um arquivo só, com o firmware dentro, para abrir no Chrome com o
# teclado ligado por USB: o instalador (web/instalar.html) e o editor (web/editor.html). Junta o visual (web/aura.css),
# o atualizador do Felucca (web/fm1pkg.js, web/fm1ota.js), a conversa com o firmware (web/aura_link.js), os campos dos
# presets (web/aura_campos.json, de tools/gen_aura.js, no repositório do app), os nomes dos pads e o texto da GPL.
# © 2026 Thiago R. Galvão (Ledix Plugins).
#   tools/make_pages.py build/aura-X.Y-smk37.fwsc X.Y DIR
import base64
import hashlib
import html
import json
import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]


def lib(name):
    """um módulo sem os import/export: tudo vai num <script type=module> só"""
    s = (SRC / "web" / name).read_text(encoding="utf-8")
    s = re.sub(r"^import .*$", "", s, flags=re.M)
    return re.sub(r"^export (?=(const|function|async function|class) )", "", s, flags=re.M)


def main():
    if len(sys.argv) != 4:
        raise SystemExit("uso: tools/make_pages.py PACOTE.fwsc VERSAO PASTA")
    pkg, ver, out = Path(sys.argv[1]).read_bytes(), sys.argv[2], Path(sys.argv[3])
    ph = SRC / "firmware/src/aura_pads.h"           # (a versão livre não tem as gravações: sem pads)
    pads = re.search(r"AURA_PAD_NAMES\[AURA_NPADS\] = \{([^}]*)\}", ph.read_text()).group(1) if ph.exists() else ""
    common = {
        "/*@@CSS@@*/": (SRC / "web/aura.css").read_text(encoding="utf-8"),
        "/*@@LIBS@@*/": "\n".join(lib(n) for n in ("fm1pkg.js", "fm1ota.js", "aura_link.js")),
        "/*@@PKG@@*/": base64.b64encode(pkg).decode(),
        "/*@@SHA@@*/": hashlib.sha256(pkg).hexdigest(),
        "/*@@VER@@*/": ver,
        "/*@@GPL@@*/": html.escape((SRC / "LICENSE").read_text(encoding="utf-8")),
        "/*@@CAMPOS@@*/": (SRC / "web/aura_campos.json").read_text(encoding="utf-8").strip(),
        "/*@@PADS@@*/": json.dumps(re.findall(r'"([^"]*)"', pads)),
    }
    for src, dst in (("instalar.html", "Instalar-AURA-Synth-SMK37.html"), ("editor.html", "Editor-AURA-Synth-SMK37.html")):
        page = (SRC / "web" / src).read_text(encoding="utf-8")
        if not ph.exists():
            page = page.replace(" As gravações dos bancos PADS e DRUMS são do AURA Pad, todos os direitos reservados.", "")
        for k, v in common.items():
            if k in page:
                page = page.replace(k, v)
        left = re.findall(r"/\*@@\w+@@\*/", page)
        if left:
            raise SystemExit(f"make_pages: {src} ainda tem {left}")
        (out / dst).write_text(page, encoding="utf-8")
        print(f"make_pages: {out / dst} ({len(page)} B)")


main()
