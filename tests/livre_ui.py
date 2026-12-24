# AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
# Edição gratuita no app desktop (interface transformada por desktop/livre): nada de teste, chave, e-mail ou bloqueio.
import sys, json
from playwright.sync_api import sync_playwright
sys.path.insert(0, 'desktop/livre')
html = open('index.html', encoding='utf-8').read()
G = 'const D=window.auraDesktop; if(!D) return;           // app web: sem licenciamento'
L = 'const D=window.auraDesktop; window.__licReady=true; return;   // edição gratuita: sem licenciamento (nada de teste, chave ou e-mail)'
assert html.count(G) == 1; livre = html.replace(G, L)
def run():
    res = []
    def chk(n, c): res.append(bool(c)); print(('OK  ' if c else 'ERRO ') + n)
    with sync_playwright() as p:
        b = p.chromium.launch()
        for nome, corpo, esperado_lic in (('gratuita', livre, False), ('comercial (controle)', html, True)):
            pg = b.new_page(); erros = []; pg.on('pageerror', lambda e: erros.append(str(e)))
            pg.add_init_script("window.__store={};window.auraDesktop={deviceId:'D1',deviceName:'PC',version:'1.0.0',config:{api:'https://lic.test/v1/licenses',trialApi:''},store:{get:async k=>window.__store[k]||null,set:async(k,v)=>{window.__store[k]=v}},openExternal:u=>{window.__opened=u}};")
            pg.route('http://livre.test/index.html', lambda r, q=None, c=corpo: r.fulfill(status=200, content_type='text/html', body=c))
            pg.goto('http://livre.test/index.html'); pg.wait_for_function('window.__licReady', timeout=15000)
            tem_ov = pg.evaluate("!!document.getElementById('licOv')"); tem_lic = pg.evaluate('!!window.AuraLic')
            chk(nome + ': ' + ('tem licenciamento' if esperado_lic else 'sem licenciamento (sem tela, sem chip, sem AuraLic)'), (tem_ov and tem_lic) == esperado_lic and (tem_ov or tem_lic) == esperado_lic)
            if not esperado_lic:
                chk('gratuita: nenhum erro de script', not erros)
                chk('gratuita: nada bloqueia a tela', not pg.evaluate("[...document.querySelectorAll('body *')].some(e=>{const s=getComputedStyle(e);return s.position==='fixed'&&s.display!=='none'&&s.zIndex>=100000&&e.offsetWidth>600&&e.offsetHeight>400})"))
                chk('gratuita: exportar backup completo liberado', 'só com licença' not in pg.inner_text('body') and 'só os seus presets' not in pg.inner_text('body'))
            pg.close()
        b.close()
    sys.exit(0 if all(res) else 1)
run()
