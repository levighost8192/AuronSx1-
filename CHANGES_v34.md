# AuronSx1 v34 — Configurações por jogo

Base: **v33**. Arquivos novos: `GameSettings.java`, `tests/GameSettingsTest.java`, `tests/gamesettings_test.sh`.
Arquivos alterados: `MainActivity.java`, `SettingsView.java`, `LibraryView.java`.

## Como usar
- **Segurar um jogo na biblioteca** abre **"Configurações do jogo"** (com o nome do jogo). É a mesma tela de configurações do app, mas tudo o que você mudar ali vale **só para aquele jogo**.
- Cada ajuste que você muda vira uma exceção do jogo e ganha o marcador **●** ao lado do título. O que você não mexeu **continua seguindo as configurações globais** (se você mudar uma global depois, os jogos que não a personalizaram acompanham).
- O botão **"Usar as configurações globais neste jogo"** (no topo) apaga todas as exceções do jogo.
- A **engrenagem da biblioteca** continua abrindo as configurações **globais** (padrão para todos os jogos).
- **Dentro do jogo**, menu (hamburguer) → Configurações abre as configurações **do jogo que está rodando** (o título mostra o nome); as mudanças valem na hora e ficam salvas só para esse jogo. Na BIOS sem disco abre as globais.

## O que pode ser personalizado por jogo
Boot rápido · Resolução interna · Threads de renderização · Proporção da tela · Renderização widescreen · Estatísticas na tela (FPS/CPU/GPU/Resolução) · Desativar segundo analógico · Analógico real (Dual Analog) · Zona morta do controle.
**Não** é por jogo: "Ocultar botões com controle conectado" (é do aparelho; some da tela no modo por jogo).

## Detalhes
- As exceções ficam no armazenamento do app (`gamecfg`), uma chave por jogo: o **serial do disco** (ex. `SCUS-94163`) ou, enquanto o serial não foi lido, o nome do arquivo. Se você configurar um jogo antes do app identificar o serial, as exceções são **movidas automaticamente** para o serial na primeira vez que o jogo abre (nada se perde; renomear o arquivo depois não perde as configurações).
- Ao abrir um jogo o app aplica as configurações dele (exceções + globais); ao iniciar a BIOS sem disco, ou ao desistir de abrir um jogo, volta às globais. Ao voltar do menu da biblioteca para o jogo em andamento, reaplica as dele.
- Só o que mudou é reaplicado ao núcleo (não reinicia a resolução à toa).
- Estados salvos (slots e automático) **não dependem** da configuração: um estado salvo em 480p carrega em qualquer resolução/threads que o jogo use depois (testado).

## Verificação
- `sh tests/gamesettings_test.sh` (só JDK): 30 verificações da lógica (padrões, exceção de um ajuste com o resto seguindo a global, exceção igual à global que persiste, jogos independentes, valores inválidos, reset, chaves serial × arquivo, migração sem sobrescrever, serial do disco ≠ serial da biblioteca). Testado também com mutações (3 de 4 quebras propositais detectadas, a 4ª coberta depois com um teste novo).
- Núcleo real via JNI (`T3`): trocar resolução/threads/boot rápido entre "jogo A" e "jogo B" aplica o valor certo (`resolutionApplied`), carregar estado de 480p em 1080p / nativa / 720p funciona e gera quadro válido, e trocar escala/threads com o jogo rodando não derruba a emulação.
- **Não foi possível compilar/rodar o app Android completo aqui (sem SDK)**: a parte de telas (SettingsView, LibraryView, MainActivity) foi conferida por compilação parcial com stubs (só sobram erros de símbolos que os stubs não têm) e revisão. **Precisa ser compilada e testada no aparelho** — principalmente o toque longo na grade e o visual da faixa "Configurações do jogo".
