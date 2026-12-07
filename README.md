AuronSx1

Emulador de PlayStation 1 nativo para Android

O AuronSx1 é um projeto de emulador de PlayStation 1 desenvolvido com núcleo próprio em C e aplicativo Android integrado por JNI.

O projeto busca oferecer uma experiência de emulação leve, com foco em desempenho, compatibilidade e recursos de personalização.

Recursos

- Núcleo de emulação desenvolvido em C.
- CPU MIPS R3000A.
- Emulação de GPU e GTE.
- Sistema de áudio SPU com 24 vozes ADPCM.
- Suporte a BIOS original do PlayStation 1.
- Biblioteca de jogos com capas.
- Controles virtuais na tela.
- Suporte a controles externos (Gamepad).
- Cartão de memória virtual persistente.
- Sistema de Save States com 10 slots por jogo.
- Salvamento automático do progresso.
- Configurações individuais para cada jogo.
- Ajuste de proporção de tela.
- Suporte a Widescreen.
- Resolução interna configurável de 240p até 4K.
- Inicialização rápida (Fast Boot).
- Estatísticas de desempenho.
- Ajuste de velocidade de emulação de 1% até 300%.

Formatos de jogos

O núcleo possui suporte aos seguintes formatos:

- CHD
- BIN
- CUE
- ISO

Sistema gráfico e áudio

O projeto possui renderização por GPU em software no núcleo, com integração ao aplicativo Android através de OpenGL ES 2.

O sistema de áudio utiliza AudioTrack e possui suporte a áudio estéreo de 44,1 kHz.

A versão 35 introduz um sistema de ajuste de velocidade com preservação do tom do áudio através de processamento WSOLA.

Configurações

O AuronSx1 oferece configurações globais e individuais por jogo.

Entre as opções disponíveis estão:

- Resolução interna.
- Threads.
- Proporção de tela.
- Widescreen.
- Boot rápido.
- Estatísticas.
- Configurações de controles.
- Velocidade de emulação.

Requisitos

- Dispositivo Android compatível.
- BIOS original de PlayStation 1 fornecida pelo próprio usuário.
- Imagens de jogos compatíveis.

Importante: o emulador não acompanha BIOS ou jogos.

Instalação e compilação

O projeto Android utiliza:

- Android SDK 34.
- Android NDK.
- CMake 3.22.1.
- Java/Kotlin e C++.
- JNI.
- OpenGL ES 2.
- Android AudioTrack.

Para compilar, abra a pasta "android/" no Android Studio e configure as ferramentas necessárias.

Consulte o arquivo "ANDROID.md" para obter instruções adicionais.

Histórico de versões

Versão| Recursos
v13| Resolução interna de 240p até 4K
v25| CD-DA e suporte a discos com múltiplas faixas
v26| Núcleo de CPU em blocos
v27| CD-DA em arquivos CHD
v28| Correções na geometria da GPU
v31| Renderização Widescreen
v32| Sistema de Save States
v33| Salvamento automático e cartão por jogo
v34| Configurações individuais por jogo
v35| Velocidade de emulação de 1% até 300%

Testes e compatibilidade

O núcleo foi testado em Linux x86-64 com BIOS SCPH1001 e jogos como:

- Crash Bandicoot 2 (USA)
- Crash Team Racing (USA)
- Tomb Raider (USA Rev 1)

O projeto possui testes automatizados para diferentes componentes do emulador.

Observação: a versão geral do aplicativo Android precisa de compilação e testes adicionais em dispositivos reais. A compatibilidade ainda está em desenvolvimento.

Estrutura do projeto

- "emu/" — Núcleo de emulação em C.
- "android/" — Aplicativo Android e integração nativa.
- "tests/" — Testes automatizados.
- "ANDROID.md" — Instruções de compilação.
- "CHANGES_v35.md" — Alterações da versão 35.

Licença

Este projeto está distribuído sob a licença GNU General Public License v3.0 (GPL-3.0).

Consulte o arquivo "LICENSE" para conhecer os termos completos.

---

AuronSx1 — Projeto independente de emulação de PlayStation 1 para Android.

Desenvolvido por TestadorPs2.
