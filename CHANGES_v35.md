# AuronSx1 v35 — Aba "Sistema" + velocidade de emulação de 1% a 300%

Base: **v34**. Novos: `emu/timestretch.h`, `tests/speed_test.c`, `tests/speed_test.sh`, `tests/jni/SpeedJniTest.java`.
Alterados: `emu/spu.c`, `emu/psx.c/.h`, `emu/emu.h`, `native-lib.cpp`, `Native.java`, `SettingsView.java`, `MainActivity.java`, `GameSettings.java`, `tests/GameSettingsTest.java`.

## O que mudou para o usuário
- **Configurações → aba "Sistema"** (as 4 abas agora dividem a largura da tela). Nela:
  - **Velocidade da emulação (limitador de quadros): 1% a 300%.** Controle deslizante com marca e "ímã" em 100%, botões **−/+** (de 1 em 1; segurando repete e acelera), atalhos **25 · 50 · 75 · 100 · 150 · 200 · 300 %** e o valor grande na tela com os quadros/s equivalentes (ex.: 200% ≈ 120 quadros/s). Vale na hora, inclusive com o jogo rodando.
  - **Boot rápido** (movido da aba Geral para cá).
- **A velocidade é real**: o núcleo continua rodando exatamente os mesmos ciclos por quadro; só o ritmo dos quadros muda. Então o jogo inteiro (movimento, lógica, música, vídeos FMV) anda na velocidade escolhida. Se o aparelho não alcançar o valor pedido, roda o mais rápido que conseguir.
- **O som acompanha sem mudar o tom** (esticamento de tempo WSOLA). A velocidade usada pelo som é a **medida de verdade** (amostras produzidas por amostra tocada), então continua sem estalos mesmo que o aparelho fique abaixo do pedido. Abaixo de ~20% o som é silenciado. Em 100% o caminho de áudio é exatamente o de antes (inalterado).
- **Por jogo**: a velocidade é mais um ajuste personalizável por jogo (segurar o jogo na biblioteca → Sistema), com o marcador ●; a global é a da engrenagem da biblioteca.

## Detalhes técnicos
- `native-lib.cpp`: `g_speed` (1..300). Intervalo entre quadros = 16,667 ms × 100 / velocidade (5,56 ms a 300%, 1,67 s a 1%). O relógio recomeça ao mudar a velocidade e a espera é feita em fatias de ≤ 20 ms: parar o jogo ou voltar a 100% responde na hora mesmo a 1%.
- `spu.c`/`timestretch.h`: esticador WSOLA (salto de 512 quadros, busca ±256 por correlação, crossfade), sem alocação e sem libm. Taxa = velocidade medida (janela ~0,37 s) corrigida pelo nível do buffer; reserva do buffer proporcional à taxa.
- Os estados salvos não dependem da velocidade.

## Verificação
- `sh tests/speed_test.sh` (sem BIOS): 162 verificações. Esticador com senoides de 220/440/1000 Hz em 10 razões (0,25× a 3×): consumo de entrada = razão × saída (±2%), **tom preservado** (±3%), sem estalos, volume (RMS) preservado, subfluxo tratado, razão variável. Simulação do SPU em tempo virtual (produtor a S× e consumidor real) para 25/50/75/150/200/300%, aparelho mais lento que o pedido (300→160%, 200→70%) e queda no meio (200→120%): sem faltas de som, sem saltos, velocidade medida ±6%, buffer limitado. Mutações propositais (correlação, razão, crossfade, reserva, medição) são detectadas (a de crossfade não, porque a senoide emenda sem estalo mesmo com corte seco).
- Núcleo real via JNI (`tests/jni/SpeedJniTest.java`, BIOS + disco): quadros/s medidos = 6,0 / 15,0 / 30,0 / 45,0 / 59,9 / 90,0 / 119,8 / 180,1 para 10/25/50/75/100/150/200/300%; 1%→100% volta a 60 fps; parar a 1% leva 10 ms.
- Regressões: save states (determinismo, outro processo, erros), `gamesettings_test.sh` (39 verificações, inclui velocidade 1..300 e valores inválidos) e fluxo de sessões JNI continuam OK.
- **Não foi possível compilar/rodar o app Android completo aqui (sem SDK)**: a tela (aba Sistema, slider, botões) foi conferida por compilação parcial com stubs e revisão; precisa ser testada no aparelho (principalmente o arrastar do controle e o visual).
