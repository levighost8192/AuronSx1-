# AuronSx1 — emulador de PS1 (nucleo em C + app Android)

Emulador de PlayStation 1 que **exige a BIOS do proprio usuario** (arquivo de 512 KB, ex.: SCPH1001.BIN).
Nenhuma BIOS, jogo ou codigo derivado de jogo acompanha este projeto.

## O que ja funciona (testado no Linux x86-64 com SCPH1001 + Crash Bandicoot 2 USA, Crash Team Racing USA e Tomb Raider USA Rev 1)
- Boot completo pela BIOS real: animacao Sony, logo PlayStation, verificacao de disco licenciado (regiao detectada do disco),
  carga do jogo, tela "Please insert PlayStation CD-ROM" quando nao ha disco.
- CPU MIPS R3000A interpretada: excecoes, interrupcoes, delay slots de desvio e de carga, COP0, GTE completo.
- GPU em software (poligonos flat/gouraud/texturizados, CLUT 4/8/15 bpp, semitransparencia, dithering, retangulos, linhas).
- SPU: 24 vozes ADPCM, ADSR, pitch, volumes, audio estereo 44,1 kHz (sem reverb).
- CD-ROM: comandos usados pela BIOS e pelos jogos, ReadN/ReadS, DMA; imagens .chd (leitor + LZMA proprios), .bin (2352), .iso (2048), .cue.
- SIO0: controle digital (via driver de pad da BIOS) e cartao de memoria virtual de 128 KB (le/escreve, arquivo persistente, ja formatado).
- Timers com IRQ, DMA (GPU, CD, SPU, OTC), VBlank, reset completo e troca de disco.
- v12: fechar/reabrir seguro, recuperação automática e relatório de falhas
- App em pé e deitado (v10)
- SPU com IRQ e buffers de captura do CD (v8): necessário para o CTR passar da tela "Presents".
- Velocidade medida: ~4,7x a 6x tempo real em um Xeon 2,1 GHz (1 nucleo).

## Estrutura
- emu/        nucleo (cpu.c bus.c cd.c sio.c gpu.c gte.c spu.c chd.c psx.c) e API em psx.h
- android/    app (JNI + OpenGL ES 2 + AudioTrack + controles na tela + gamepad); ver ANDROID.md
- emu/emu_test.c   frontend de teste (PPM/WAV): ./emu_test bios.bin disco.chd quadros prefixo roteiro a_cada

## Pendente / limitacoes conhecidas
reverb do SPU, CD-DA em .chd (em .cue funciona desde a v25; XA desde a v5), 2o controle/analogico/DualShock, multitap, precisao de ciclos (CPI fixo = 2),
GPU: sem emulacao exata de todos os casos de borda; compatibilidade testada com UM jogo. Projeto Android compilado e testado
pelo usuario na versao anterior (porte estatico); esta versao (emulador geral) precisa ser recompilada e testada no aparelho.


## v37
Editor do layout dos botoes da tela: mover e redimensionar (40%–250%) cada botao/grupo, layouts separados para paisagem e retrato, restaurar padrao — Configuracoes > Controles. Base v35 (v36 descartada). Ver CHANGES_v37.md.

## v35
Aba Sistema nas configurações com velocidade de emulação real de 1% a 300% (limitador de quadros; o som acompanha sem mudar o tom), também por jogo — ver CHANGES_v35.md.

## v34
Configurações por jogo: segurar o jogo na biblioteca abre as configurações só dele (resolução, threads, proporção, widescreen, boot rápido, estatísticas, analógicos, zona morta) — ver CHANGES_v34.md.

## v33
Continuar de onde parou: estado automático + diálogo Apagar estado / Início limpo / Carregar estado ao abrir um jogo; cartão de memória por jogo — ver CHANGES_v33.md.

## v32
Save states: 10 slots por jogo, cada jogo na sua pasta, menu Salvar/Carregar estado — ver CHANGES_v32.md.

## v31
Renderização widescreen (campo de visão maior em jogos 3D, aba Gráficos) — ver CHANGES_v31.md.

## v28
GPU: vértice de polígono/linha sem segundo truncamento do offset (corrige geometria quebrada na borda direita no Bugs Bunny: Lost in Time) — ver CHANGES_v28.md.

## v27
CD-DA em `.chd` (metadados de faixa, layout do CHD, FLAC `cdfl`, mapa sem compressão) portado para o núcleo de CPU em blocos — ver CHANGES_v27.md.

## v26
Núcleo de CPU em blocos (threaded code) + salto de laços de espera — ver CHANGES_v26.md.

## v25
CD-DA, TOC e `.cue` multi-faixa (corrige a tela preta do Tomb Raider depois do menu) — ver CHANGES_v25.md. Testado com Tomb Raider (USA) Rev 1.

## v13
Resolução interna (240p–4K) na aba Gráficos das configurações — ver CHANGES_v13.md.
