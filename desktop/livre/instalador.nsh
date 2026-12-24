; AURA Synth. © 2026 Thiago Rodrigo Galvão (Ledix Plugins). Todos os direitos reservados. ID: AURA-SB-TRG-2026
; AURA Synth Free: instala o plugin VST3 na pasta do usuário (não precisa de senha de administrador).
; Pasta padrão de VST3 por usuário no Windows: %LOCALAPPDATA%\Programs\Common\VST3
!macro customInstall
  CreateDirectory "$LOCALAPPDATA\Programs\Common\VST3"
  RMDir /r "$LOCALAPPDATA\Programs\Common\VST3\AURA Synth.vst3"
  CopyFiles /SILENT "$INSTDIR\resources\plugins\AURA Synth.vst3" "$LOCALAPPDATA\Programs\Common\VST3"
!macroend
!macro customUnInstall
  RMDir /r "$LOCALAPPDATA\Programs\Common\VST3\AURA Synth.vst3"
!macroend
