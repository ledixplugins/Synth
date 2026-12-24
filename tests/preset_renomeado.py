# AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
# CHURCH SYNTH BASS virou WORSHIP SYNTH BASS, e os presets do AURA Keys foram renomeados (PYT BASS virou POP BASS...):
# favoritos e setlist salvos com o nome antigo passam para o nome novo.
from playwright.sync_api import sync_playwright
INIT="""try{ if(!sessionStorage.getItem('ren')){ localStorage.clear();
  localStorage.setItem('aura_favs_v1',JSON.stringify(['CHURCH SYNTH BASS','DEEP SUB BASS','PYT BASS','HONEY BASS','SUBPADSYNTH']));
  localStorage.setItem('aura_setlist_v1',JSON.stringify(['I FEEL ARP','DEEP SUB BASS','CHURCH SYNTH BASS','BOOM 808','SUB DROP']));
  sessionStorage.setItem('ren','1'); } }catch(e){}"""
ruins=[]
def conf(ok,msg):
    print(('ok   ' if ok else 'ERRO ')+msg)
    if not ok: ruins.append(msg)
with sync_playwright() as p:
    b=p.chromium.launch(); pg=b.new_page(viewport={'width':1280,'height':800}); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e))); pg.add_init_script(INIT)
    pg.goto('http://localhost:8765/index.html'); pg.wait_for_timeout(800)
    fav=pg.evaluate("JSON.parse(localStorage.getItem('aura_favs_v1'))"); sl=pg.evaluate("JSON.parse(localStorage.getItem('aura_setlist_v1'))")
    conf(fav==['WORSHIP SYNTH BASS','DEEP SUB BASS','POP BASS','AMBER BASS','ATMO PAD'],f'favoritos migrados {fav}')
    conf(sl==['DISCO ARP','DEEP SUB BASS','WORSHIP SYNTH BASS','808 BOOM','SHEEP SUB'],f'setlist migrada {sl}')
    pg.click('.brand'); pg.wait_for_timeout(500)
    t=pg.inner_text('#oBig'); conf(t.startswith('01') and 'WORSHIP SUB' in t, f'preset nº 1 é o WORSHIP SUB do AURA Keys ({t})')
    conf(not errs, f'sem erros na página {errs}')
    b.close()
raise SystemExit(1 if ruins else 0)
