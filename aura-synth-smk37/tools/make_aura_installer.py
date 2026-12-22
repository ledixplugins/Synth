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
                       '<i aria-hidden="true"></i><span data-i="brand">AURA Keys Instalador</span></span>'
                       '<a class="ldl" id="dl" href="#" download="AURA-Keys-FM-1.fwsc" data-i="dl">Baixar firmware</a></nav>') + page[b:]
    page = must(page, '<title>AURA Keys para o SMK-37 Pro · Instalador</title>', '<title>AURA Keys para o FM-1 · Instalador</title>')
    page = must(page, 'Instalador do firmware AURA Keys para o M-Vave SMK-37 Pro.', 'Instalador do firmware AURA Keys para o M-Vave FM-1.')
    page = must(page, 'Gerado por smk37/tools/make_aura_installer.py', 'Gerado por tools/make_aura_installer.py --board fm1')
    # the identity: the FM-1's packages are FM-1_9XY
    page = must(page, r'/^SMK-37 Pro_9\d\d$/', r'/^FM-1_9\d\d$/', 2)
    page = must(page, 'const MODEL = "SMK-37 Pro";', 'const MODEL = "FM-1";')
    page = must(page, 'a.download = "AURA-SMK37-registro.txt"', 'a.download = "AURA-FM1-registro.txt"')
    # what the FM-1 owner needs to know about going back and about this build
    page = must(page, '<p class="note" data-i="note_back">Para voltar ao som de fábrica, use o atualizador oficial da M-Vave (M-UPGRADE) com o arquivo do SMK-37 Pro do site da M-Vave.</p>',
                '<p class="note" data-i="note_back">Para voltar ao firmware de fábrica, use o atualizador oficial da M-Vave com o arquivo do FM-1 (FM-1.fwsc), que vem do site da M-Vave.</p>')
    page = must(page, '<p class="note" data-i="note_prev"><b>Vindo de outro firmware?</b> Os presets salvos no teclado e o ajuste dos knobs voltam ao padrão do AURA Keys. Antes de instalar, faça backup dos seus presets no editor do firmware que está no teclado. Atualizar de uma versão do AURA Keys para outra mantém os seus presets.</p>',
                '<p class="note" data-i="note_prev"><b>Vindo de outro firmware?</b> O que está salvo no FM-1 pode não ser aproveitado pelo AURA Keys. Antes de instalar, anote ou faça backup dos seus sons no editor do firmware que está no FM-1.</p>')
    page = must(page, '<span data-i="ok1">Sei como voltar: o atualizador da M-Vave instala o firmware de fábrica, e segurar <b>OCTAVE −</b> ao ligar abre o modo de resgate por USB.</span>',
                '<span data-i="ok1">Sei como voltar: o atualizador oficial da M-Vave instala o firmware de fábrica do FM-1. Se o FM-1 não ligar mais, a recuperação usa o <a href="https://github.com/kurogedelic/FM-1-transporter" target="_blank" rel="noopener">FM-1-transporter</a>.</span>')
    page = must(page, '<span data-i="ok2">Entendo que instalar firmware alternativo é por minha conta e risco, e que conferir o pacote não garante que tudo vai funcionar.</span>',
                '<span data-i="ok2">Entendo que instalar firmware alternativo é por minha conta e risco, que conferir o pacote não garante que tudo vai funcionar e que esta versão para o FM-1 ainda não foi testada em um FM-1 de verdade.</span>')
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
                       '<i aria-hidden="true"></i><span data-i="brand">AURA Keys Instalador</span></span>'
                       '<a class="ldl" id="dl" href="#" download="AURA-Keys-' + MODELS[model][0].replace(" ", "-") + '.fwsc" data-i="dl">Baixar firmware</a></nav>') + page[b:]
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


# ---- English (the flag switch): static texts by data-i, dynamic messages by pattern; {M} model, {MU} model in capitals, {K} keyboard
EN_S = {
    "brand": "AURA Keys Installer", "back": "Back", "dl": "Download firmware", "kick": "Firmware · M-Vave {M}",
    "h1": "<span>AURA Keys</span> Installer",
    "lead": "Three steps, about 2 minutes. Use Chrome or Edge on a computer, with the {K} connected by USB cable.",
    "s1t": "Connection", "s1e": "the {M} over the USB cable",
    "note1": "Use Google Chrome or Edge on a computer. Connect the {K} with a USB data cable (Bluetooth cannot install) and close DAWs and the M-Vave updater.",
    "find": "Connect to the {K}", "dev0": "No {K} connected.", "s2t": "Firmware", "inc": "(included in this page ·",
    "other": "Another .fwsc file", "other_m": "(the AURA Keys firmware for the {M})", "choose": "Choose file", "fw0": "No file chosen.",
    "note_back": "To go back to the factory sound, use the official M-Vave updater (M-UPGRADE) with the {M} file from the M-Vave site.",
    "note_prev": "<b>Coming from another firmware?</b> The presets saved in the {K} and the knob settings go back to the AURA Keys defaults. Before installing, back up your presets in the editor of the firmware that is on the {K}. Updating from one AURA Keys version to another keeps your presets.",
    "s3t": "Install",
    "ok1": "I know how to go back: the M-Vave updater installs the factory firmware, and holding <b>OCTAVE −</b> while powering on opens the USB rescue mode.",
    "ok2": "I understand that installing alternative firmware is at my own risk, and that checking the package does not guarantee everything will work.",
    "install": "Install firmware", "resume": "Finish interrupted installation",
    "ph_start": "CHECK", "ph_loader": "WRITE MODE", "ph_write": "WRITE", "ph_reboot": "RESTART", "ph_done": "DONE",
    "note_wr": "While writing, do not turn off the {K}, do not unplug the cable and do not close this page (about 2 minutes).",
    "first_s": "First time? Step by step",
    "first": "<li>Open this page in Google Chrome or Edge, on a computer (it does not work on a phone).</li><li>Connect the {K} to the computer with a USB data cable and close music programs and the M-Vave updater.</li><li>Click Connect to the {K} and, if the browser asks, click Allow.</li><li>Tick the two boxes, click Install firmware and wait about 2 minutes without touching the cable.</li><li>When DONE appears, the {K} restarts by itself with AURA Keys.</li>",
    "logsum": "Technical log", "savelog": "Save log", "foot": "© 2026 Ledix Plugins, by Thiago R. Galvão.",
    "cnt": "This page counts visits and installations anonymously, with no cookies.",
    "fb_t": "Did it work? Tell us how it went", "fb_p": "Your answer is anonymous and helps improve AURA Keys. To tell us more, write to us.",
    "fb_yes": "It worked", "fb_no": "I had a problem", "fb_mail": "Write to us",
}
EN_S_FM1 = {
    "note_back": "To go back to the factory firmware, use the official M-Vave updater with the FM-1 file (FM-1.fwsc), which comes from the M-Vave site.",
    "note_prev": "<b>Coming from another firmware?</b> What is saved on the FM-1 may not carry over to AURA Keys. Before installing, write down or back up your sounds in the editor of the firmware that is on the FM-1.",
    "ok1": 'I know how to go back: the official M-Vave updater installs the FM-1 factory firmware. If the FM-1 no longer turns on, recovery uses the <a href="https://github.com/kurogedelic/FM-1-transporter" target="_blank" rel="noopener">FM-1-transporter</a>.',
    "ok2": "I understand that installing alternative firmware is at my own risk, that checking the package does not guarantee everything will work, and that this FM-1 version has not been tested on a real FM-1 yet.",
}
# (PT regex written for the SMK-37 Pro page, EN with {1} {2} for the groups, which are translated in turn)
EN_P = [
    (r"Obrigado! Se puder, grave um vídeo tocando e marque @ledixplugins no Instagram\.", "Thank you! If you can, record a video playing it and tag @ledixplugins on Instagram."),
    (r"Obrigado por avisar\. Clique em Escrever e conte o que aconteceu, para a gente ajudar\.", "Thank you for telling us. Click Write to us and say what happened, so we can help."),
    (r"Procurando…", "Searching…"),
    (r"Não achei o SMK-37\. Confira o cabo USB, ligue o teclado e feche outros programas de música\.", "Could not find the {M}. Check the USB cable, turn the {K} on and close other music programs."),
    (r"AURA KEYS · NENHUM TECLADO CONECTADO", "AURA KEYS · NO {KU} CONNECTED"),
    (r"Este aparelho é (.+): este firmware é só para o SMK-37 Pro\.", "This device is {1}: this firmware is only for the {M}."),
    (r"O teclado está no meio de uma instalação interrompida: clique em Terminar instalação interrompida\.", "The {K} is in the middle of an interrupted installation: click Finish interrupted installation."),
    (r"O teclado está no modo de atualização de outro firmware \((.+)\)\. Desligue, ligue e tente de novo\.", "The {K} is in another firmware's update mode ({1}). Turn it off, on again and retry."),
    (r"Conectado\. Este firmware já está instalado \((.+)\): instalar de novo atualiza\.", "Connected. This firmware is already installed ({1}): installing again updates it."),
    (r"Conectado no modo de resgate\. Pode instalar\.", "Connected in rescue mode. You can install."),
    (r"Conectado\. O teclado está com o firmware de fábrica da M-Vave \((.+)\)\.", "Connected. The {K} has the M-Vave factory firmware ({1})."),
    (r"Conectado: (.+)\.", "Connected: {1}."),
    (r"SMK-37 PRO CONECTADO", "{MU} CONNECTED"), (r"INSTALADOR · SMK-37 PRO", "INSTALLER · {MU}"),
    (r"ALGO DEU ERRADO", "SOMETHING WENT WRONG"),
    (r"Não achei o teclado\. Confira o cabo e tente de novo\.", "Could not find the {K}. Check the cable and try again."),
    (r"Este firmware é só para o SMK-37 Pro\.", "This firmware is only for the {M}."),
    (r"O teclado parou de responder antes de gravar: nada foi mudado\. Desligue, ligue e tente de novo\.", "The {K} stopped responding before writing: nothing was changed. Turn it off, on again and retry."),
    (r"A conexão caiu\. Reconecte o cabo; se o teclado ficou no modo de gravação, conecte de novo e clique em Terminar instalação interrompida\.", "The connection dropped. Reconnect the cable; if the {K} stayed in write mode, connect again and click Finish interrupted installation."),
    (r"O modo de gravação não apareceu\. Reconecte o cabo e clique em Instalar de novo\.", "Write mode did not appear. Reconnect the cable and click Install again."),
    (r"O teclado não voltou sozinho: desligue e ligue de novo\.", "The {K} did not come back by itself: turn it off and on again."),
    (r"Gravou, mas o teclado informa outro firmware: (.*)", "Written, but the {K} reports another firmware: {1}"),
    (r"a página está corrompida \(a impressão digital do firmware não confere\): baixe de novo", "the page is corrupted (the firmware fingerprint does not match): download it again"),
    (r"pacote inesperado: (.+)", "unexpected package: {1}"),
    (r"Conferindo o pacote no teclado…", "Checking the package on the {K}…"), (r"INSTALANDO", "INSTALLING"), (r"CONFERINDO O PACOTE", "CHECKING THE PACKAGE"),
    (r"Reiniciando no modo de gravação…", "Restarting in write mode…"), (r"MODO DE GRAVAÇÃO", "WRITE MODE"),
    (r"Gravando… (\d+)% \(não desconecte\)", "Writing… {1}% (do not unplug)"), (r"GRAVANDO (\d+)%", "WRITING {1}%"), (r"NÃO DESCONECTE O CABO", "DO NOT UNPLUG THE CABLE"),
    (r"Reiniciando com o firmware novo…", "Restarting with the new firmware…"), (r"REINICIANDO", "RESTARTING"),
    (r"Pronto! Instalado: (.+)\.", "Done! Installed: {1}."), (r"INSTALADO", "INSTALLED"),
    (r"este arquivo é para (.+), não para o SMK-37 Pro", "this file is for {1}, not for the {M}"),
    (r"é o firmware de fábrica: use o atualizador oficial da M-Vave para ele", "this is the factory firmware: use the official M-Vave updater for it"),
    (r"Não dá para usar: (.+)", "Cannot use this file: {1}"),
    (r"(.+) · (.+) · conferido", "{1} · {2} · checked"),
    (r"Nenhum arquivo escolhido\.", "No file chosen."),
    (r"Instalar (.+) no SMK-37 Pro\?", "Install {1} on the {M}?"),
    (r"O teclado não está pronto: veja a mensagem do passo 1\.", "The {K} is not ready: see the message in step 1."),
    (r"Não deu para terminar: desligue e ligue o teclado e clique em Instalar\.", "Could not finish: turn the {K} off and on and click Install."),
    (r"Este navegador não tem MIDI \(Safari e Firefox não instalam firmware\): abra esta página no Google Chrome ou no Edge, no computador\.", "This browser has no MIDI (Safari and Firefox cannot install firmware): open this page in Google Chrome or Edge, on a computer."),
    (r"este navegador não tem MIDI: use o Google Chrome ou o Edge", "this browser has no MIDI: use Google Chrome or Edge"),
    (r"o navegador não deu permissão de MIDI: clique em Permitir quando ele perguntar", "the browser did not give MIDI permission: click Allow when it asks"),
    (r"o teclado não respondeu \(o AURA está instalado e ligado\?\)", "the {K} did not respond (is AURA installed and on?)"),
]
FM1_PAIRS = (("SMK-37 PRO CONECTADO", "FM-1 CONECTADO"), ("INSTALADOR · SMK-37 PRO", "INSTALADOR · FM-1"), ("Não achei o SMK-37.", "Não achei o FM-1."),
             ("só para o SMK-37 Pro", "só para o FM-1"), ("não para o SMK-37 Pro", "não para o FM-1"), ("no SMK-37 Pro?", "no FM-1?"),
             ("para o SMK-37 Pro", "para o FM-1"), ("NENHUM TECLADO CONECTADO", "NENHUM FM-1 CONECTADO"), ("Nenhum teclado conectado", "Nenhum FM-1 conectado"),
             ("o teclado", "o FM-1"), ("O teclado", "O FM-1"), ("do teclado", "do FM-1"), ("no teclado", "no FM-1"), ("ao teclado", "ao FM-1"), ("um teclado", "um FM-1"), ("teclado", "FM-1"))


def i18n_json(fm1, model):
    """the English dictionary for this page: {s: static texts, p: [[PT regex, EN], ...]}"""
    import json
    M = "FM-1" if fm1 else (MODELS[model][0] if model else "SMK-37 Pro")
    K = "FM-1" if fm1 else "keyboard"
    sub = lambda t: t.replace("{MU}", M.upper()).replace("{M}", M).replace("{KU}", "FM-1" if fm1 else "KEYBOARD").replace("{K}", K)
    ptv = lambda r: _ptv(r, fm1, model)
    st = dict(EN_S)
    if fm1:
        st.update(EN_S_FM1)
    return json.dumps({"s": {k: sub(v) for k, v in st.items()}, "p": [[ptv(a), sub(b)] for a, b in EN_P]}, ensure_ascii=False)


def _ptv(r, fm1, model):
    if fm1:
        for a, b in FM1_PAIRS:
            r = r.replace(a, b)
    elif model:
        r = r.replace("SMK-37 PRO", MODELS[model][1]).replace("SMK-37 Pro", MODELS[model][0])
    return r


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
        "/*@@I18N@@*/": i18n_json(fm1, model),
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
