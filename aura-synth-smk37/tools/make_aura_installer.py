#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Thiago R. Galvão (Ledix Plugins)
# AURA Keys for the SMK-37 Pro: one self-contained installer page, with the firmware inside, to open in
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


def i18n_json():
    """the English dictionary for this page: {s: static texts, p: [[PT regex, EN], ...]}"""
    import json
    M, K = "SMK-37 Pro", "keyboard"
    sub = lambda t: t.replace("{MU}", M.upper()).replace("{M}", M).replace("{KU}", "KEYBOARD").replace("{K}", K)
    return json.dumps({"s": {k: sub(v) for k, v in EN_S.items()}, "p": [[a, sub(b)] for a, b in EN_P]}, ensure_ascii=False)


def main():
    args = sys.argv[1:]
    if len(args) != 3:
        raise SystemExit("usage: tools/make_aura_installer.py PACKAGE.fwsc VERSION OUT.html")
    pkg, ver, out = Path(args[0]).read_bytes(), args[1], Path(args[2])
    page = (SRC / "web" / "instalar_aura.html").read_text(encoding="utf-8")
    subs = {
        "/*@@CSS@@*/": (SRC / "web/ledix-fonts.css").read_text(encoding="utf-8") + (SRC / "web/aura.css").read_text(encoding="utf-8"),
        "/*@@LOGO@@*/": "data:image/png;base64," + base64.b64encode((SRC / "web/ledix-logo.png").read_bytes()).decode(),
        "/*@@LIBS@@*/": "\n".join(lib(n) for n in ("fm1pkg.js", "fm1ota.js", "aura_link.js")) + "\nconst sameKeyboard = sameModel;\n",
        "/*@@PKG@@*/": base64.b64encode(pkg).decode(),
        "/*@@SHA@@*/": hashlib.sha256(pkg).hexdigest(),
        "/*@@VER@@*/": ver,
        "/*@@I18N@@*/": i18n_json(),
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
