# AuronSx1 v31 — Renderização widescreen (campo de visão maior em jogos 3D) na aba Gráficos

Base: **v30**. Mudanças: `emu/gte.c`, `emu/bus.c`, `emu/psx.c/.h`, `emu/emu.h`, `emu/emu_test.c` (só teste), JNI (`native-lib.cpp`), `Native.java`, `GameView.java`, `SettingsView.java`, `MainActivity.java`. Teste novo: `tests/gte_ws_test.c`.

## O que você pediu
A opção **"Widescreen Rendering — Aumenta o campo de visão de 4:3 para a proporção de tela escolhida em jogos 3D"** (a da imagem, do DuckStation), na aba **Gráficos**.

## Como funciona (o método do DuckStation)
O PS1 desenha em 4:3. Só esticar a imagem para 16:9 deixa tudo largo, sem ver nada a mais. Aqui o **GTE** (a unidade que projeta o 3D na tela, instruções `RTPS`/`RTPT`) multiplica o **X projetado** por **(4/3) ÷ proporção exibida** em torno do centro de projeção (OFX): 16:9 → 0,75; "Preencher a tela" → a proporção real do aparelho (ex.: 20:9 → 0,6); 4:3 → sem efeito.
O quadro de 4:3 que o jogo desenha passa a conter uma cena mais larga (comprimida), que o `GameView` mostra esticada na proporção escolhida: proporções corretas e **campo de visão maior** nas laterais.
- As **flags** do GTE continuam as da posição original (a lógica do jogo não muda); só o X de saída usa a posição escalada.
- Só o **3D** é corrigido. Menus 2D e vídeos (FMV) **não são alargados**: o núcleo detecta se o quadro atual é 3D (≥ 6 projeções `RTPS` no quadro, mantido por 30 quadros; vídeo em 24 bpp nunca conta) e, com a opção ligada, o app mostra **menus 2D e FMV em 4:3 com faixas pretas** e só o 3D na proporção larga.
- Vale também com resolução interna alta e com qualquer um dos dois núcleos de CPU. Efeito imediato (sem reiniciar). Preferência salva (`widescreen`).

## Interface
Aba **Gráficos**, logo abaixo de "Proporção da tela": interruptor **"Renderização widescreen"**, desligado por padrão, com a descrição em português e os avisos abaixo. O texto da opção "16:9" agora aponta para ele (antes dizia que o jogo "não ganha campo de visão extra").

## Limitações (as mesmas do DuckStation)
- O jogo **ainda corta objetos com a vista 4:3 dele**: objetos nas bordas laterais podem aparecer tarde (pop-in). Depende do jogo.
- **HUD 3D / sprites posicionados pelo GTE** podem ficar esticados. HUD 2D comum não muda (e fica esticado só enquanto o quadro for 3D).
- Jogos que não usam o GTE para o 3D (renderizador próprio) não ganham campo de visão; o app os mostra em 4:3.
- Com o interruptor ligado, o app alterna entre 4:3 (2D/vídeo) e a proporção larga (3D) conforme o jogo; a troca ocorre ~0,5 s depois que o 3D acaba.

## Verificação — leia
Tudo no PC (x86-64, gcc), BIOS SCPH1001. Tomb Raider (USA, Rev 1) e Bugs Bunny: Lost in Time. Imagens em `imagens/ws_*.png` (4:3 normal à esquerda, widescreen à direita).
- **Tomb Raider e Bugs Bunny com fator 0,75:** o campo de visão cresce nas duas laterais (portas, placas, tronco e muro que não existiam em 4:3 aparecem) e a Lara/o Bugs mantêm as proporções. Também em 720p interno.
- **Desligado = idêntico ao anterior:** quadro 4150 do Tomb Raider com o mesmo hash (`9414f765269e`) e áudio com o mesmo MD5 da versão anterior. `tests/gte_ws_test.c` (40 000 entradas aleatórias de `RTPS`/`RTPT`, inclusive valores extremos): o hash dos registradores do GTE com o recurso **desligado** é **igual ao do `gte.c` da v30** (`299235b5e4f2e318`).
- **Ligado:** o mesmo teste confere (2,67 milhões de verificações, 0 falhas) que só o **X** do SXY muda, no valor esperado (±2), com Y, SZ, IR, MAC e FLAG idênticos; saturação em −0x400..0x3FF; o fator é limitado a 0,5..1.
- **Núcleo antigo × núcleo em blocos com o recurso ligado** (Tomb Raider, 4200 quadros): quadros e áudio idênticos.
- **Detector de 3D**, Tomb Raider: abertura em vídeo e carregamentos = 2D (4:3); menu em anel e fase = 3D. (A BIOS também conta como 3D no giro do logo, por usar o GTE.)
- Regressões que passam: `cpufuzz` (8 sementes), `cpueq_test` (Tomb Raider), `gpuspec_test`, `framedirty_test`, `hr_regression.sh`, `fastboot_conf_test.sh`, `cdda_toc_test`, `cdseq_test`, `padtest`; sintaxe das funções JNI novas checada com stub.
- **NÃO verificado:** a parte Android (o interruptor, `GameView`, a ligação em `MainActivity`). Não há `android.jar`, Android Studio nem aparelho aqui; o `javac` aceita a sintaxe (os únicos erros são classes do Android ausentes), mas **não compilei o APK nem vi a tela de configurações**. O cálculo do fator por proporção ("Preencher a tela") e a troca 4:3 ↔ larga são lógica nova do `GameView` testada só por leitura, não em execução. Outros jogos (Crash, etc.) não foram testados.
