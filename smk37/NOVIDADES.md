# Novidades do AURA Synth para o SMK-37 Pro

## 1.3
- **Knobs na ordem da tela:** K2 CUTOFF, K3 RESSONÂNCIA, K4 ENVELOPE, K5 DRIVE, K6 SUB, K7 GLIDE, K8 preset anterior
  e próximo. K1 segue sendo o volume geral e agora o visor mostra "VOLUME xx%" enquanto você gira. Nos bancos PADS e
  DRUMS, K6 é o volume e, no PADS, K7 é o tom.
- **22 presets de fábrica** (saíram DRIVE, DRIVE (STAGE 2), DRIVE (SOFT), DRIVE (HEAVY), BAD!BASS, FUNK (PLUCK), POP (ROUND),
  PLUCK (SHORT), PLUCK (WARM), HRD PLUCK, ANGRY DROP, SINE PING, ZAP DROP e ZAP + PING): 2 bancos mais o USER.
  Program change de fábrica agora é 0..21. Os ajustes salvos (volumes, pad, tom) voltam ao padrão uma vez.
- **Troca de banco mais rápida e pads mais visíveis:** `<` e `>` valem na hora, mesmo com a tela desenhando, e os pads
  dos presets que não estão tocando acendem com mais brilho.
- **ARP e CHORD:** os botões ARP e CHORD funcionam com a versão do AURA (arpejador de baixo para cima; tríade pelo USB).
  As funções de fábrica não rodam neste firmware, que substitui o da M-Vave. Bluetooth também não existe aqui.

## 1.2
- **Versão livre** para o The Firmware Hub: o mesmo AURA sem os bancos PADS e DRUMS (as gravações do AURA Pad não são
  GPL e não vão para lá). Vai na Release como `aura-X.Y-livre-smk37.fwsc` e `Instalar-AURA-Synth-SMK37-livre.html`; o
  repositório dela é montado por `tools/export_livre.py` com o cartão do hub (`hub/`).
- O editor esconde pads e bateria quando o teclado está com a versão livre.

## 1.1
- **Editor no navegador** (Editor-AURA-Synth-SMK37.html, no Chrome com o teclado no USB): todos os parâmetros do som com
  os knobs do AURA (osciladores, sub e ruído, filtro, os dois envelopes, glide, LFO, efeitos), mudando o som na hora;
  os presets de fábrica; os 16 presets do usuário (guardar, carregar, apagar, exportar e importar arquivo); volumes do
  pad e da bateria, o pad e o tom, o canal MIDI; um teclado de teste; atualização do firmware e backup.
- **Instalador novo** (Instalar-AURA-Synth-SMK37.html) em 4 passos: conexão, backup opcional dos seus dados, o firmware
  (o AURA incluso ou outro .fwsc da família Felucca) e a instalação, com as fases, o registro técnico e a licença.
- **Banco USER** no teclado (o 4º, depois dos 3 de fábrica): os 16 presets do usuário nos pads. Para guardar o som que
  está tocando (com as mudanças dos knobs): segure **BT** e bata no pad do lugar.
- **Backup e restauração** dos ajustes e dos presets do usuário pelo instalador e pelo editor.
- Program change 100..115 pelo USB carrega os presets do usuário.

## 1.0
Versão final, depois de uma revisão completa do firmware:
- O PATCH (pânico) não funcionava: o sinal de "tudo desligado" virava uma nota comum. Agora corta o baixo na hora e
  manda "todas as notas desligadas" pelo USB; o mesmo vale para o CC 120/123 que chega pelo USB.
- As configurações só são gravadas com tudo em silêncio, também o pad e a bateria (gravar para o áudio por ~50 ms:
  antes isso podia cortar um pad tocando).
- Teclas e pads também são lidos enquanto a tela desenha: nenhuma nota ou batida espera pelo desenho.
- A tela desenha muito mais rápido (os knobs prateados vêm prontos, a mistura das cores não divide).
- Os knobs de GLIDE e os faders do ADSR não ficam mais presos no começo do curso, e as posições não passam de 100 %.
- Os faders voltam a "pegar" o valor a cada troca de preset (antes, depois da primeira vez, saltavam).
- Trocar de tom ou de pad várias vezes seguidas não corta mais o som que está saindo (3 lugares de pad em vez de 2).
- A fila de notas tem o dobro do espaço; o K4 não tira mais do banco PADS ou DRUMS.

## 0.4
- Banco DRUMS (o 5º banco): o Worship Kit do AURA Pad nos pads de cima (kick, snare, hi-hat, hi-hat aberto, 3 toms,
  crash), com a força da batida. O hi-hat fechado corta o aberto. Toca junto com o baixo e o pad.
- Para caber no teclado, cada peça foi cortada (0,2 a 1,4 s) e gravada em 11 kHz: hi-hat e prato soam mais abafados
  que no AURA Pad.
- No banco DRUMS: K2 volume da bateria; as teclas continuam tocando o baixo.

## 0.3
- Banco PADS (o 4º banco, depois dos 3 de presets): 16 pads do AURA Pad tocando sem fim por baixo do baixo.
- Cada pad toca por um botão de pad (o som) ou pela tecla do teclado da nota (o tom): como no AURA Pad, a mesma tecla
  de novo para, outra tecla cruza para o novo tom, outro pad cruza para o novo som. Entra e sai em 4 s.
- No banco PADS: K2 volume do pad, K3 tom; os pads acendem na cor da família (Worship, Analog, Shimmer, Dark), o que
  toca em branco. O pad segue tocando quando você volta aos bancos do baixo.

## 0.2
- Tela no visual do app: painel grafite com laterais de madeira, a marca AURA SYNTH, o visor preto com o texto ciano
  ("01 WORSHIP SYNTH BASS" e a onda do OSC 1), knobs prateados com o valor em âmbar (CUTOFF, RESSON, ENV, DRIVE, SUB,
  GLIDE) e o desenho do envelope de volume que os faders mudam.
- Ao girar um knob, o visor mostra o nome e o valor em âmbar, como o app.
- O MIDI que chega pelo USB é lido também enquanto a tela desenha.

## 0.1
- Primeira versão: o motor de som do AURA Synth dentro do SMK-37 Pro, sem computador.
- Os 36 presets de fábrica do app, com o mesmo som (conferido contra o motor do app: volume e timbre iguais).
- Pads escolhem os presets (3 bancos, cor por família), knobs para corte, ressonância, envelope, drive, sub e glide, faders para o ADSR.
- Velocidade, legato, glide, pitch bend (+2/-12), modulação (vibrato), pedal de sustentação, oitava.
- Notas também saem pelo USB-MIDI; entra MIDI pelo USB (notas, CCs, program change).
- Ainda não tem: arpejador (SUB ARP e SUB AGRO ARP tocam sem arpejo), reverb, delay, salvar presets editados.
