# AURA Synth sobre o FMini-1 (SMK-37 Pro)

O AURA Synth para o M-Vave SMK-37 Pro é o **FMini-1 2.6.8** de Guilherme Ruppert (código aberto, GPL-3.0), que por sua vez é
feito sobre o Felucca (Leo Kuroshita) e a camada do SMK-37 de genkigenki.

## Regra: igual ao FMini-1, exceto logo, knobs, tela CREDITS e aceleração do < >

Decisão do Thiago (15/12/2026): o AURA é exatamente o FMini-1 2.6.8, com só estas diferenças. Nada mais pode mudar
(versão, identidade do pacote `SMK-37 Pro_900`, presets, motor de som, demais telas, botões, menus).

1. **Logo**: o nome no topo da tela (`AURA`) e a imagem de abertura (`fmini_splash.h`, gerada de `assets/aura-splash.png`).
2. **Knobs** (`panel.c`, `fmini_app.c`): K1 volume geral (MASTER). K2–K5 os 4 knobs da página (o KNOB BANK começa na página
   da tela e troca para FILTER, LFO ou FX). K6 SELECT. K7 ALGORITHM. K8 fixo no CUTOFF (no diálogo SAVE ainda escolhe o slot).
   Os textos de ajuda da tela citam esses knobs. A configuração do painel tem marcador próprio (`ANS2`) porque guarda o mapa
   dos knobs.
3. **Tela CREDITS** (GLOBAL, no lugar de SUPPORT FMINI-1): AURA SYNTH, Ledix Plugins, ledixplugins.com.br, GPL-3.0 e a versão.
4. **Segurar `<` `>` acelera**: 10 presets por segundo, 20 depois de 2 s, 50 (de 5 em 5) depois de 4 s (`fa_lr_rate`).

Presets: os 200 do FMini-1, 000 a 199, iguais byte a byte. Trocar de preset: botões `<` `>` e os 16 pads.

Para conferir a regra: o branch `verifica-fmini` compila o FMini-1 original (ruppert/fmini-1, commit 193f47f) e o AURA com o
mesmo compilador e guarda as desmontagens no branch `verifica-fmini-log`. O build do original sai idêntico byte a byte ao
`fmini-1-smk37-2.6.8.fwsc` oficial.

## Compilar

Igual ao FMini-1 (`BUILDING.md`): `BOARD=smk37 ./build.sh`, depois
`python3 tools/make_aura_installer.py build/fmini-1-smk37-2.6.8.fwsc 2.6.8 build/Instalar-AURA-Synth-SMK37.html`.

O diretório `firmware/engines/` (Felucca-Engines, MIT) está copiado aqui como arquivos comuns, não como submódulo.
