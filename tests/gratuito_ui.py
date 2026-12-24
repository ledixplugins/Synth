# AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
# O AURA Synth é gratuito (1.4.0): no app instalado abre direto, sem tela de licença, também para quem vem do 1.3.4 com o
# teste vencido; os presets do usuário, os favoritos e a setlist ficam, e itens de timbres que saíram são pulados.
from playwright.sync_api import sync_playwright
INIT="""window.__calls=[];
window.auraDesktop={deviceId:'x',deviceName:'Mac',version:'1.3.4',platform:'darwin',config:{},
 store:{get:async()=>JSON.stringify({t0:1,seen:1,email:'a@b.c'}),set:async()=>true},http:async()=>{window.__calls.push('http');return {ok:false}},openExternal:()=>{},
 update:{ready:async()=>({build:7,version:'1.3.4',status:null}),apply:async()=>true,onStatus:()=>{}}};
try{ if(!sessionStorage.getItem('g')){ localStorage.clear();
 localStorage.setItem('aura_ord_v2','1'); localStorage.setItem('aura_last_preset_v1','35');
 localStorage.setItem('aura_user_presets_v1',JSON.stringify([{name:'MEU GRAVE',oct:-2,wave:'square',cut:0.4}]));
 localStorage.setItem('aura_setlist_v1',JSON.stringify(['WORSHIP SYNTH BASS','MEU GRAVE','TUBE BASS'])); localStorage.setItem('aura_setlist_on_v1','true');
 sessionStorage.setItem('g','1'); } }catch(e){}"""
ruins=[]
def conf(ok,msg):
    print(('ok   ' if ok else 'ERRO ')+msg)
    if not ok: ruins.append(msg)
with sync_playwright() as p:
    b=p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required']); pg=b.new_page(viewport={'width':1280,'height':800}); errs=[]
    pg.on('pageerror',lambda e:errs.append(str(e))); pg.add_init_script(INIT)
    pg.goto('http://localhost:8765/index.html'); pg.wait_for_timeout(1500)
    conf(pg.evaluate("AuraLic.ok() && AuraLic.status()==='licensed'"),'abre liberado, mesmo com o teste antigo vencido')
    conf(pg.evaluate("![...document.querySelectorAll('[id^=lic]')].some(e=>e.offsetParent!==null)"),'nenhuma tela de licença ou e-mail')
    conf(pg.evaluate("window.__calls.length===0"),'nenhum contato com servidor de licença')
    conf(pg.evaluate("JSON.parse(localStorage.getItem('aura_user_presets_v1')).some(x=>x.name==='MEU GRAVE')"),'o preset do usuário continua')
    conf(pg.evaluate("JSON.parse(localStorage.getItem('aura_setlist_v1')).join()")=='WORSHIP SYNTH BASS,MEU GRAVE,VALVE BASS','setlist mantida, com o nome novo')
    pg.click('.brand'); pg.wait_for_timeout(500); vis=[]
    for _ in range(3): pg.keyboard.press('ArrowRight'); pg.wait_for_timeout(250); vis.append(pg.inner_text('#oBig'))
    conf(not errs,f'sem erros na página {errs}'); print('     visor:',vis)
    b.close()
raise SystemExit(1 if ruins else 0)
