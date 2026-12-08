# ps1emu v15 — desempenho em alta resolução (720p+) e opção de threads

Base: v14 (correção do crash de layout, ver `CHANGES_v14.md`). Relatório completo da investigação: `INVESTIGACAO_NUCLEO_ARM.md`.

## Problema
Em resoluções internas altas (ex.: 720p) o emulador ficava lento. A VRAM nativa 1024x512 continua sendo desenhada exatamente (é ela que
o jogo lê/escreve); em paralelo é desenhado um "espelho" em alta resolução (`hr`, escala s2). O custo do espelho cresce com o **quadrado** da escala.

## O que mudou (tudo em `emu/`, mais as opções no app)
1. **Rasterizador do espelho reescrito** (`emu/gpu_hr.inc`, novo): spans de 8 pixels com vetores (`vector_size`/`__builtin_convertvector`), que o clang
   do NDK compila para **NEON** no arm64 (SSE no x86). Um laço gerado por combinação (gouraud, textura, raw, dither, profundidade, fundo): 56 variantes.
   Interpolação em ponto fixo com 22 bits fracionários; u/v reancorados a cada 8 px a partir de valores exatos de 64 bits.
2. **Renderização em threads**: os comandos de desenho vão para uma fila; o espelho é dividido em faixas de 16 linhas e **qualquer thread livre pega
   a próxima faixa** (agendamento dinâmico, bom para big.LITTLE, ex. moto g05 = 2xA75 + 6xA55). A thread de emulação também ajuda quando precisa esperar.
   Cada faixa aplica os comandos sempre na ordem de publicação => **saída bit a bit idêntica** com 0, 1, 2, 3, 4 ou 8 threads.
3. **Hazards de textura**: bitmap de tiles 16x16 lidos como textura/CLUT por comandos ainda na fila; escrita nativa na VRAM sobre esses tiles força esvaziar
   a fila (também antes de fill, copy, replicação e exibição). Inclui checagem por triângulo dentro de `tri()` (corrigiu uma corrida entre os dois triângulos de um quad).
4. **Conversão RGB555->RGBA vetorizada** em `psx_frame_rgba[_ex]` (idêntica à tabela anterior).
5. **App**: Configurações > Gráficos > "Threads de renderização" (Automático, Desligado, 2, 3, 4). Preferência `rthreads`; `Native.setRenderThreads/renderThreads`.
   Automático = clamp(núcleos-2, 0, 4); variável de ambiente `PS1_HR_THREADS` vale para testes.
6. Testes novos: `tests/hrfeat.c` (regressão por recurso), `tests/hr_regression.sh` (0 vs 4 threads), `PS1_SCALE` e `[TEMPO]` em `emu_test`.

## Resultados medidos (x86, clang, sandbox de 2 núcleos; **ARM não foi medido**)
| carga (1 thread) | ganho vs v14 |
|---|---|
| polígonos gouraud | ~3x |
| mistura completa | ~1,65x |
| texturizados | ~1,3–1,4x |
Threads: o ganho adicional depende dos núcleos. O sandbox tem só 2 núcleos (com mais workers que núcleos fica *mais lento*, o que não ocorre no aparelho,
onde Automático usa até 4). Estimativa de balanceamento: 95–98% de eficiência, ~3,9x teórico com 4 workers.

## Verificação
- VRAM nativa idêntica à v13. Espelho idêntico ou ≤1 nível à v13, exceto a mudança intencional abaixo.
- Saída idêntica para 0–8 threads (3 classes de carga do gpubench, 4 combinações do hrfeat, BIOS em 720p) e idêntica ao agendamento estático anterior.
- GCC ThreadSanitizer: nenhum aviso.

## Mudança de comportamento
O espelho agora **limita a cor modulada a 0–255 antes** da mistura semitransparente (como o hardware). A v13 misturava sem limitar e clareava demais os modos 0/3.
O caminho nativo não foi alterado (ainda mistura sem limitar nesses casos).

## Limites conhecidos
- Não compilei nem rodei no Android/aparelho (sem SDK/emulador aqui). O código C compila com clang x86 e foi verificado em AArch64 só por compilação cruzada (NEON gerado).
- Spans texturizados são limitados pela busca de texel escalar.
- O custo do CPU emulado (interpretador MIPS) não mudou: jogos limitados por CPU não ganham com isto.
