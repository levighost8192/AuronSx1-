# ps1emu v22 — polígonos e VRAM sem glitches

Base: v21. Auditei o rasterizador (triângulos, quads, retângulos, linhas, polilinhas) e as operações de VRAM contra a especificação do PS1 (psx-spx, documento que consultei de novo nesta fase) e contra o comportamento que Mednafen/DuckStation descrevem. Em vez de só ler o código, escrevi **referências independentes e simples** (teste de ponto "top-left", mistura em 5 bits escrita à parte) e comparei a GPU com elas: a v21 **falhava 16 verificações**; a v22 passa todas.

**O que não consegui testar:** nenhum jogo comercial, nada em ARM/aparelho. As escolhas de comportamento (ordem da mistura em 5 bits, arredondamento/empate das linhas, truncamento de vértice em 11 bits) seguem a documentação e o que lembro dos outros emuladores — não foram conferidas contra hardware real.

## Bugs corrigidos (nativo exato **e** espelho em alta resolução)
1. **Regra top-left invertida nos triângulos** (`gpu.c: tri_setup`): as bordas "dona do pixel" estavam trocadas, então polígonos saíam 1 px deslocados e quads vizinhos deixavam frestas/sobreposição. Agora a cobertura bate com a referência independente (inclusive com triângulos pequenos, finos e quad = 2 triângulos sem pixel duplicado nem buraco).
2. **Modulação sem saturar** na mistura semitransparente do nativo: `(textura × cor) >> 7` agora satura em 255 antes de misturar (cores > 80h ficavam com cor errada/estouro).
3. **Mistura semitransparente em 5 bits** (`blend5`, e `span_impl` no espelho): saturar 0..255 → `>>3` → misturar em 5 bits (média com piso; soma/subtração saturam em 0..31; modo 3 soma `f>>2`). Corrige arredondamento do modo SUB e diferenças entre nativo e espelho.
4. **Polilinhas (GP0 48h/4Ah/58h/5Ah) não desenhavam nada**: agora desenham segmento a segmento, terminador `(w & F000F000) == 50005000` (a partir de 2 vértices), gouraud e semitransparência.
5. **Linhas**: limite de distância corrigido (`dx>1023 || dy>511` não desenha, como no hardware); posição dos pontos por arredondamento ao mais próximo (empate para baixo quando o delta é negativo) — mesma função (`line_len/line_pt`) no nativo e no espelho, então eles não divergem mais.
6. **Cópia VRAM→VRAM ignorava a máscara** (bits E6: "marcar bit 15" e "não sobrescrever se bit 15"): agora cópia com máscara é pixel a pixel e o caminho rápido do espelho só é usado quando não há máscara/wrap/sobreposição.
7. **Área de desenho com Y2 > 511** dava volta na VRAM: agora limitada a 511.
8. **Vértices**: coordenada + offset de desenho truncados em 11 bits com sinal (`vtx`), igual ao hardware, para todos os polígonos e para a origem de retângulos.

## Testes novos
`tests/gpuspec_test.c` — cobertura de triângulo/quad contra a referência; mistura (4 modos) e modulação saturada contra `ref_blend`; polilinhas (gouraud, semi, terminador); máscara na cópia; área de desenho/limites; offset truncado; e **nativo × espelho 2×** em retângulos (idênticos). Passa também sob ThreadSanitizer com 3 threads. A v21 falha 16 verificações desse teste.
```
gcc -O2 -w -I emu tests/gpuspec_test.c emu/gpu.c -o gs -pthread && ./gs      # "gpuspec: tudo OK"
```

## Regressões rodadas na v22 final
- `tests/hr_regression.sh`: 7 ok (saída idêntica com 0 e 4 threads).
- `tests/framedirty_test.c` em escalas 2/6/9 com 0, 1 e 3 threads: 0 divergências, **mesmo hash entre threads**; também limpo sob TSan.
- `tests/cdseq_test.c`, `tests/padtest.c`, `tests/fastboot_conf_test.sh`: OK.
- BIOS (logo) em 240p e 720p comparada com a v21: o logo continua íntegro; diferem só ~0,5% dos pixels, nas bordas diagonais (o deslocamento de 1 px da correção 1).
- `native-lib.cpp`: checagem de sintaxe com clang (x86, stub do JNI) sem erros; não compilei para arm64.

## Limites conhecidos
- Nativo × espelho em **triângulos/linhas** não é pixel a pixel por natureza (o espelho rasteriza em resolução maior); só retângulos em escala inteira foram comparados exatamente. Entre threads a saída é sempre idêntica.
- Quirks que não implementei por falta de como verificar: espelhamento de sprite (flip) em alguns bits de endereço do hardware e o GP0 1Fh (IRQ da GPU).
- Se algum jogo ainda mostrar glitch, o mais útil é: nome do jogo, a tela, e se acontece também em 240p (nativo) — isso separa bug do nativo de bug do espelho.
