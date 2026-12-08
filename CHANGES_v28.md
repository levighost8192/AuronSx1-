# AuronSx1 v28 — corrige os polígonos esticados/estourados na borda direita (Bugs Bunny: Lost in Time)

Base: v27 (sua v26 com o núcleo de CPU em blocos + CD-DA em `.cue`/`.chd`). Mudança só na GPU (`emu/gpu.c`) e um teste novo.

## Sintoma
Nos prints do celular: cenário com pedaços de geometria "quebrada" na borda direita da imagem (faixas verticais, triângulos esticados, texturas no lugar errado). No headless reproduzi exatamente isso (quadro 4650 da fase "Nowhere"), em 240p e em alta resolução.

## Causa
O jogo renderiza na **metade direita da VRAM**: área de desenho x 512–1023, y 256–495, com **offset de desenho (768, 376)**. Um vértice cru de 257 (um pouco além da borda da imagem) vira 1025 depois do offset, isto é, **um pouco fora da área de desenho**.
A v22 truncava a soma `coordenada + offset` a 11 bits com sinal (`vtx`) já na leitura do vértice: 1025 virava **-1023**. O triângulo passava a ligar -1023 a ~1011: ou era descartado pela regra de tamanho 1023×511 (sumia geometria), ou ficava com arestas absurdas (os "espetos").
A escolha da v22 tinha sido anotada como "segue a documentação e o que lembro", sem nenhum jogo comercial para confirmar.

No Mednafen (conferi o código `gpu_polygon.cpp`) só a coordenada **crua** tem 11 bits com sinal; o offset é somado **sem truncar de novo**; a geometria do triângulo e a regra 1023×511 usam as coordenadas somadas; o truncamento de 11 bits acontece por pixel, o que, com a área de desenho dentro de 0..1023, equivale a recortar.

## O que mudou
- `emu/gpu.c`: nova `vtxp()` (`sext11(cru) + offset`, sem segundo truncamento) usada nos vértices de **polígonos** e **linhas/polilinhas**. A regra de tamanho máximo (1023×511) passa a ser medida com essas coordenadas (como o hardware).
  **Retângulos continuam como antes** (origem truncada a 11 bits), o que o teste existente exige.
- `tests/gpuspec_test.c`: novo `test_poly_offset_no_wrap` com a mesma situação do jogo (área 512..1023 × 256..495, offset 768/376, triângulo e linha que passam de 1023): confere que a parte visível é desenhada e que nada aparece fora do triângulo.
  **Falha em 3 verificações com a GPU da v27 e passa com a v28.**

## Verificação — leia
Tudo no PC (x86-64, gcc), BIOS SCPH1001:
- **Bugs Bunny: Lost in Time**, mesma sequência de botões antes/depois: o quadro 4650/4800 com a borda direita quebrada fica limpo; em alta resolução (480p interno) também. Joguei mais ~3000 quadros (andando, pulando, correntes, água, pausa): 25 quadros sem anomalias. Imagens em `imagens/bb_*.png`.
- **Tomb Raider** (`.cue`): quadro 4150 com o **mesmo hash** de antes (a correção só muda polígonos que passam de ±1023 depois do offset).
- `gpuspec_test` (com o caso novo), `framedirty_test` (3 sementes, 0 divergências) e `hr_regression.sh` passam. Os testes de CPU/CD/CHD/FLAC da v27 não foram afetados (a mudança é só em `gpu.c`).
- **Não verificado:** APK/aparelho (os prints são seus, a reprodução foi no núcleo para PC). Jogos de fases anteriores (Crash Bandicoot 2, Crash Team Racing) **não estão disponíveis agora**: se algum deles dependia do truncamento antigo, a diferença só aparece com offset + vértice além de ±1024, e eu não consegui testar.
  O DuckStation (numa correção antiga) também trunca o vértice somado; o Mednafen não. Segui o Mednafen porque, neste jogo real, o truncamento reproduz o defeito e a regra do Mednafen corrige.
- **Limite conhecido:** o truncamento "por pixel" do hardware para x < -1024 (que reaparece em x positivos) não é emulado; só afetaria primitivas com offset muito negativo e vértice cru perto de -1024.
