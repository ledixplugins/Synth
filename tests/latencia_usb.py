# AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
# MIDI por cabo liga ao abrir (sem tocar na tela); no app instalado a 1ª nota do teclado já soa; buffer de áudio mínimo.
import json
from playwright.sync_api import sync_playwright
URL='http://localhost:8765/index.html'
MIDI="""
  window.__midiPedido=0; window.__latHint='nenhum';
  const AC0=window.AudioContext; window.AudioContext=function(o){ window.__latHint=o&&('latencyHint' in o)?o.latencyHint:'sem'; return new AC0(o); };
  window.AudioContext.prototype=AC0.prototype;
  const inp={name:'SMK-25 USB',onmidimessage:null}; window.__inp=inp;
  navigator.requestMIDIAccess=async()=>{ window.__midiPedido++; return {inputs:new Map([['1',inp]]),outputs:new Map(),onstatechange:null}; };
"""
DESK="""
  window.__store={};
  window.auraDesktop={deviceId:'DEV-1',deviceName:'MacBook',version:'1.3.3',config:{api:'https://lic.test/v1/licenses',trialApi:''},
    store:{get:async k=>window.__store[k]||null,set:async(k,v)=>{window.__store[k]=v}}, openExternal:u=>{}};
"""
ruins=[]
def conf(c,m):
    print(('ok   ' if c else 'ERRO ')+m)
    if not c: ruins.append(m)
with sync_playwright() as p:
    b=p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    # app instalado: abre e toca direto no teclado, sem encostar na tela (só existe na versão com licença, branch comercial)
    pg=b.new_page(viewport={'width':1280,'height':800}); errs=[]; pg.on('pageerror',lambda e:errs.append(str(e)))
    pg.add_init_script(MIDI+DESK); pg.goto(URL); pg.wait_for_timeout(600)
    app=pg.evaluate('!!window.AuraLic')
    if app: pg.wait_for_function('window.__licReady'); pg.wait_for_timeout(900)
    else: print('(versão web: parte do app instalado não se aplica)')
    if app:
        conf(pg.evaluate('window.__midiPedido')==1,'app: MIDI do sistema (cabo USB) liga sozinho ao abrir')
        conf(pg.evaluate('typeof window.__inp.onmidimessage')=='function','app: entrada do teclado por cabo já está ouvindo')
        conf(pg.evaluate('window.__latHint')==0,'app: áudio pede o menor buffer possível (latencyHint 0)')
        pg.evaluate("window.__inp.onmidimessage({data:[0x90,48,100]})"); pg.wait_for_timeout(100)
        conf(pg.evaluate("document.querySelectorAll('.k.d').length")>=1,'app: 1ª nota do teclado soa sem tocar na tela antes')
        pg.evaluate("window.__inp.onmidimessage({data:[0x80,48,0]})")
        # ajuste SEGURA vale ao reabrir
        pg.click('#menuBtn'); pg.wait_for_timeout(200); st=pg.inner_text('#mLatSt')
        conf(st.startswith('MÍNIMA'),f'ajustes mostram a latência ({st})')
        pg.click('#mLat'); pg.wait_for_timeout(100); conf(pg.inner_text('#mLatSt').startswith('SEGURA'),'ajuste muda para SEGURA')
        store=pg.evaluate('JSON.stringify(Object.assign({},localStorage))')
        conf(not errs,f'app: sem erros {errs}')
        pg2=b.new_page(viewport={'width':1280,'height':800})
        pg2.add_init_script("(()=>{const s=%s;for(const k in s) try{localStorage.setItem(k,s[k])}catch(e){}})();"%store+MIDI+DESK)
        pg2.goto(URL); pg2.wait_for_function('window.__licReady'); pg2.wait_for_timeout(900)
        conf(pg2.evaluate('window.__latHint')=='interactive','ao reabrir com SEGURA usa o buffer padrão')
    # navegador: o cabo também liga ao abrir; o som espera o primeiro toque (regra do navegador)
    pg3=b.new_page(viewport={'width':1280,'height':800}); pg3.add_init_script(MIDI); pg3.goto(URL); pg3.wait_for_timeout(900)
    conf(pg3.evaluate('window.__midiPedido')==1 and pg3.evaluate('typeof window.__inp.onmidimessage')=='function','navegador: cabo USB liga ao abrir, sem tocar na tela')
    b.close()
raise SystemExit(1 if ruins else 0)
