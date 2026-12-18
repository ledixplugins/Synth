#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Thiago R. Galvão (Ledix Plugins)
# AURA Keys for the SMK-37 Pro: one self-contained installer page, with the firmware inside, to open in
# Chrome or Edge with the keyboard on USB. Joins web/ledix-fonts.css (Archivo, JetBrains Mono: OFL-1.1), web/aura.css, web/ledix-logo.png, the Felucca updater (web/fm1pkg.js, web/fm1ota.js: GPL-3.0,
# Leo Kuroshita / Guilherme Ruppert), web/aura_link.js (finds the keyboard) and the licence text.
#   tools/make_aura_installer.py build/synth-smk37-X.Y.Z.fwsc X.Y.Z OUT.html
#   tools/make_aura_installer.py build/synth-fm1-X.Y.Z.fwsc X.Y.Z OUT.html --board fm1    (the M-Vave FM-1: the same page, its words and
#   its identity (FM-1_9XY) changed, no links to the site; the SMK-37 page is not touched)
import base64, hashlib, html, re, sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]


def lib(name):
    s = (SRC / "web" / name).read_text(encoding="utf-8")
    s = re.sub(r"^import .*$", "", s, flags=re.M)
    return re.sub(r"^export (?=(const|function|async function|class) )", "", s, flags=re.M)


def must(page, old, new, count=1):
    n = page.count(old)
    if n != count:
        raise SystemExit(f"make_aura_installer (fm1): {n} x {old[:60]!r}, wanted {count}")
    return page.replace(old, new)


def to_fm1(page):
    """the SMK-37 page for the FM-1: its model, its identity, its words; the update protocol is the same (fm1ota.js)"""
    # the top bar: no links to the site (the page works on its own); the firmware downloads from this page
    a = page.index('<nav class="lnav"')
    b = page.index('</nav>', a) + len('</nav>')
    page = page[:a] + ('<nav class="lnav" aria-label="AURA Keys"><span class="lbrand"><img src="/*@@LOGO@@*/" width="46" height="24" alt=""><b>LEDIX</b>'
                       '<i aria-hidden="true"></i><span>AURA Keys Instalador</span></span>'
                       '<a class="ldl" id="dl" href="#" download="aura-keys-/*@@VER@@*/-fm1.fwsc">Baixar firmware</a></nav>') + page[b:]
    page = must(page, '<title>AURA Keys para o SMK-37 Pro · Instalador</title>', '<title>AURA Keys para o FM-1 · Instalador</title>')
    page = must(page, 'Instalador do firmware AURA Keys para o M-Vave SMK-37 Pro.', 'Instalador do firmware AURA Keys para o M-Vave FM-1.')
    page = must(page, 'Gerado por smk37/tools/make_aura_installer.py', 'Gerado por tools/make_aura_installer.py --board fm1')
    # the identity: the FM-1's packages are FM-1_9XY
    page = must(page, r'/^SMK-37 Pro_9\d\d$/', r'/^FM-1_9\d\d$/', 2)
    page = must(page, 'const MODEL = "SMK-37 Pro";', 'const MODEL = "FM-1";')
    page = must(page, 'a.download = "AURA-SMK37-registro.txt"', 'a.download = "AURA-FM1-registro.txt"')
    # what the FM-1 owner needs to know about going back and about this build
    page = must(page, '<p class="note">Para voltar ao som de fábrica, use o atualizador oficial da M-Vave (M-UPGRADE) com o arquivo do SMK-37 Pro do site da M-Vave.</p>',
                '<p class="note">Para voltar ao firmware de fábrica, use o atualizador oficial da M-Vave com o arquivo do FM-1 (FM-1.fwsc), que vem do site da M-Vave.</p>')
    page = must(page, '<p class="note"><b>Vindo de outro firmware?</b> Os presets salvos no teclado e o ajuste dos knobs voltam ao padrão do AURA Keys. Antes de instalar, faça backup dos seus presets no editor do firmware que está no teclado. Atualizar de uma versão do AURA Keys para outra mantém os seus presets.</p>',
                '<p class="note"><b>Vindo de outro firmware?</b> O que está salvo no FM-1 pode não ser aproveitado pelo AURA Keys. Antes de instalar, anote ou faça backup dos seus sons no editor do firmware que está no FM-1.</p>')
    page = must(page, '<span>Sei como voltar: o atualizador da M-Vave instala o firmware de fábrica, e segurar <b>OCTAVE −</b> ao ligar abre o modo de resgate por USB.</span>',
                '<span>Sei como voltar: o atualizador oficial da M-Vave instala o firmware de fábrica do FM-1. Se o FM-1 não ligar mais, a recuperação usa o <a href="https://github.com/kurogedelic/FM-1-transporter" target="_blank" rel="noopener">FM-1-transporter</a>.</span>')
    page = must(page, '<span>Entendo que instalar firmware alternativo é por minha conta e risco, e que conferir o pacote não garante que tudo vai funcionar.</span>',
                '<span>Entendo que instalar firmware alternativo é por minha conta e risco, que conferir o pacote não garante que tudo vai funcionar e que esta versão para o FM-1 ainda não foi testada em um FM-1 de verdade.</span>')
    page = must(page, 'Código-fonte: <a href="https://github.com/ledixplugins/Synth/tree/comercial/aura-synth-smk37">',
                'Código-fonte: <a href="https://github.com/ledixplugins/Synth/tree/comercial/aura-synth-smk37">')
    # the firmware's download from this very page
    page = must(page, 'loadAura().then(refresh, (e) => say("st", e.message, "bad"));',
                'loadAura().then(() => { $("dl").href = URL.createObjectURL(new Blob([Uint8Array.from(atob(PKG_B64), (c) => c.charCodeAt(0))], { type: "application/octet-stream" })); refresh(); }, (e) => say("st", e.message, "bad"));')
    # the words: the keyboard becomes the FM-1
    for old, new in (("SMK-37 PRO CONECTADO", "FM-1 CONECTADO"), ("INSTALADOR · SMK-37 PRO", "INSTALADOR · FM-1"), ("Firmware · M-Vave SMK-37 Pro", "Firmware · M-Vave FM-1"),
                     ("Não achei o SMK-37.", "Não achei o FM-1."), ("só para o SMK-37 Pro", "só para o FM-1"), ("não para o SMK-37 Pro", "não para o FM-1"),
                     ("no SMK-37 Pro?", "no FM-1?"), ("para o SMK-37 Pro", "para o FM-1"), ("o SMK-37 Pro pelo cabo USB", "o FM-1 pelo cabo USB")):
        if old not in page:
            raise SystemExit(f"make_aura_installer (fm1): {old!r} not found")
        page = page.replace(old, new)
    for old, new in (("NENHUM TECLADO CONECTADO", "NENHUM FM-1 CONECTADO"), ("Nenhum teclado conectado", "Nenhum FM-1 conectado"), ("Conectar ao teclado", "Conectar ao FM-1"),
                     ("o teclado", "o FM-1"), ("O teclado", "O FM-1"), ("do teclado", "do FM-1"), ("no teclado", "no FM-1"), ("ao teclado", "ao FM-1"), ("um teclado", "um FM-1"), ("teclado", "FM-1")):
        page = page.replace(old, new)
    left = [w for w in ("SMK", "teclado", "Teclado", "OCTAVE") if w in page.replace("/*@@LIBS@@*/", "")]
    if left:
        raise SystemExit(f"make_aura_installer (fm1): left over words {left}")
    return page


MODELS = {"elite": ("SMK-37 Elite", "SMK-37 ELITE"), "mke": ("MKE-P37", "MKE-P37")}


def to_model(page, model):
    """the SMK-37 Pro page for the Elite or the MKE-P37 (the same hardware under another name): its model, its identity;
    the firmware downloads from this page (these packages are not on the site)"""
    name, big = MODELS[model]
    a = page.index('<nav class="lnav"')
    b = page.index('</nav>', a) + len('</nav>')
    page = page[:a] + ('<nav class="lnav" aria-label="AURA Keys"><span class="lbrand"><img src="/*@@LOGO@@*/" width="46" height="24" alt=""><b>LEDIX</b>'
                       '<i aria-hidden="true"></i><span>AURA Keys Instalador</span></span>'
                       '<a class="ldl" id="dl" href="#" download="aura-keys-/*@@VER@@*/-' + model + '.fwsc">Baixar firmware</a></nav>') + page[b:]
    page = must(page, 'loadAura().then(refresh, (e) => say("st", e.message, "bad"));',
                'loadAura().then(() => { $("dl").href = URL.createObjectURL(new Blob([Uint8Array.from(atob(PKG_B64), (c) => c.charCodeAt(0))], { type: "application/octet-stream" })); refresh(); }, (e) => say("st", e.message, "bad"));')
    page = must(page, r'/^SMK-37 Pro_9\d\d$/', r'/^' + name + r'_9\d\d$/', 2)
    page = must(page, 'const MODEL = "SMK-37 Pro";', 'const MODEL = "' + name + '";')
    page = must(page, 'a.download = "AURA-SMK37-registro.txt"', 'a.download = "AURA-' + model.upper() + '-registro.txt"')
    page = must(page, 'Este aparelho é ${device.text}: este firmware é só para o SMK-37 Pro.', 'Este aparelho é ${device.text}: este firmware é só para o ' + name + '.')
    page = page.replace("SMK-37 PRO", big).replace("SMK-37 Pro", name)
    page = must(page, 'Código-fonte: <a href="https://github.com/ledixplugins/Synth/tree/comercial/aura-synth-smk37">',
                'Código-fonte: <a href="https://github.com/ledixplugins/Synth/tree/comercial/aura-synth-smk37">')
    return page


def main():
    args = sys.argv[1:]
    fm1, model = False, None
    if len(args) == 5 and args[3] == "--board" and args[4] in ("fm1", "smk37"):
        fm1, args = args[4] == "fm1", args[:3]
    elif len(args) == 5 and args[3] == "--model" and args[4] in MODELS:
        model, args = args[4], args[:3]
    if len(args) != 3:
        raise SystemExit("usage: tools/make_aura_installer.py PACKAGE.fwsc VERSION OUT.html [--board fm1|smk37 | --model elite|mke]")
    pkg, ver, out = Path(args[0]).read_bytes(), args[1], Path(args[2])
    page = (SRC / "web" / "instalar_aura.html").read_text(encoding="utf-8")
    if fm1:
        page = to_fm1(page)
    if model:
        page = to_model(page, model)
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
