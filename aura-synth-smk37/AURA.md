# AURA Synth (SMK-37 Pro): o que é do AURA

Notas internas de desenvolvimento do firmware do AURA Synth para o M-Vave SMK-37 Pro. O firmware é software livre
(GPL-3.0): a licença, os avisos de copyright e os créditos continuam em `LICENSE`, `LICENSING.md` e `CREDITS.md` e nos
cabeçalhos dos arquivos.

## Regra: o som não pode mudar

Decisão do Thiago (15/12/2026): o que é do AURA são só estas partes. Nada mais pode mudar (versão, identidade do pacote
`SMK-37 Pro_900`, presets, motor de som, demais telas, botões, menus).

1. **Logo**: o nome no topo da tela (`AURA`) e a imagem de abertura (`fmini_splash.h`, gerada de `assets/aura-splash.png`).
2. **Knobs** (`panel.c`, `fmini_app.c`): K1 volume geral (MASTER). K2–K5 os 4 knobs da página (o KNOB BANK começa na página
   da tela e troca para FILTER, LFO ou FX). K6 SELECT. K7 ALGORITHM. K8 fixo no CUTOFF (no diálogo SAVE ainda escolhe o slot).
   Os textos de ajuda da tela citam esses knobs. A configuração do painel tem marcador próprio (`ANS2`) porque guarda o mapa
   dos knobs.
3. **Tela CREDITS** (GLOBAL): AURA SYNTH, Ledix Plugins, ledixplugins.com.br, GPL-3.0 e a versão.
4. **Segurar `<` `>` acelera**: 10 presets por segundo, 20 depois de 2 s, 50 (de 5 em 5) depois de 4 s (`fa_lr_rate`).
5. **Editor** (`web/editor_aura.html`): identidade visual do AURA e renomear preset dentro de "Alterar ordem" (só o nome
   muda; a gravação é conferida byte a byte, preset por preset).

Presets: 200, 000 a 199. Trocar de preset: botões `<` `>` e os 16 pads.

## Compilar

`BOARD=smk37 ./build.sh`, depois
`python3 tools/make_aura_installer.py build/synth-smk37-<versão>.fwsc <versão> build/Instalar-AURA-Synth-SMK37.html`.

O diretório `firmware/engines/` (MIT) está copiado aqui como arquivos comuns, não como submódulo.
