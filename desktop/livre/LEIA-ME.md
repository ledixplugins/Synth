# AURA Synth Free (edição gratuita)

Mesmo app e mesmo plugin da edição comercial, **sem licenciamento** e **sem pedir senha** para instalar.
Fica só no GitHub: Release fixa `livre` (https://github.com/ledixplugins/Synth/releases/tag/livre). Nunca vai para o site ledixplugins.com.br.

- `transformar.js`: tira só o bloco de licença do `index.html` na hora de montar (o `index.html` do repositório não muda).
- `config.js`: electron-builder (outro nome/identificador; Windows por usuário, sem administrador).
- `instalador.nsh`: copia o VST3 para `%LOCALAPPDATA%\Programs\Common\VST3`.
- `novidades.json`: "o que mudou" da edição gratuita. Ao publicar mudança de interface, ponha uma versão nova no topo (1.0.1…).
- CI: jobs `livre-*` do `.github/workflows/desktop.yml`. Release `livre` com `--latest=false` (não toma o lugar do "latest" que o site usa).
- Atualização automática: canal próprio (`livre/aura-update.json`), mesma assinatura da comercial.
- Mac: o .pkg instala em `~/Applications` e `~/Library/Audio/Plug-Ins/...` (domínio "só para mim", sem senha).
