#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# AURA Synth para o SMK-37: monta a página de instalação de um arquivo só (web/instalar.html), com o pacote .fwsc
# dentro dela, para abrir no Chrome com o teclado ligado por USB. © 2026 Thiago R. Galvão (Ledix Plugins).
#   tools/make_installer.py build/aura-X.Y.fwsc X.Y build/Instalar-AURA-Synth-SMK37.html
import base64
import hashlib
import re
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]


def lib(name):
    """um módulo do instalador do Felucca sem os export: tudo vai num <script type=module> só"""
    s = (SRC / "web" / name).read_text(encoding="utf-8")
    s = re.sub(r"^import .*$", "", s, flags=re.M)
    s = re.sub(r"^export (?=(const|function|async function|class) )", "", s, flags=re.M)
    return s


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    pkg, ver, out = Path(sys.argv[1]).read_bytes(), sys.argv[2], Path(sys.argv[3])
    page = (SRC / "web" / "instalar.html").read_text(encoding="utf-8")
    libs = lib("fm1pkg.js") + "\n" + lib("fm1ota.js")
    for k, v in {"/*@@LIBS@@*/": libs, "/*@@PKG@@*/": base64.b64encode(pkg).decode(),
                 "/*@@SHA@@*/": hashlib.sha256(pkg).hexdigest(), "/*@@VER@@*/": ver}.items():
        if page.count(k) != 1:
            raise SystemExit(f"make_installer: {k} não aparece uma vez em web/instalar.html")
        page = page.replace(k, v)
    out.write_text(page, encoding="utf-8")
    print(f"make_installer: {out} ({len(page)} B, pacote {len(pkg)} B)")


main()
