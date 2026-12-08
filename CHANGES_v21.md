# ps1emu v21 — gargalos do núcleo

Base: v20 (inclui as correções de CD e boot rápido da v20). Medi no PC (x86, 2 núcleos, BIOS + benchmarks sintéticos). **Não medi em ARM/aparelho nem com jogos reais**:
os ganhos abaixo são os do PC; no moto g05 devem seguir a mesma direção, mas o número exato eu não sei.
Todas as mudanças mantêm a saída **idêntica**: BIOS em 240p/720p/1080p comparada pixel a pixel com a v20, VRAM/RAM após 3000 quadros com o mesmo md5, TSan limpo.

## O que foi o gargalo (perfil gprof da BIOS a 720p, 1 thread)
rasterizador do espelho ~60%, conversão do quadro RGB555→RGBA ~11% (**serial**, na thread da emulação), CPU MIPS ~11%, rasterizador nativo exato, SPU.

## Mudanças
1. **Pular quadros iguais** (`gpu.c`, `psx.c`, `native-lib.cpp`): cada comando que escreve na VRAM marca o retângulo atingido; se não cruza a área exibida (e a área/modo de exibição não mudou), `psx_frame_rgba_ex` devolve 1 e o app **não converte nem reenvia a textura**. Ajuda jogos a 30/20 fps e telas paradas (a 720p são ~5 MB por quadro). Tudo que não dá para delimitar (wrap da VRAM, reset, troca de escala/buffers) conta como "mudou".
   - Teste `tests/framedirty_test.c`: comandos aleatórios (fill, sprites, triângulos, cópias, envio de imagem em pedaços, troca de área/modo, 24 bpp, liga/desliga) comparando o quadro mostrado com uma conversão forçada. 0 divergências; trocando um dos pontos de marcação de propósito o teste falha (verifiquei 3 mutações).
2. **Conversão paralela do quadro** (`gpu_hr.inc`, `conv.h`): a conversão virou um comando da fila do espelho; cada faixa converte as suas linhas logo depois de aplicar os desenhos dela, nas mesmas threads, sem esvaziar a fila antes. 720p na BIOS: ~10–12% mais rápido ponta a ponta no PC com 1–2 threads (com mais núcleos o ganho tende a ser maior).
3. **Clear (GP0 02h) na fila** (`gpu.c`, `gpu_hr.inc`): antes cada preenchimento de quadro parava a emulação até as threads terminarem tudo; agora só espera se algum comando ainda lê a área como textura.
4. **Rasterizador nativo**: acumuladores incrementais no lugar de multiplicações por pixel (aritmética idêntica) e variante por profundidade de textura (4/8/15 bpp) sem desvio por pixel: ~7% (gouraud) e ~15% (texturizado) nos benchmarks, VRAM idêntica.
5. **CPU**: o bit de IRQ do Cause só é montado quando há algo pendente ou quando o jogo lê o Cause (ganho pequeno, dentro do ruído; estado idêntico).

## Testes (rodar com `make -C emu` e a BIOS)
`tests/hr_regression.sh`, `tests/framedirty_test.c` (`gcc ... -o fd; PS1_HR_THREADS=3 ./fd 6 3000 1`; mesmo hash com 0–3 threads e com `MAXDIM=700`), `tests/cdseq_test.c`, `tests/fastboot_conf_test.sh`, `tests/padtest.c`.

## Ideias que ficaram de fora (precisam de aparelho/jogo para medir)
Recompilador dinâmico (JIT) ARM64 da CPU; enviar o quadro à GPU em RGB565 (metade da banda); `VRAM→VRAM` na fila em vez de esvaziar. Se você me disser o jogo/resolução que ainda está lento e mandar as estatísticas do OSD (CPU/GPU/FPS), eu priorizo pelo número real.
