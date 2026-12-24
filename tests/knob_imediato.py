# AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
# Knob girado no controlador muda o som na hora, mesmo sem quadro de tela (janela minimizada); o desenho vem depois.
from playwright.sync_api import sync_playwright
URL='http://localhost:8765/index.html'
INIT="""
  try{ localStorage.setItem('aura_cc_map_v1', JSON.stringify({'74':'vol'})); }catch(e){}
  window.__sets=[]; const o=AudioParam.prototype.setTargetAtTime;
  AudioParam.prototype.setTargetAtTime=function(v,t,c){ window.__sets.push(v); return o.call(this,v,t,c); };
  const inp={name:'SMK-25 USB',onmidimessage:null}; window.__inp=inp;
  navigator.requestMIDIAccess=async()=>({inputs:new Map([['1',inp]]),outputs:new Map(),onstatechange:null});
"""
ruins=[]
def conf(c,m):
    print(('ok   ' if c else 'ERRO ')+m)
    if not c: ruins.append(m)
with sync_playwright() as p:
    b=p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg=b.new_page(viewport={'width':1280,'height':800}); errs=[]; pg.on('pageerror',lambda e:errs.append(str(e)))
    pg.add_init_script(INIT); pg.goto(URL); pg.wait_for_timeout(600); pg.mouse.click(640,60); pg.wait_for_timeout(900)
    antes=pg.inner_text('.kn:has(#sec_out) output, #sec_out .kn output') if False else None
    # "minimiza": nenhum quadro de tela acontece
    pg.evaluate("window.__rafOrig=window.requestAnimationFrame; window.requestAnimationFrame=()=>0; window.__sets.length=0")
    pg.evaluate("window.__inp.onmidimessage({data:[0xB0,74,0]})")
    conf(0 in pg.evaluate('window.__sets'),'volume vai a 0 na hora, sem esperar quadro de tela')
    pg.evaluate("window.__sets.length=0; window.__inp.onmidimessage({data:[0xB0,74,40]}); window.__inp.onmidimessage({data:[0xB0,74,80]})")
    pg.wait_for_timeout(30)
    vals=pg.evaluate('window.__sets'); alvo=round(3*80/127,4)
    conf(any(abs(v-alvo)<0.02 for v in vals),f'rajada de mensagens: o último valor chega ao som em poucos ms ({len(vals)} aplicações)')
    # a tela volta: o knob é redesenhado
    pg.evaluate("window.requestAnimationFrame=window.__rafOrig; window.__inp.onmidimessage({data:[0xB0,74,127]})"); pg.wait_for_timeout(200)
    txt=pg.evaluate("[...document.querySelectorAll('.kn')].map(k=>k.querySelector('label').textContent+'='+k.querySelector('output').textContent).find(t=>t.startsWith('VOLUME'))")
    conf(txt=='VOLUME=300%',f'knob na tela mostra o valor ao voltar ({txt})')
    pg.evaluate("window.__inp.onmidimessage({data:[0xE0,0,127]})"); pg.wait_for_timeout(100)
    conf(not errs,f'sem erros {errs}')
    b.close()
raise SystemExit(1 if ruins else 0)
