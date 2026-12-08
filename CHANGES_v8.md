# ps1emu v8 — correção do travamento do CTR + altura real do display

## Problema
Crash Team Racing (USA) ficava preso para sempre na tela "Sony Computer Entertainment America Presents".

## Causa (diagnosticada com a BIOS SCPH1001 + CTR .chd rodando no Linux)
O jogo toca um trecho de áudio XA e, para terminar a tela, faz um fade-out do volume do CD. Esse fade é movido por um
**IRQ do SPU** sobre o **buffer de captura do áudio de CD** (RAM do SPU 0x000-0xFFF). O emulador não tinha IRQ do SPU nem
buffers de captura: o callback (0x8001C8E4) nunca era chamado e o laço em 0x8003C944 esperava para sempre.

## Correções
### spu.c / bus.c / emu.h
- IRQ do SPU: endereço (0x1F801DA4), habilitação (SPUCNT bit 6), flag (SPUSTAT bit 6, limpa ao zerar o bit 6 do SPUCNT), IRQ 9 na CPU
  em borda de subida. Dispara em leitura de bloco ADPCM de voz, escrita nos buffers de captura e transferência manual/DMA.
- Buffers de captura sempre escritos (mesmo com CD audio desligado): CD-L 0x000, CD-R 0x400, voz 1 0x800, voz 3 0xC00 (512 amostras cada).
- SPUSTAT completo: bits 0-5 (SPUCNT), 6 (IRQ), 7-9 (DMA), 11 (metade do buffer de captura em escrita).
- O SPU agora gera 1 amostra a cada 768 ciclos de CPU (`spu_tick`, chamado em `bus_tick`) em vez de 735 de uma vez no VBlank.
  Continuam 735 amostras por quadro, mas o IRQ chega no instante certo. `spu_run_frame` ficou só como função legada (testes).
- `spu_sync(cycles)` no reset mantém o relógio do SPU alinhado com a CPU.

### gpu.c
- GP1(07h) (faixa vertical do display) agora é respeitada: altura = Y2-Y1 (dobrada no modo 480i). O CTR usa 216 linhas;
  antes exibíamos 240 e aparecia uma faixa de lixo da VRAM embaixo. Valores 240-244 viram 240; a BIOS (239) fica em 239.
- `gpu_dump_ppm` usa `gpu_get_display`.
- O Android já mostra a imagem em 4:3 usando w/h por quadro, então nenhum arquivo Java mudou.

## Resultado nos testes (Linux)
BIOS -> Sony "Presents" -> copyright -> logo Naughty Dog -> LOADING -> menu principal -> Adventure/New -> seleção de personagem -> "Enter your name".
Reset, BIOS sem disco e velocidade (~6x tempo real) sem regressão. O app Android NÃO foi recompilado aqui (só o núcleo em C foi mudado).

## Pendente
Reverb do SPU, CD-DA, analógico/DualShock, multitap, precisão de ciclos. Compatibilidade testada com CTR e Crash Bandicoot 2.
