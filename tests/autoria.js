// AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
// Confere se a autoria está em todas as partes do AURA Synth. Uso: node tests/autoria.js
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const raiz = path.join(__dirname, '..'), ler = f => fs.readFileSync(path.join(raiz, f), 'utf8');
const NOME = 'Thiago Rodrigo Galvão', SEM = 'Thiago Rodrigo Galvao', MARCA = 'Ledix Plugins', ID = 'AURA-SB-TRG-2026';
let erros = 0; const ok = (c, t) => { if (!c) { erros++; console.log('FALHA  ' + t); } };
const partes = {
  'index.html': [`em nome da ${MARCA}`, `<meta name="author" content="${NOME}, ${MARCA}">`, `<meta name="publisher" content="${MARCA}">`, `criado por ${NOME} · ${MARCA}`, `AURA_AUTOR='${NOME} (${MARCA})'`, `AURA_ID='${ID}'`],
  'LICENSE': [`${NOME} (${MARCA})`, `em nome da ${MARCA}`], 'README.md': [`**${NOME}**`, `**${MARCA}**`], 'AUTORIA.md': [NOME, MARCA, ID],
  'manifest.json': [NOME, MARCA], 'sw.js': [`${NOME} (${MARCA})`], 'desktop/build/EULA.txt': [`${NOME} (${MARCA})`],
  'desktop/package.json': [`"name": "${NOME}, ${MARCA}"`, `© 2026 ${NOME} (${MARCA})`], 'desktop/src/main.js': [NOME, MARCA, ID],
  'vst/CMakeLists.txt': [`COMPANY_NAME "${MARCA}"`, `${SEM} (${MARCA})`], 'vst/Source/PluginProcessor.cpp': [`${ID} (c) 2026 ${SEM} (${MARCA})`]
};
for (const [f, l] of Object.entries(partes)) if (fs.existsSync(path.join(raiz, f))) for (const t of l) ok(ler(f).includes(t), f + ': ' + t);
const codigo = execFileSync('git', ['ls-files'], { cwd: raiz, encoding: 'utf8' }).split('\n').filter(f => /\.(js|py|sh|cpp|h|yml|toml|cmake|nsh)$/.test(f) && !f.startsWith('aura-synth-smk37/') && fs.existsSync(path.join(raiz, f)));
for (const f of codigo) ok(/Thiago Rodrigo Galv[ãa]o/.test(ler(f)), 'sem autoria: ' + f);
console.log((erros ? '' : 'autoria certa em ') + codigo.length + ' arquivos de código'); process.exit(erros ? 1 : 0);
