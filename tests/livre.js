// AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
// Edição gratuita (desktop/livre): a transformação tira só o licenciamento e o pacote de atualização gratuito é assinado e verificável.
const fs = require('fs'), path = require('path'), crypto = require('crypto'), { execFileSync } = require('child_process'), os = require('os');
const raiz = path.join(__dirname, '..'); const { transformarIndex, LIVRE, GUARDA } = require(path.join(raiz, 'desktop/livre/transformar'));
let ruim = 0; const chk = (n, c) => { console.log((c ? 'OK  ' : 'ERRO ') + n); if (!c) ruim++; };
const html = fs.readFileSync(path.join(raiz, 'index.html'), 'utf8');
const out = transformarIndex(html);
chk('o trecho do licenciamento aparece 1 vez e some', html.split(GUARDA).length === 2 && !out.includes(GUARDA) && out.split(LIVRE).length === 2);
chk('só esse trecho muda', out.length - html.length === LIVRE.length - GUARDA.length);
chk('o index.html do repositório continua com licenciamento', html.includes(GUARDA));
let lancou = false; try { transformarIndex('<html></html>'); } catch (e) { lancou = true; } chk('recusa montar se a interface mudou (trecho não encontrado)', lancou);
// os <script> continuam válidos
const scripts = [...out.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1]); let sint = true; for (const s of scripts) { try { new Function(s); } catch (e) { sint = false; console.log(e.message); } } chk('scripts da interface com sintaxe válida (' + scripts.length + ')', sint);
// pacote de atualização gratuito: assinado, com a interface sem licença, e verificável pelo app
const T = fs.mkdtempSync(path.join(os.tmpdir(), 'livre-')); const { privateKey, publicKey } = crypto.generateKeyPairSync('ed25519');
const env = Object.assign({}, process.env, { AURA_UPDATE_KEY: privateKey.export({ type: 'pkcs8', format: 'pem' }), AURA_BUILD: '7', AURA_VERSAO: '1.0.0', AURA_LIVRE: '1', AURA_NOVIDADES: 'desktop/livre/novidades.json' });
execFileSync('node', [path.join(raiz, 'tools/gerar_atualizacao.js'), path.join(T, 'u.json')], { env, cwd: raiz, stdio: 'pipe' });
const upd = require(path.join(raiz, 'desktop/src/updater')); const pem = publicKey.export({ type: 'spki', format: 'pem' });
const p = upd.verificar(fs.readFileSync(path.join(T, 'u.json'), 'utf8'), pem);
chk('pacote gratuito: assinatura confere', !!p && p.build === 7 && p.version === '1.0.0');
chk('pacote gratuito: interface sem licenciamento', p && Buffer.from(p.files['index.html'].b64, 'base64').toString('utf8').includes(LIVRE));
chk('pacote gratuito: aponta para a Release livre', p && /releases\/tag\/livre$/.test(p.shell.url));
const env2 = Object.assign({}, env); delete env2.AURA_LIVRE; delete env2.AURA_NOVIDADES;
execFileSync('node', [path.join(raiz, 'tools/gerar_atualizacao.js'), path.join(T, 'c.json')], { env: env2, cwd: raiz, stdio: 'pipe' });
const c = upd.verificar(fs.readFileSync(path.join(T, 'c.json'), 'utf8'), pem);
chk('pacote comercial continua com licenciamento', c && Buffer.from(c.files['index.html'].b64, 'base64').toString('utf8').includes(GUARDA));
// configuração do instalador gratuito
const cfg = require(path.join(raiz, 'desktop/livre/config.js'));
chk('Windows por usuário (sem administrador)', cfg.nsis.perMachine === false && cfg.nsis.allowElevation === false);
chk('identificador e nome próprios', cfg.appId === 'br.com.ledixplugins.aurasynthfree' && cfg.productName === 'AURA Synth Free');
const nsh = fs.readFileSync(path.join(raiz, 'desktop/livre/instalador.nsh'), 'utf8');
chk('VST3 vai para a pasta do usuário, nunca para Arquivos de Programas', /LOCALAPPDATA/.test(nsh) && !/COMMONFILES|PROGRAMFILES/.test(nsh));
const wf = fs.readFileSync(path.join(raiz, '.github/workflows/desktop.yml'), 'utf8');
chk('Release livre não vira a "latest" do site', /gh release create livre[^\n]*--latest=false/.test(wf.replace(/\\\n\s*/g, ' ')) && /gh release edit livre --latest=false/.test(wf));
chk('pkg do Mac só para o usuário', /enable_currentUserHome="true"/.test(wf) && /enable_localSystem="false"/.test(wf) && /enable_anywhere="false"/.test(wf));
fs.rmSync(T, { recursive: true, force: true });
process.exit(ruim ? 1 : 0);
