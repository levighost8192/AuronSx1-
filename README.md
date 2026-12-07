
<div align="center">

<img src="android/icon/AuronSx1_icon_512.png" width="180" alt="AuronSx1 Logo">

# AuronSx1

### PlayStation 1 Emulator for Android

**Um projeto independente de emulação de PlayStation 1 desenvolvido em C e Java/Kotlin para Android.**

<br>

![Android](https://img.shields.io/badge/Platform-Android-3DDC84?logo=android&logoColor=white)
![C](https://img.shields.io/badge/Core-C-00599C?logo=c&logoColor=white)
![Java](https://img.shields.io/badge/Android-Java-orange?logo=openjdk&logoColor=white)
![Version](https://img.shields.io/badge/Version-35-red)
![License](https://img.shields.io/badge/License-GPL--3.0-blue)

</div>

---

## Sobre o projeto

O **AuronSx1** é um emulador de PlayStation 1 para dispositivos Android, desenvolvido com um núcleo próprio de emulação em linguagem C e uma interface Android integrada através de JNI.

O projeto foi desenvolvido com foco em desempenho, compatibilidade, precisão e personalização da experiência de jogo.

O núcleo implementa os principais componentes do hardware original do PlayStation 1, incluindo CPU, GPU, GTE, SPU, CD-ROM, DMA, timers e sistema de memória.

O objetivo é construir uma solução independente de emulação, com arquitetura própria e recursos que permitam executar jogos clássicos em dispositivos Android.

## Identidade visual

<div align="center">

<img src="android/icon/AuronSx1_icon_512.png" width="150" alt="Ícone oficial AuronSx1">

**AuronSx1 — Built from the ground up.**

</div>

---

## Capturas de tela

### Interface e jogabilidade

<div align="center">

<img src="imagens/01_menu_principal.png" width="85%" alt="Biblioteca de jogos">

*Biblioteca de jogos*

<img src="imagens/02_anel_start_game.png" width="85%" alt="Tela de inicialização">

*Inicialização do jogo*

<img src="imagens/05_fase_inicio.png" width="85%" alt="Gameplay">

*Jogo em execução*

<img src="OSD_previa.png" width="85%" alt="Estatísticas na tela">

*Visualização de informações de desempenho*

</div>

### Comparação gráfica

<div align="center">

<img src="imagens/bb_antes_depois_240p.png" width="90%" alt="Comparação de resolução">

*Comparação de resolução interna*

<img src="imagens/bb_antes_depois_alta_resolucao.png" width="90%" alt="Comparação em alta resolução">

*Renderização em alta resolução*

</div>

### Renderização Widescreen

<div align="center">

<img src="imagens/ws_bugs_bunny_4x3_vs_16x9.png" width="90%" alt="Comparação widescreen Bugs Bunny">

*Comparação 4:3 e 16:9*

<img src="imagens/ws_tomb_raider_4x3_vs_16x9.png" width="90%" alt="Comparação widescreen Tomb Raider">

*Campo de visão ampliado*

</div>

---

## Principais funcionalidades

### Núcleo de emulação

- CPU MIPS R3000A.
- Interpretador de instruções e núcleo em blocos (threaded code).
- COP0.
- GTE com operações geométricas.
- GPU com renderização por software.
- SPU com 24 vozes ADPCM.
- Sistema de CD-ROM.
- DMA e interrupções.
- Timers e VBlank.
- Cartão de memória virtual.
- Suporte a áudio CD-XA.
- Leitura de discos com múltiplas faixas.

### Sistema gráfico

- Resolução interna de 240p até 4K.
- Renderização em alta resolução por software.
- Proporções de tela configuráveis.
- Renderização Widescreen com ampliação do campo de visão em jogos 3D compatíveis.
- Estatísticas de desempenho na tela.
- Ajuste de threads de renderização.

**Resoluções disponíveis:**

| Resolução | Escala |
|---|---:|
| 240p | 1x |
| 480p | 2x |
| 720p | 3x |
| 1080p | 4,5x |
| 1440p | 6x |
| 4K | 9x |

A resolução interna é gerada pelo próprio renderizador, não sendo apenas uma ampliação da imagem original.

### Sistema de áudio

- 24 vozes ADPCM.
- ADSR e controle de pitch.
- Áudio estéreo de 44,1 kHz.
- CD-XA.
- CD-DA em arquivos CUE.
- CD-DA em CHD.
- Ajuste de velocidade com preservação do tom através de WSOLA.

### Controles

- Controles virtuais multitoque.
- Suporte a controles físicos USB e Bluetooth.
- Direcional digital.
- Analógicos.
- Start e Select.
- Gatilhos.
- Configuração de zona morta.
- Opção para ocultar controles virtuais quando um gamepad está conectado.

### Save States

- 10 slots de salvamento por jogo.
- Miniaturas dos estados.
- Data e hora dos salvamentos.
- Salvar, carregar e apagar estados.
- Salvamento automático ao sair do jogo.
- Continuação de onde o jogador parou.
- Cartão de memória individual por jogo.

### Configurações individuais

Cada jogo pode possuir configurações próprias, incluindo:

- Resolução interna.
- Threads de renderização.
- Proporção de tela.
- Widescreen.
- Boot rápido.
- Estatísticas.
- Configurações de analógicos.
- Velocidade de emulação.

### Controle de velocidade

A versão 35 introduz controle de velocidade de emulação de **1% até 300%**.

- Ajuste em tempo real.
- Atalhos de velocidade.
- Limitador de quadros.
- Ajuste individual por jogo.
- Áudio acompanhando a velocidade sem alteração de tom.

---

## Formatos de jogos

O projeto possui suporte aos seguintes formatos:

| Formato | Descrição |
|---|---|
| CHD | Imagens de disco compactadas |
| CUE/BIN | Imagens de disco com faixas |
| ISO | Imagens de disco |

O núcleo possui leitura de setores de disco e suporte a imagens BIN de 2352 bytes e ISO de 2048 bytes.

---

## Arquitetura do projeto

O AuronSx1 utiliza um núcleo escrito em C, integrado ao Android através de JNI.

| Tecnologia | Utilização |
|---|---|
| C | Núcleo de emulação |
| Java | Interface Android |
| JNI | Comunicação entre Java e C |
| OpenGL ES 2.0 | Apresentação gráfica |
| AudioTrack | Reprodução de áudio |
| CMake | Compilação nativa |
| Android NDK | Compilação para Android |

### Estrutura de diretórios

```text
AuronSx1/
│
├── android/
│   ├── app/
│   │   └── src/main/
│   │       ├── cpp/
│   │       │   ├── native-lib.cpp
│   │       │   └── CMakeLists.txt
│   │       │
│   │       └── java/
│   │           └── com/personal/ps1emu/
│   │
│   ├── icon/
│   │   ├── AuronSx1_icon_512.png
│   │   └── AuronSx1_icon_source.png
│   │
│   └── build.gradle
│
├── emu/
│   ├── cpu.c
│   ├── bus.c
│   ├── cd.c
│   ├── chd.c
│   ├── gpu.c
│   ├── gte.c
│   ├── spu.c
│   ├── sio.c
│   ├── xa.c
│   ├── mdec.c
│   ├── psx.c
│   ├── savestate.c
│   └── emu.h
│
├── tests/
│
├── imagens/
│
├── ANDROID.md
├── CHANGES_v35.md
├── README.md
└── LICENSE
```

---

## Histórico de desenvolvimento

O AuronSx1 possui um histórico de desenvolvimento contínuo, com melhorias no núcleo, gráficos, áudio, controles e funcionalidades Android.

| Versão | Desenvolvimento |
|---|---|
| v13 | Resolução interna real de 240p até 4K |
| v25 | CD-DA e discos CUE com múltiplas faixas |
| v26 | Núcleo de CPU em blocos |
| v27 | CD-DA em arquivos CHD |
| v28 | Correções na geometria da GPU |
| v31 | Renderização Widescreen |
| v32 | Sistema de Save States com 10 slots |
| v33 | Salvamento automático e cartão por jogo |
| v34 | Configurações individuais por jogo |
| v35 | Controle de velocidade de 1% até 300% |

Para consultar as alterações completas, veja os arquivos `CHANGES_vXX.md` disponíveis no repositório.

---

## Compilação para Android

O projeto utiliza Android Studio, Android SDK, NDK e CMake.

### Requisitos

- Android SDK 34.
- Android NDK.
- CMake 3.22.1.
- Java 17.
- Android Studio.

### Como compilar

1. Clone ou baixe o repositório.
2. Abra a pasta `android/` no Android Studio.
3. Configure o SDK e o NDK necessários.
4. Aguarde a sincronização do Gradle.
5. Compile o projeto para gerar o APK.

O projeto configura as arquiteturas `arm64-v8a` e `x86_64`.

Consulte `ANDROID.md` para instruções adicionais.

---

## Testes e compatibilidade

O núcleo possui testes automatizados para diferentes componentes e funcionalidades.

Entre eles:

- Testes de CPU.
- Testes de GTE.
- Testes de GPU.
- Testes de CD-ROM.
- Testes de áudio.
- Testes de Save States.
- Testes de velocidade.
- Testes de configurações por jogo.

Os testes documentados foram realizados principalmente em ambiente Linux x86-64.

Alguns recursos ainda precisam de validação adicional no aplicativo Android completo.

### Jogos utilizados nos testes documentados

- Crash Bandicoot 2 (USA).
- Crash Team Racing (USA).
- Tomb Raider (USA Rev 1).
- Bugs Bunny: Lost in Time.

**A compatibilidade não é garantida para todos os jogos.**

---

## Limitações conhecidas

O projeto continua em desenvolvimento.

Algumas limitações documentadas:

- Reverb do SPU ainda pendente.
- Limitações na precisão de ciclos da CPU.
- Compatibilidade gráfica incompleta em alguns casos de borda.
- Segundo controle, DualShock e multitap ainda pendentes no núcleo.
- Widescreen depende da utilização do GTE pelo jogo.
- A renderização em resoluções elevadas pode exigir bastante processamento e memória.
- A compatibilidade precisa continuar sendo ampliada e testada.

---

## BIOS e jogos

O AuronSx1 **não acompanha BIOS ou imagens de jogos**.

Para utilizar o emulador, o usuário precisa fornecer sua própria BIOS compatível de PlayStation 1 e imagens de jogos obtidas legalmente.

O projeto não distribui arquivos proprietários da Sony ou de jogos comerciais.

---

## Licença

Este projeto está disponibilizado sob a licença **GNU General Public License v3.0 (GPL-3.0)**.

Consulte o arquivo `LICENSE` para conhecer os termos completos.

---

<div align="center">

<img src="android/icon/AuronSx1_icon_512.png" width="85" alt="AuronSx1">

# AuronSx1

**Independent PlayStation 1 Emulator for Android**

Desenvolvido por **TestadorPs2**.

*Um projeto independente, desenvolvido com dedicação à emulação e preservação dos jogos clássicos.*

</div>
