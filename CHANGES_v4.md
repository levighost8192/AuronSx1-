# ps1emu v4 — correções após o teste no Android (RE2 + Sheep Raider)

## Bugs corrigidos nesta versão
1. **GTE — registradores de 16 bits** (`gte.c`): IR0–IR3 e VZ0–VZ2 agora truncam para 16 bits COM sinal ao escrever (`mtc2`/`lwc2`), e SZ/OTZ para 16 bits SEM sinal.
   Antes o valor de 32 bits era guardado cru: `0xF221` virava +61985 em vez de −3551, e as operações GPF/GPL/SQR/OP/cores saturavam em 0x7FFF
   → matrizes e geometria destruídas (**Sheep Raider: cenários quebrados**, polígonos gigantes). Agora as fases e as telas 3D renderizam corretamente.
2. **MDEC com tempo de decodificação** (`mdec.c`, `bus.c`): cada bloco ocupa o MDEC por 448 ciclos; a saída de cada macrobloco só fica pronta depois disso e o DMA1 só entrega dados prontos.
   Antes o DMA1 entregava tudo instantaneamente e o buffer de saída era sobrescrito antes do LoadImage → **faixas verticais repetidas no fundo do RE2**. Agora o fundo sai completo.
3. **Desempenho** (`gte.c`, `gpu.c`): removidos `getenv()` por comando GTE / por primitiva da GPU e os contadores/histogramas por comando do GTE (custo alto principalmente no Android).
4. **GPU**: `E1` passa a guardar os bits 12–13 (espelhar sprites X/Y).

## Diagnóstico e proteção no app Android
- `native-lib.cpp`: **vigia** (watchdog). A cada 5 s grava `perf.txt` (quadros/s medidos). Se nenhum quadro terminar por 4 s grava `hang.txt` com PC/RA/SP/IRQ da CPU, estado da GPU e do CD (e manda para o logcat).
  Os arquivos ficam na mesma pasta do cartão de memória (`memcard1.mcr`).
- `stop()` não trava mais a interface: pede aborto do quadro atual e espera no máximo ~3 s; se a thread de emulação estiver presa, ela é abandonada (reiniciar o app).
- Núcleo: `psx_debug_state()` e `psx_request_abort()` (API em `psx.h`).

## Estado conhecido
- Desktop (BIOS SCPH1001): RE2 Disc 1 percorre título → New Game → FMV → cena 3D → pausa/morte/título; Sheep Raider percorre logos → idioma → loading → demos 3D.
- **Travamento ao "andar para frente" no RE2 (Android): NÃO reproduzido no desktop** e não identificado. Se acontecer de novo, envie `hang.txt` e `perf.txt` (pasta do cartão de memória).
- Android: compilação não testada aqui (checagem de sintaxe do `native-lib.cpp` com stubs apenas). Desempenho no celular desconhecido; `perf.txt` vai mostrar.
- Sem áudio de CD-XA (vozes/música de FMV). Gravar/carregar no cartão de memória não testado.
- Sheep Raider: algumas formas (árvores/pilares) parecem estranhas; falta conferir se são modelos do jogo ou outro defeito de textura/GPU.

## Ferramentas
`tests/mdec_test.c`, `tools/un7z.py`. Variáveis de ambiente do `emu_test`: `CDTRACE`, `MDECDBG`, `EXCTRACE`, `CARDTRACE`, `PCTRACE`, `GPUDBG`, `VRAMDUMP`, `RAMDUMP`, `MEMCARD`.
