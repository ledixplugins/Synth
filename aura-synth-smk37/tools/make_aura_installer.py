#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Thiago R. Galvão (Ledix Plugins)
# AURA Synth for the SMK-37 Pro: one self-contained installer page, with the firmware inside, to open in
# Chrome or Edge with the keyboard on USB. Joins web/ledix-fonts.css (Archivo, JetBrains Mono: OFL-1.1), web/aura.css, web/ledix-logo.png, the Felucca updater (web/fm1pkg.js, web/fm1ota.js: GPL-3.0,
# Leo Kuroshita / Guilherme Ruppert), web/aura_link.js (finds the keyboard) and the licence text.
#   tools/make_aura_installer.py build/synth-smk37-X.Y.Z.fwsc X.Y.Z OUT.html
import base64, hashlib, html, re, sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]


def lib(name):
    s = (SRC / "web" / name).read_text(encoding="utf-8")
    s = re.sub(r"^import .*$", "", s, flags=re.M)
    return re.sub(r"^export (?=(const|function|async function|class) )", "", s, flags=re.M)


def main():
    if len(sys.argv) != 4:
        raise SystemExit("usage: tools/make_aura_installer.py PACKAGE.fwsc VERSION OUT.html")
    pkg, ver, out = Path(sys.argv[1]).read_bytes(), sys.argv[2], Path(sys.argv[3])
    page = (SRC / "web" / "instalar_aura.html").read_text(encoding="utf-8")
    subs = {
        "/*@@CSS@@*/": (SRC / "web/ledix-fonts.css").read_text(encoding="utf-8") + (SRC / "web/aura.css").read_text(encoding="utf-8"),
        "/*@@LOGO@@*/": "data:image/png;base64," + base64.b64encode((SRC / "web/ledix-logo.png").read_bytes()).decode(),
        "/*@@LIBS@@*/": "\n".join(lib(n) for n in ("fm1pkg.js", "fm1ota.js", "aura_link.js")) + "\nconst sameKeyboard = sameModel;\n",
        "/*@@PKG@@*/": base64.b64encode(pkg).decode(),
        "/*@@SHA@@*/": hashlib.sha256(pkg).hexdigest(),
        "/*@@VER@@*/": ver,
        "/*@@GPL@@*/": html.escape((SRC / "LICENSE").read_text(encoding="utf-8")),
    }
    for k, v in subs.items():
        page = page.replace(k, v)
    left = re.findall(r"/\*@@\w+@@\*/", page)
    if left:
        raise SystemExit(f"make_aura_installer: left over {left}")
    out.write_text(page, encoding="utf-8")
    print(f"installer {out} ({len(page)} B)")


main()
