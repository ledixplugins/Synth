# AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
# fontes (Archivo, licença OFL em Assets/OFL-Archivo.txt) e placa LDX, embutidas no plugin
juce_add_binary_data(AuraSynthAssets NAMESPACE AuraAssets HEADER_NAME AuraAssets.h SOURCES
  ${CMAKE_CURRENT_LIST_DIR}/Assets/LedixLabel.ttf ${CMAKE_CURRENT_LIST_DIR}/Assets/LedixBold.ttf
  ${CMAKE_CURRENT_LIST_DIR}/Assets/LedixValue.ttf ${CMAKE_CURRENT_LIST_DIR}/Assets/ldx.png)
set_target_properties(AuraSynthAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)
