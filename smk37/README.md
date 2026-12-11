# AURA Synth para o M-Vave SMK-37 Pro

O som do AURA Synth dentro do teclado: liga o SMK-37 Pro na caixa ou no fone e toca, sem computador.
O motor (`firmware/src/aura_dsp.h`) é o mesmo do app reescrito em inteiros para o chip do teclado (JieLi AC791N,
sem ponto flutuante). Os presets vêm do próprio `index.html` do app (`tools/gen_aura.js`).

## Instalar e editar

Na Release `smk37-vX.Y`: **Instalar-AURA-Synth-SMK37.html** (instalador em 4 passos, com backup) e
**Editor-AURA-Synth-SMK37.html** (todos os parâmetros, presets do usuário, pads e bateria, atualização). As duas páginas
abrem no Google Chrome e falam com o teclado pelo USB (SysEx: `firmware/src/aura_editor.h` e `kit_backup.h`).


Baixe **Instalar-AURA-Synth-SMK37.html** da Release `smk37-vX.Y` do repositório, abra no **Google Chrome**, ligue o
teclado pelo cabo USB, clique em **Encontrar teclado** e depois em **Instalar**. Para voltar ao som de fábrica: o
atualizador oficial da M-Vave com o arquivo do SMK-37 Pro. Se algo der errado, segure **OCTAVE −** ao ligar (modo de
resgate por USB) e instale de novo.

## Versão livre (The Firmware Hub)

`tools/export_livre.py PASTA` monta o repositório público da versão sem gravações (sem PADS e DRUMS): o código GPL,
o `fmhub.json`, a imagem do cartão, o README e o workflow que ficam em `hub/`. Sem `aura_pads.h`/`aura_drums.h` o
firmware compila sozinho sem esses bancos (`aura_sem_sons.h`; ou `-DAURA_SEM_SONS`).

## Como tocar

| | |
| --- | --- |
| Teclas | o AURA, monofônico, com velocidade, legato e glide como no app; também saem por USB-MIDI |
| Pads | escolhem o preset do banco (cor = família, branco = o atual) |
| `<` `>` | banco anterior / próximo: 2 bancos de presets (22), o banco USER, o banco PADS e o banco DRUMS |
| Banco USER | os 16 presets do usuário; **BT** segurado + pad guarda o som atual nesse lugar |
| Banco PADS | pads escolhem o som do AURA Pad, teclas escolhem o tom (a mesma tecla de novo para); K2 volume, K3 tom |
| Banco DRUMS | pads 1..8: Worship Kit do AURA Pad (kick, snare, hi-hat, hi-hat aberto, 3 toms, crash); K2 volume; teclas tocam o baixo |
| K1 | volume geral (o visor mostra VOLUME xx% enquanto gira) |
| K2..K5 | CUTOFF, RESSONÂNCIA, ENVELOPE, DRIVE (na ordem da tela) |
| K6, K7 | SUB e GLIDE (nos bancos PADS e DRUMS: K6 volume; no PADS, K7 tom) |
| K8 | preset anterior / próximo |
| ARP | arpejador do AURA: as teclas seguradas tocam uma de cada vez, de baixo para cima (semicolcheias a 120 BPM) |
| CHORD | cada tecla manda a tríade pelo USB (campo harmônico de Dó maior); com o ARP, a tríade entra no arpejo |
| Faders 1..4 | ATAQUE, DECAIMENTO, SUSTENTAÇÃO, SOLTURA (assumem quando passam pelo valor do preset) |
| Rodas | pitch bend (+2 / −12 semitons) e modulação (vibrato) |
| Pedal | sustentação |
| OCT− OCT+ | oitava |
| PATCH | pânico (corta nota presa) |
| GLOBE | página GLOBAL: canal MIDI (K5), uso do processador, versão |
| USB-MIDI | notas, bend, modulação, sustain, CC 7, program change, CC 74 corte, 71 ressonância, 5 glide, 73/75/72 ataque/decaimento/soltura |

As mudanças nos knobs valem até trocar de preset (ainda não se salvam).

## Desenvolver

- `node tools/gen_aura.js`: lê o `index.html` do app e gera `firmware/src/aura_gen.h` (presets e tabelas).
- Teste do motor no computador, comparado com o motor do app:
  ```sh
  mkdir -p build/aura_c build/aura_js
  cc -O2 -Ifirmware/src tests/aura_dsp_test.c -o build/aura_dsp_test && build/aura_dsp_test build/aura_c
  node tests/aura_ref.js build/aura_js && node tests/aura_compare.js
  ```
- O firmware compila no GitHub (`.github/workflows/smk37.yml`, a cada push em `comercial` que mexa em `smk37/`):
  toolchain da JieLi, `BOARD=smk37 sh build.sh --release $(cat VERSION)`, a página de instalação e a Release
  `smk37-vX.Y` (que não vira a "latest" dos instaladores do app). Para publicar outra versão, suba `VERSION` e
  escreva em `NOVIDADES.md`. O log vai para o branch `buildlog-smk37`.
- A plataforma (USB, MIDI, atualização, tela, teclado, pads, armazenamento) é a do Dinghy: `docs/API.md`,
  `docs/RULES.md` (as regras do chip: sem float, sem divisão de 64 bits), `docs/SMK37.md`.

## Licença

GPL-3.0 (veja `LICENSING.md`): o firmware é feito sobre o Dinghy (zvenson), o Felucca (Leo Kuroshita, Hügelton
Instruments) e o SLOOP (isod89), com a camada do SMK-37 de genkigenki. Quem recebe o firmware tem direito ao código.
