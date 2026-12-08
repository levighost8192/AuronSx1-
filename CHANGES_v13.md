# ps1emu v13 — resolução interna real (aba Gráficos): 240p até 4K

Base: v12 (correções de crash mantidas). Mudanças só em `gpu.c`, `psx.c/.h`, `emu.h`, `native-lib.cpp`, `Native.java`, `GameView.java`,
`SettingsView.java`, `MainActivity.java`.

## O que é
Configurações → aba **Gráficos** → **Resolução interna**: 240p (nativa), 480p (2×), 720p (3×), 1080p (4,5×), 1440p (6×), 4K (9×).
É renderização de verdade, não esticar a imagem: cada triângulo, sprite, retângulo e linha é desenhado também numa cópia ampliada do
quadro, com os vértices na escala escolhida. Resultado: bordas sem serrilhado, linhas e sprites nítidos. Vale na hora (aplicado entre
quadros) e fica salvo.

## Como funciona (gpu.c)
- A VRAM nativa de 1024×512 continua existindo e sendo desenhada **exatamente como antes** (texturas, paletas, uploads, cópias, leituras).
- Com escala > 1× existe também um **espelho** (`hr`) com (escala × VRAM). Cada primitiva vai para os dois; no espelho os vértices são
  ampliados e as texturas são amostradas da VRAM nativa (texels nítidos, como no PS1). A saída de vídeo mostra o espelho.
- O que chega por upload/cópia sem detalhe (texturas, quadros de vídeo) é replicado para o espelho **só quando alguém precisa**
  (desenhar por cima ou exibir), controlado por ladrilhos de 16×16 — não há custo para texturas que nunca aparecem na tela.
- Escalas fracionárias (4,5×) usam blocos de 4/5 pixels alternados; cópias VRAM→VRAM e preenchimentos respeitam isso.
- Vídeos FMV (24 bpp) e tela desligada saem no tamanho original (o GL amplia). Imagens maiores que o limite de textura do aparelho
  ou de ~8,3 Mpx saem subamostradas por passo inteiro (ex.: 640×480 em 4K → 2880×2160).
- Memória do espelho: 240p 0 · 480p 4 MB · 720p 9 MB · 1080p 21 MB · 1440p 38 MB · 4K 85 MB (+ buffers de quadro). Se faltar memória
  o núcleo volta sozinho para 240p (`Native.resolutionApplied()`).

## Verificação (sem BIOS; harness em tests/)
- **240p idêntico ao anterior**: 3 × 40 000 primitivas aleatórias → 0 pixels diferentes da v4; quadro de saída com o mesmo hash.
- Com o espelho ligado a **VRAM nativa continua idêntica** (0 pixels diferentes) em 480p/1080p, em todas as classes de primitiva.
- ASan/UBSan limpos em todas as escalas (6 escalas × 3 classes, incluindo primitivas grandes).
- Saída de vídeo: tamanhos 640×480, 960×720, 1440×1080, 1920×1440, 2880×2160 e conteúdo igual à replicação exata do nativo.
- Cena de teste (`tests/hrscene.c`): triângulos, quad texturizado girado, sprite, linha e retângulo em 3× — bordas nítidas.
- **Java e execução no aparelho NÃO foram testados aqui** (sem Gradle/aparelho/BIOS).

## Custo (importante)
O renderizador é por software (CPU): o custo por primitiva cresce com o quadrado da escala. Medido no PC (primitivas mistas):
240p 4,7 µs · 480p 20 µs (4×) · 720p 38 µs (8×) · 1080p 76 µs (16×) · 1440p 121 µs (26×) · 4K 286 µs (61×).
No celular tende a ser mais lento. Sugestão: 480p é o ponto bom; 720p em aparelhos fortes; 1080p+ só para testar.

## Limitações conhecidas
- Texturas continuam na resolução original (sem filtragem). Possível próxima fase: filtro de textura.
- Vértices continuam inteiros do GTE (sem PGXP), então polígonos 3D ainda "tremem" levemente como no PS1.
- Primitivas desenhadas fora da VRAM (wrap de coordenadas) usam só a versão nativa.
