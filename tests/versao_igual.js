// AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
// O AURA Synth usa sempre o mesmo número de versão do AURA Keys (firmware). Uso: node tests/versao_igual.js
const fs = require('fs'), path = require('path');
const ler = f => fs.readFileSync(path.join(__dirname, '..', f), 'utf8');
const um = (f, re) => (ler(f).match(re) || [])[1] || '(não achei)';
const keys = ler('tools/aura-keys/VERSION').trim();   // cópia do AURA Keys (ledixplugins/aura-smk37), conferida por tools/keys_para_synth.py --comparar
const synth = {
  'desktop/novidades.json': JSON.parse(ler('desktop/novidades.json'))[0].version,
  'desktop/package.json': JSON.parse(ler('desktop/package.json')).version,
  '.github/workflows/desktop.yml': um('.github/workflows/desktop.yml', /^  VERSAO: "([\d.]+)"/m),
  'vst/CMakeLists.txt': um('vst/CMakeLists.txt', /project\(AuraSynthBass VERSION ([\d.]+)\)/)
};
let erros = /^\d+\.\d+\.\d+$/.test(keys) ? 0 : 1;
console.log('AURA Keys ' + keys);
for (const [f, v] of Object.entries(synth)) { const ok = v === keys; if (!ok) erros++; console.log((ok ? 'ok     ' : 'FALHA  ') + f + ' ' + v); }
process.exit(erros ? 1 : 0);
