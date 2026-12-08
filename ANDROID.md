# Compilar e instalar (Android Studio)
1. Abra a pasta `android/` no Android Studio (SDK 34, NDK, CMake 3.22.1). O CMake compila o nucleo em ../emu.
2. Rode num aparelho arm64 (ou emulador x86_64).
3. No primeiro uso o app pede, nesta ordem: a **BIOS** (512 KB) e a **pasta dos jogos**. Todos os jogos da pasta (.chd, .cue/.bin, .iso; ate 3 niveis de subpastas) aparecem numa biblioteca em grade de capas; toque numa capa para jogar.
   As escolhas ficam salvas. O botao Voltar abre o menu: continuar, trocar disco, trocar BIOS, reiniciar, sair.
4. O cartao de memoria fica em arquivos do app (memcard1.mcr, 128 KB).
Controles: botoes na tela (multitoque) ou gamepad (A=X, B=O, X=quadrado, Y=triangulo, direcional/analogico, gatilhos, Start/Select).
Erros: o app mostra o motivo (BIOS com tamanho errado, disco invalido). Se a BIOS for rejeitada, confira se tem exatamente 524288 bytes.
