# ps1emu v5 — Fase 1: áudio de CD (música/vozes) + performance

## Áudio: por que só saíam os efeitos
Música e vozes dos jogos (Sheep Raider inclusive) ficam no disco como **CD-XA ADPCM**. O controlador de CD só contava esses
setores e os descartava, então nada chegava ao SPU. O disco do Sheep Raider tem 7 canais XA (arquivo 1, canais 0–6) e nenhuma faixa de CD-DA.

### O que foi feito
- **`emu/xa.c` (novo)**: decodificador XA-ADPCM (4 e 8 bits, mono/estéreo, 37 800/18 900 Hz), reamostragem para 44,1 kHz,
  buffer circular e matriz de volume do CD (registradores 1F801802/3 índices 2 e 3, bit 5 = aplicar, bit 0 = mudo ADPCM).
- **`cd.c`**: setores de áudio XA (com filtro de arquivo/canal) vão para o decodificador e **não esperam** o reconhecimento de
  interrupções (antes o fluxo travava enquanto houvesse INT pendente). Setor lido uma vez só (`staged`). Comandos Mute/Demute (0B/0C).
- **`spu.c`**: mistura o áudio do CD antes do volume principal, respeitando SPUCNT bit 0 e os volumes 1F801DB0/DB2.
  Quadro do SPU = exatamente 735 amostras (44100/60), no mesmo relógio do CD.
- Reserva do buffer de áudio maior (~2 quadros) para não estalar com 1 quadro atrasado.
- Android: `AudioTrack` com buffer de ~93 ms, thread de áudio com prioridade `URGENT_AUDIO`, blocos de 512 quadros.
- `native-lib.cpp`: ritmo de **60 Hz exato** (16 666 667 ns) — o mesmo relógio do SPU/CD.

## Performance (medido no desktop; no ARM o ganho tende a ser maior, pois divisão de 64 bits é cara)
| Parte | Antes | Depois |
|---|---|---|
| GPU, polígonos/retângulos lisos | 228 ms / 40 mil prim. | 36 ms (**6,3x**) |
| GPU, mistura com textura/Gouraud/semitransparência | 485–498 ms | 192–201 ms (**~2,5x**) |
- **GPU `tri()`**: sem divisões de 64 bits por pixel (eram 5 por pixel); funções de aresta incrementais, faixa [x0,x1] por linha,
  atributos em ponto fixo 32.32 com 1 recíproca por triângulo, contexto de textura calculado 1x por primitiva, laço interno
  gerado por combinação de flags. `rect()` recorta antes e tem caminho rápido para cor lisa; Fill e cópia VRAM→VRAM por linha.
  **Resultado idêntico bit a bit** ao anterior em 3 × 40 000 primitivas aleatórias (tests/gpubench.c + tests/cmpvram.py).
- `psx_frame_rgba`: tabela 15 bpp→RGBA (idêntico ao anterior em 15/24 bpp); `native-lib`: buffer duplo (menos 1 cópia de 1 MB por quadro).
- **MDEC** (FMV): IDCT pula coeficientes zero e a conversão de croma é feita 1x por amostra (saída idêntica).
- **GTE**: `udiv` usa `clz`. **CD**: `getenv` por comando removido.

## Testes (sem BIOS)
`tests/xa_test.c` (decodifica um canal XA para WAV), `tests/cdspu_test.c` (CD→XA→SPU como um jogo faria: 600 quadros sem nenhuma falha),
`tests/gpubench.c` + `cmpvram.py` (benchmark e regressão da GPU).

## Ainda não testado / próximas fases
- Não foi possível rodar um jogo completo aqui (falta a BIOS) nem compilar o app Android: valide no aparelho. Envie `perf.txt`.
- Pendentes: CD-DA (faixas de áudio no .cue), reverb do SPU, modulação de pitch/ruído, PAL 50 Hz, ciclos do GTE/precisão de tempo.
