// Edição gratuita do AURA Synth: tira só o licenciamento (teste de 15 dias, chave, e-mail) da interface.
// Todo o resto do app é idêntico ao da edição comercial. © 2026 Thiago Rodrigo Galvão (Ledix Plugins).
// A transformação é feita na hora de montar o instalador e o pacote de atualização: o index.html do repositório não muda.
const GUARDA = "const D=window.auraDesktop; if(!D) return;           // app web: sem licenciamento";
const LIVRE  = "const D=window.auraDesktop; window.__licReady=true; return;   // edição gratuita: sem licenciamento (nada de teste, chave ou e-mail)";
function transformarIndex(html) {
  const n = html.split(GUARDA).length - 1;
  if (n !== 1) throw new Error('livre: o trecho do licenciamento deveria aparecer 1 vez no index.html, apareceu ' + n + ' (a interface mudou; ajuste desktop/livre/transformar.js)');
  return html.replace(GUARDA, () => LIVRE);
}
module.exports = { transformarIndex, GUARDA, LIVRE };
