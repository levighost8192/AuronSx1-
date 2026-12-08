# ps1emu v16 — estatísticas na tela (FPS, CPU, GPU, resolução) no estilo do PCSX2

Base: v15. Novas opções em **Configurações > Geral > Estatísticas na tela** (4 chaves, todas desligadas por padrão):

| chave | mostra | exemplo |
|---|---|---|
| Mostrar FPS | quadros por segundo da emulação | `59.9 FPS` |
| Mostrar uso da CPU | % do tempo real que a emulação gasta fora do desenho (CPU do PS1, GTE, SPU, DMA...) | `CPU: 18.4%` |
| Mostrar uso da GPU | % do tempo real gasto desenhando, montando o quadro ou esperando o desenho terminar | `GPU: 42.1%` |
| Mostrar resolução | resolução do jogo · resolução interna desenhada (escala) | `320×240 · 960×720 (3×)` / `320×240 (nativa)` |

As escolhas ficam salvas (preferência `osd`, máscara de bits) e valem ao voltar ao jogo.

## Estilo (PCSX2)
Fonte **Roboto** (peso Medium) embutida no app (`assets/fonts/Roboto.ttf`, licença OFL em `OFL.txt`), texto branco com sombra preta, sem caixa de fundo,
alinhado à direita no canto superior direito, respeitando entalhe/barras. Se a fonte não carregar, usa a `sans-serif-medium` do sistema. O overlay não
captura toques (os controles na tela continuam funcionando por baixo). Prévia (montagem de imagem, não captura do app): `OSD_previa.png`.

## Como é medido (só roda com alguma chave ligada; desligado não custa nada)
- Janela de ~0,5 s na thread de emulação (`native-lib.cpp`). CPU e GPU são % do tempo real decorrido (o tempo dormindo até o próximo quadro não conta);
  100% = no limite. Assim, a soma CPU+GPU perto de 100% significa que o aparelho não segura 60 FPS.
- GPU = tempo da thread de emulação nos comandos de desenho (cronômetro em `gp0_exec`, `emu/gpu.c`) + conversão do quadro (que inclui esperar as threads
  de renderização). Com threads, o trabalho feito em paralelo nos outros núcleos **não entra** (isso é proposital: mostra o que limita o FPS).
  Em teste com a BIOS a 720p: 1 thread ≈ 55% do `run_frame` em desenho; com 3 threads a parte síncrona cai para ~14%.
- Resolução do jogo = tamanho exibido pelo GP1 (ex.: 320×240, 640×480 entrelaçado); a interna = tamanho do quadro desenhado.

## Arquivos
`emu/gpu.c` (+`emu.h`): `gpu_prof_enable/take`. `emu/psx.[ch]`: `psx_prof_enable/take`, `psx_display_size`. `native-lib.cpp`: `Native.setStats(boolean)`,
`Native.stats(double[9])`. Java: `StatsOverlay.java` (novo), `SettingsView.java` (seção + `Listener.onOsd`), `MainActivity.java` (overlay, prefs, ligação),
`Native.java`. `emu_test`: `PS1_PROF=1` imprime a divisão desenho/resto.

## Verificação
Regressão do espelho (0 vs 4 threads) e quadro da BIOS a 720p idênticos com o cronômetro ligado/desligado. `native-lib.cpp` compila com o `jni.h` real; `StatsOverlay`
foi checado por tipos contra stubs do Android. **Não rodei no aparelho/Android** (sem SDK): o visual real e a medição em ARM precisam de teste seu.
