# Sistema visual da família AURA (Ledix Plugins)

Código: `Source/Ledix.h`. Cada produto muda só `Accent` (cor de destaque e cor do visor). © 2026 Thiago Rodrigo Galvão (Ledix Plugins).

- **Assinatura:** o anel de pontos do ícone vira a escala do knob. Os pontos acesos mostram o valor; em parâmetros com centro, acendem a partir do meio.
- **Superfície:** grafite fosco chapado (`#191B1E`), gaveta mais escura (`#141618`), laterais de madeira. Seções separadas por linhas finas, sem caixas.
- **Cor:** âmbar `#FFAB2E` só para valor e o que está ligado. Azul `#8FE6F7` só no visor e no que acontece ao vivo. Verde, âmbar e vermelho no medidor.
- **Letra:** Archivo (OFL) em três cortes: estreito para rótulos, largo para títulos, médio para números. Rótulo com 11 pt ou mais no tamanho base.
- **Knob:** alumínio chapado, ponteiro preto, valor sempre visível. Duplo clique: padrão. Shift: ajuste fino. Clique no número: digitar.
- **Opções:** até 6, todas à vista, com traço âmbar na escolhida. Chave liga/desliga: tecla com luz.
- **Sem efeito, sem brilho:** controle que não muda o som no ajuste atual fica apagado, mas continua funcionando.
- **Gráficos:** só com as contas do motor (filtro, envelopes, nível). Nada decorativo.
- **Regra:** a interface nunca muda parâmetro, faixa, ordem ou som. Conferir com `tests/plugin_interface`.
