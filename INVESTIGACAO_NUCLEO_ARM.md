# Investigação: núcleo ARM nativo para o ps1emu

## 1. O núcleo já é ARM nativo
O núcleo em C (`emu/`) é compilado pelo NDK (clang) para arm64-v8a; não há camada Java/interpretada no caminho quente. "Fazer um núcleo ARM" só tem
sentido para (a) usar NEON explicitamente, (b) usar mais núcleos, (c) trocar o interpretador de CPU por um recompilador dinâmico (dynarec) ou
(d) mover a rasterização para a GPU (OpenGL ES / Vulkan).  `-O3` não deu ganho sobre `-O2`.

## 2. Onde o tempo vai em 720p
O espelho em alta resolução custa ~8,7 ns/pixel (v13) e escala com s². Em 720p a rasterização do espelho domina o quadro;
CPU MIPS, GTE, SPU e a VRAM nativa 1024x512 são constantes e pequenos em comparação.

## 3. Opções avaliadas
| opção | ajuda no 720p? | esforço | risco | situação |
|---|---|---|---|---|
| NEON (vetores do clang) nos spans | sim: 1,3–3x por thread | médio | baixo | **feito (v15)** |
| Threads por faixas, agendamento dinâmico | sim: até ~núcleos-2 (≤4x) | médio | médio (corridas) | **feito (v15)**, determinístico, TSan limpo |
| Dynarec MIPS->AArch64 | **não** para raster; sim para jogos limitados por CPU (2–4x no CPU) | muito alto | alto (JIT em Android, W^X, cache, IRQ/GTE exatos) | recomendado só se o CPU virar gargalo |
| Renderizador OpenGL ES / Vulkan para o espelho | **sim, a solução definitiva** (custo ~independente da escala, 1080p+ viável) | muito alto | médio | roadmap |
| Reduzir trabalho (pular espelho em quadros muito pesados, escala dinâmica) | parcial | baixo | baixo | possível extra |

## 4. Recomendação
1. Usar a v15 (NEON + threads). Em aparelho com 8 núcleos (moto g05), espera-se ganho claro em 720p, mas **não medi em ARM**; peço medir com `Threads=Desligado`
   vs `Automático` e reportar o FPS.
2. Se ainda for lento: renderizador GLES no espelho. Pontos difíceis: VRAM como textura 1024x512 com leitura de volta (CPU lê a VRAM), máscara de bit, dithering,
   semitransparência de 4 modos sem leitura do framebuffer (usar blend equation + passes ou `GL_EXT_shader_framebuffer_fetch`), texturas com CLUT (shader com lookup),
   ordem exata de desenho. Mantém-se a VRAM nativa por software para exatidão e usa-se a GPU só para a imagem ampliada.
3. Dynarec só depois, e só se o perfil mostrar o CPU como gargalo em resolução nativa.

## 5. Ressalvas
Sem SDK/aparelho aqui: números são de x86 (clang). Spans texturizados limitados por busca de texel escalar (NEON não tem gather). O agendamento dinâmico foi validado
quanto à correção, mas o ganho real em big.LITTLE precisa ser medido no aparelho.
