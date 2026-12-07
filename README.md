
<div align="center">

<img src="android/icon/AuronSx1_icon_512.png" width="180" alt="AuronSx1">

# AuronSx1

### PlayStation 1 Emulator for Android

**Emulação independente. Arquitetura própria. Desenvolvido do zero.**

![Android](https://img.shields.io/badge/Platform-Android-3DDC84?logo=android&logoColor=white)
![C](https://img.shields.io/badge/Core-C-00599C?logo=c)
![Java](https://img.shields.io/badge/Java-17-orange?logo=openjdk)
![Version](https://img.shields.io/badge/Version-35-red)
![License](https://img.shields.io/badge/License-GPL--3.0-blue)

</div>

---

## Sobre o AuronSx1

O **AuronSx1** é um emulador de PlayStation 1 desenvolvido para dispositivos Android, utilizando um núcleo próprio de emulação escrito em C e uma aplicação Android integrada através de JNI.

O projeto busca oferecer desempenho, compatibilidade e liberdade de configuração, permitindo executar jogos clássicos do primeiro console PlayStation em dispositivos móveis.

Seu desenvolvimento envolve a implementação dos principais componentes do hardware original, incluindo CPU, GPU, GTE, SPU, CD-ROM, DMA, memória e sistema de interrupções.

O AuronSx1 é um projeto independente, com arquitetura própria e desenvolvimento contínuo.

## Identidade visual

<div align="center">

<img src="android/icon/AuronSx1_icon_512.png" width="140" alt="Logotipo oficial AuronSx1">

**AURONSX1**

*Independent PlayStation 1 Emulator*

</div>

---

## Capturas de tela

### Interface e biblioteca

<div align="center">

<img src="imagens/01_menu_principal.png" width="90%" alt="Biblioteca principal do AuronSx1">

*Biblioteca de jogos*

<img src="imagens/02_anel_start_game.png" width="90%" alt="Inicialização do jogo">

*Inicialização do jogo*

</div>

### Emulação e jogabilidade

<div align="center">

<img src="imagens/03_abertura_da_fase.png" width="90%" alt="Abertura da fase">

<img src="imagens/04_carregando_a_fase.png" width="90%" alt="Carregamento da fase">

<img src="imagens/05_fase_inicio.png" width="90%" alt="Início da fase">

<img src="imagens/06_andando.png" width="90%" alt="Gameplay">

<img src="imagens/07_caverna.png" width="90%" alt="Fase da caverna">

<img src="imagens/08_neve.png" width="90%" alt="Fase na neve">

<img src="imagens/09_jogando.png" width="90%" alt="Jogo em execução">

</div>

### Estatísticas de desempenho

<div align="center">

<img src="OSD_previa.png" width="95%" alt="Prévia das estatísticas OSD">

*Informações de desempenho na tela.*

</div>

---

## Recursos gráficos

O AuronSx1 possui um sistema de resolução interna desenvolvido diretamente no renderizador por software.

### Resolução interna

- 240p — resolução nativa.
- 480p — 2x.
- 720p — 3x.
- 1080p — 4,5x.
- 1440p — 6x.
- 4K — 9x.

A resolução ampliada não é simplesmente um esticamento da imagem original. O renderizador possui um espelho de alta resolução que recebe as primitivas gráficas em escala ampliada, mantendo a VRAM original.

<div align="center">

<img src="imagens/bb_antes_depois_240p.png" width="95%" alt="Comparação de resolução 240p">

*Comparação entre resolução nativa e resolução ampliada.*

<img src="imagens/bb_antes_depois_alta_resolucao.png" width="95%" alt="Comparação de alta resolução">

*Renderização em alta resolução.*

</div>

### Renderização Widescreen

O projeto possui renderização Widescreen para ampliar o campo de visão em jogos 3D compatíveis.

<div align="center">

<img src="imagens/ws_bugs_bunny_4x3_vs_16x9.png" width="95%" alt="Comparação Bugs Bunny 4:3 e 16:9">

*Bugs Bunny — comparação 4:3 e 16:9.*

<img src="imagens/ws_tomb_raider_4x3_vs_16x9.png" width="95%" alt="Comparação Tomb Raider 4:3 e 16:9">

*Tomb Raider — comparação 4:3 e 16:9.*

<img src="imagens/ws_alta_resolucao_720p.png" width="80%" alt="Widescreen em alta resolução">

</div>

---

## Principais funcionalidades

### Núcleo de emulação

- CPU MIPS R3000A.
- Interpretador de instruções.
- Núcleo de CPU em blocos (threaded code).
- COP0.
- GTE.
- GPU por software.
- SPU com 24 vozes ADPCM.
- Sistema CD-ROM.
- DMA.
- Timers e interrupções.
- VBlank.
- SIO0.
- Cartão de memória virtual de 128 KB.

### Sistema de áudio

- 24 vozes ADPCM.
- ADSR.
- Controle de pitch.
- Áudio estéreo de 44,1 kHz.
- CD-XA.
- CD-DA em discos CUE com múltiplas faixas.
- Processamento de áudio WSOLA para ajuste de velocidade.

### Sistema de salvamento

- 10 slots de Save States por jogo.
- Miniaturas dos estados.
- Salvamento automático.
- Continuação de onde o jogador parou.
- Cartão de memória individual por jogo.
- Verificação de identificação do jogo e BIOS ao carregar estados.

### Controles

- Controles virtuais multitoque.
- Suporte a gamepads.
- Direcional digital.
- Botões de ação.
- Start e Select.
- Gatilhos.
- Ajustes de analógicos e zona morta.

### Configurações individuais por jogo

Cada jogo pode ter suas próprias configurações, sem precisar alterar as configurações globais do emulador.

- Resolução interna.
- Threads de renderização.
- Proporção de tela.
- Widescreen.
- Boot rápido.
- Estatísticas de desempenho.
- Configurações de analógicos.
- Velocidade de emulação.

### Controle de velocidade — v35

A versão 35 introduz um sistema de velocidade de emulação ajustável de **1% até 300%**.

- Controle deslizante.
- Ajuste de velocidade em tempo real.
- Atalhos de velocidade.
- Limitador de quadros.
- Configuração individual por jogo.
- Preservação do tom do áudio através de WSOLA.

---

## Formatos de jogos

| Formato | Suporte |
|---|---|
| CHD | Leitura de imagens compactadas |
| BIN | Imagens de disco |
| CUE | Arquivos de descrição de faixas |
| ISO | Imagens de disco |

O núcleo trabalha com imagens BIN de 2352 bytes por setor e ISO de 2048 bytes por setor.

---

## Arquitetura e tecnologias

O projeto utiliza uma arquitetura dividida entre o núcleo de emulação e a aplicação Android.

| Tecnologia | Função |
|---|---|
| C | Núcleo de emulação |
| Java | Aplicação Android |
| JNI | Comunicação entre Java e C |
| OpenGL ES 2.0 | Apresentação gráfica |
| AudioTrack | Reprodução de áudio |
| Android NDK | Compilação nativa |
| CMake | Sistema de compilação |

### Estrutura principal

```text
AuronSx1/
│
├── android/
│   ├── app/
│   │   └── src/main/
│   │       ├── cpp/
│   │       ├── java/
│   │       └── res/
│   │
│   └── icon/
│       ├── AuronSx1_icon_512.png
│       └── AuronSx1_icon_source.png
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
│   └── savestate.c
│
├── tests/
├── imagens/
├── OSD_previa.png
├── ANDROID.md
├── CHANGES_v35.md
├── README.md
└── LICENSE
```

---

## Compilação para Android

### Requisitos

- Android Studio.
- Android SDK 34.
- Android NDK.
- CMake 3.22.1.
- Java 17.

### Arquiteturas configuradas

- ARM64-v8a.
- x86_64.

### Instruções

1. Baixe ou clone o repositório.
2. Abra a pasta `android/` no Android Studio.
3. Configure o SDK e o NDK.
4. Aguarde a sincronização do Gradle.
5. Execute a compilação para gerar o APK.

Consulte `ANDROID.md` para instruções adicionais.

---

## Histórico de desenvolvimento

| Versão | Principais mudanças |
|---|---|
| v13 | Resolução interna real de 240p até 4K |
| v25 | CD-DA, TOC e CUE com múltiplas faixas |
| v26 | Núcleo de CPU em blocos |
| v27 | Implementação de CD-DA em CHD |
| v28 | Correção de geometria da GPU |
| v31 | Renderização Widescreen |
| v32 | Sistema de Save States com 10 slots |
| v33 | Salvamento automático e cartão por jogo |
| v34 | Configurações individuais por jogo |
| v35 | Velocidade de emulação de 1% até 300% |

Para consultar as mudanças detalhadas, veja os arquivos `CHANGES_vXX.md`.

---

## Testes e compatibilidade

O núcleo possui testes automatizados para diferentes componentes da emulação.

Entre os componentes testados estão:

- CPU.
- GTE.
- GPU.
- CD-ROM.
- SPU.
- Save States.
- Velocidade de emulação.
- Configurações individuais.

Jogos utilizados nos testes documentados:

- Crash Bandicoot 2 (USA).
- Crash Team Racing (USA).
- Tomb Raider (USA Rev 1).

Também existem testes e capturas de outros jogos, como Bugs Bunny: Lost in Time.

**Observação:** os testes documentados do núcleo foram realizados principalmente em Linux x86-64. A versão geral do aplicativo Android ainda precisa de compilação e validação adicional em dispositivos reais.

---

## Limitações conhecidas

O projeto continua em desenvolvimento.

Entre as limitações documentadas estão:

- Reverb do SPU pendente.
- Precisão de ciclos da CPU ainda incompleta.
- Algumas situações gráficas de borda ainda não são reproduzidas exatamente.
- Segundo controle, DualShock e multitap pendentes no núcleo.
- Widescreen depende da utilização do GTE pelo jogo.
- Resoluções elevadas exigem mais processamento e memória.

A compatibilidade continua sendo ampliada e testada.

---

## BIOS e jogos

O AuronSx1 não acompanha BIOS ou imagens de jogos.

O usuário deve fornecer sua própria BIOS compatível de PlayStation 1 e imagens de jogos obtidas legalmente.

Nenhum arquivo proprietário da Sony ou de jogos comerciais é distribuído pelo projeto.

---

## Licença

Este projeto está disponibilizado sob a licença **GNU General Public License v3.0 (GPL-3.0)**.

Consulte o arquivo `LICENSE` para conhecer os termos completos.

---

<div align="center">

<img src="android/icon/AuronSx1_icon_512.png" width="100" alt="AuronSx1">

# AuronSx1

**Independent PlayStation 1 Emulator for Android**

Desenvolvido por **TestadorPs2**.

*Um projeto independente dedicado à emulação e à preservação dos jogos clássicos.*

</div>
