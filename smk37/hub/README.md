# AURA Synth para o M-Vave SMK-37 Pro

O sintetizador de baixo **AURA Synth** (Ledix Plugins) dentro do teclado M-Vave SMK-37 Pro: liga o teclado na caixa ou
no fone e toca, sem computador. Firmware livre (GPL-3.0), feito sobre o [Dinghy](https://github.com/zvenson/dinghy), o
Felucca e o SLOOP, com a camada do SMK-37 de genkigenki.

*The AURA Synth bass synthesizer inside the M-Vave SMK-37 Pro. Free firmware (GPL-3.0) built on Dinghy, Felucca and
SLOOP. Install and edit it from Chrome or Edge over USB: https://ledixplugins.github.io/aura-smk37/*

## Instalar

1. Abra **https://ledixplugins.github.io/aura-smk37/** no Google Chrome ou no Edge do computador.
2. Ligue o teclado pelo cabo USB de dados e feche o app do AURA, DAWs e o atualizador da M-Vave.
3. Clique em **Conectar ao teclado**, faça o backup se quiser, marque as duas confirmações e clique em **Instalar**.

Voltar ao som de fábrica: o atualizador oficial da M-Vave com o arquivo do SMK-37 Pro. Se algo der errado, segure
**OCTAVE −** ao ligar (modo de resgate por USB) e instale de novo.

## Editar

**https://ledixplugins.github.io/aura-smk37/editor.html**: todos os parâmetros do som com knobs, os presets de fábrica,
os 16 presets do usuário (guardar, carregar, apagar, exportar e importar), canal MIDI, teclado de teste, atualização e
backup.

## Tocar

| Controle | Função |
|---|---|
| `<` `>` | banco anterior / próximo: 2 bancos de presets de fábrica (22) e o banco USER (16 seus) |
| Pads | escolhem o preset do banco |
| **BT** segurado + pad no banco USER | guarda ali o som que está tocando |
| K1 | volume geral (o visor mostra o nível) |
| K2..K5 | CUTOFF, RESSONÂNCIA, ENVELOPE, DRIVE |
| K6, K7 | SUB, GLIDE |
| K8 | preset anterior / próximo |
| Faders 1..4 | ATAQUE, DECAIMENTO, SUSTENTAÇÃO, SOLTURA |
| ARP | arpejador: as teclas seguradas tocam uma de cada vez, de baixo para cima |
| CHORD | cada tecla manda a tríade pelo USB (com o ARP, a tríade entra no arpejo) |
| Program change 0..21 / 100..115 | presets de fábrica / do usuário |

## Compilar

O GitHub compila e publica sozinho a cada mudança em `main` (`.github/workflows/build.yml`): testes do motor e da tela
no computador, o toolchain da JieLi e o SDK AC79, o pacote `.fwsc`, as duas páginas e a Release. Para compilar na sua
máquina, veja `docs/DINGHY-README.md` (toolchain e SDK) e rode `BOARD=smk37 sh build.sh --release X.Y`.

## Licença

GPL-3.0-only (`LICENSE`, `LICENSING.md`). AURA Synth © 2026 Thiago R. Galvão, Ledix Plugins.
