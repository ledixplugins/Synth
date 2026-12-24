# AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
"""Um preset pode trazer os próprios efeitos.

Com os presets do AURA Keys (16/12/2026): o preset que pede chorus liga o chorus, o que pede distorção liga a
distorção, e o que não pede efeito nenhum desliga o que estava ligado.
"""
from playwright.sync_api import sync_playwright

with sync_playwright() as p:
    b = p.chromium.launch(); pg = b.new_page(viewport={'width': 1280, 'height': 800}); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.goto('http://localhost:8765/index.html'); pg.wait_for_timeout(900)

    nomes = pg.evaluate("window.__live.presets().map(p=>p.name)")
    usados = ['SILK SUB', 'GRIT BASS', 'CYNDEL SUB']
    faltando = [n for n in usados if n not in nomes]
    print('presets do AURA Keys presentes:', 'sim' if not faltando else 'FALHA ' + str(faltando))

    def fx(n):
        pg.evaluate(f"window.__live.carregar({nomes.index(n)})"); pg.wait_for_timeout(200)
        return pg.evaluate("({m:window.__fx.FX.m, d:window.__fx.FX.d})")

    f = fx('SILK SUB'); print('SILK SUB liga o chorus:', 'ok' if f['m'] == 1 else 'FALHA', f)
    f = fx('GRIT BASS'); print('GRIT BASS liga a distorção:', 'ok' if f['d'] == 1 and f['m'] == 0 else 'FALHA', f)
    f = fx('CYNDEL SUB'); print('CYNDEL SUB desliga os dois:', 'ok' if f == {'m': 0, 'd': 0} else 'FALHA', f)
    print('erros', errs)
    b.close()
