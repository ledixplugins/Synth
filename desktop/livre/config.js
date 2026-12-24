// Configuração do electron-builder da edição gratuita (AURA Synth Free). Parte da comercial (package.json) e muda só o necessário:
// outro nome e identificador (convive com a comercial), instalação SÓ na pasta do usuário (não pede senha de administrador).
const base = require('../package.json').build;
const c = JSON.parse(JSON.stringify(base));
c.appId = 'br.com.ledixplugins.aurasynthfree';
c.productName = 'AURA Synth Free';
c.copyright = '© 2026 Thiago Rodrigo Galvão (Ledix Plugins).';
c.artifactName = 'AURA-Synth-Free-Setup-${version}.${ext}';
c.extraMetadata = { version: process.env.AURA_VERSAO_LIVRE || '1.0.0' };
c.win.legalTrademarks = 'AURA Synth Free';
Object.assign(c.nsis, { perMachine: false, allowElevation: false, oneClick: false, license: 'livre/LICENCA.txt', include: 'livre/instalador.nsh', shortcutName: 'AURA Synth Free' });
module.exports = c;
