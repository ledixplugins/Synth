# AURA Synth sobre o FMini-1 (SMK-37 Pro)

Base nova do AURA Synth para o M-Vave SMK-37 Pro, feita sobre o **FMini-1 2.6.8** de Guilherme Ruppert (código aberto, GPL-3.0),
que por sua vez é feito sobre o Felucca (Leo Kuroshita) e a camada do SMK-37 de genkigenki.

## O que esta versão muda no FMini-1

- **Preset 000 = WORSHIP BASS**: o preset 1 do AURA Synth (WORSHIP SYNTH BASS: onda quadrada duas oitavas abaixo, filtro bem escuro,
  envelope de 2 ms / 250 ms). É o que o teclado carrega ao ligar. Os 200 presets do FMini-1 continuam todos, agora do 001 ao 200.
  v1.0.5: o contorno de volume foi refeito a partir de uma gravação do som original (MainStage): ataque de 10 ms, um "toque" inicial de ~6 dB que assenta em ~50 ms.
- O som do 000 foi ajustado para ficar igual ao motor do AURA nos harmônicos (erro de cerca de 3 dB) usando `tools/aura_fit.py`.
  Ele usa o motor do FMini-1 (osciladores e filtro de escada), não o motor próprio do AURA.
- O pacote tem identidade própria (`SMK-37 Pro_910`), diferente da do FMini-1 (`_900`).
- Instalador de uma página só: `Instalar-AURA-Synth-FMini-SMK37.html`.

Todos os controles são os do FMini-1 (ver `SMK37.md`). Os ajustes de controles do AURA vêm na próxima etapa.

## Compilar

Igual ao FMini-1 (`BUILDING.md`): `BOARD=smk37 FIRMWARE_ID="SMK-37 Pro_910" ./build.sh`, depois
`python3 tools/make_aura_installer.py build/fmini-1-smk37-2.6.9.fwsc 2.6.9 build/Instalar-AURA-Synth-FMini-SMK37.html`.

O diretório `firmware/engines/` (Felucca-Engines, MIT) está copiado aqui como arquivos comuns, não como submódulo.

## Controles (v2.6.10)
- K1 volume geral (MASTER). K2–K5 os 4 knobs da página que está na tela (o botão KNOB BANK troca para FILTER, LFO ou FX; a tela não muda sozinha). K6 SELECT (cursor). K7 ALGORITHM (valor do controle sob o cursor). K8 fixo no CUTOFF.
- Presets: botões `<` `>` e os 16 pads. No diálogo SAVE o K8 ainda escolhe o slot.

## Presets (v1.0.1)
000 WORSHIP BASS, 001 DEEP SUB, 002 SUB BASS AU, 003 SUB SOFT, 004 SUB HARD, 005 SUB 808 (os presets 1 a 6 do AURA Synth); 006–205 os presets de fábrica.
