# AURA Keys, firmware para o M-Vave SMK-37 Pro

Firmware livre (GPL-3.0) do AURA Keys, da Ledix Plugins, para o teclado M-Vave SMK-37 Pro: sintetizador com 28 presets de
fábrica (e espaço para os seus), arpejador, efeitos e o painel de knobs do AURA.

- Site, instalador e editor: <https://ledixplugins.com.br/firmware/aura-keys/>
- Instalador e editor também ficam nos arquivos de cada [Release](../../releases) (`aura-vX.Y.Z`).

## Compilar

`BOARD=smk37 ./build.sh` (veja `BUILDING.md`), depois
`python3 tools/make_aura_installer.py build/synth-smk37-<versão>.fwsc <versão> build/Instalar-AURA-Keys-SMK37.html`.
O build oficial roda no GitHub Actions (`.github/workflows/aura-synth-smk37.yml`).

## Licença e créditos

GPL-3.0-only (`LICENSE`). Os avisos de copyright e os créditos das partes de terceiros estão em `LICENSE`, `LICENSING.md`
e `CREDITS.md`, e nos cabeçalhos dos arquivos de código, e precisam ser mantidos.
