# ps1emu v12 — correção de falhas ao fechar/reabrir + relatório de falhas

## Problema relatado
Ao fechar o emulador e abrir de novo, o app não abria ("o app apresenta falhas").

## O que foi investigado
Sem o log do aparelho não foi possível reproduzir a falha exata, então foi feita uma auditoria completa do que sobrevive entre uma
execução e outra. Núcleo em C (BIOS, disco, cartão de memória, reinício) testado sob ASan/UBSan: 8 ciclos de abrir/reiniciar no mesmo
processo, cartão de memória válido/truncado/lixo/inexistente, BIOS inválida, 16 cortes de CHD e 120 CHD corrompidos, arquivos que não são
disco: nenhum erro de memória. Os pontos frágeis estavam no ciclo de vida do app e na leitura dos arquivos da biblioteca (abaixo).

## Correções
### Fechar e reabrir (MainActivity / GameLibrary)
- `onDestroy` agora para a leitura de seriais e capas (antes ela continuava em segundo plano, chamando código nativo enquanto a nova
  abertura reiniciava a BIOS e o cartão), espera a thread de áudio terminar, para a emulação, fecha os arquivos e, se o app está
  fechando de verdade, encerra o processo: a próxima abertura começa do zero.
- Áudio: não pode mais ficar com duas threads/AudioTracks vazados nem derrubar o app; se não conseguir abrir o áudio, segue sem som.
- O jogo pausa ao ir para segundo plano (Home, trocar de app, tela apagada) e continua ao voltar.
- Executores de capas/seriais encerrados não geram mais exceção.

### Recuperação automática (não entra mais em ciclo de falha)
- A etapa da inicialização (interface, cartão de memória, BIOS, pasta de jogos) é gravada em disco antes de cada passo. Se o app cair, na
  abertura seguinte ele desfaz só o que provavelmente causou a queda: refaz o cartão (o antigo fica em `memcard1.bad`), ou pede a BIOS
  ou a pasta de novo, com a mensagem do motivo.
- Leitura do serial de cada jogo: o arquivo que estava sendo lido é marcado antes; se o app cair nessa leitura, o arquivo é marcado como
  "sem serial" e nunca mais é lido. Um arquivo de disco defeituoso não derruba mais o app a cada abertura.

### Relatório de falhas (CrashLog.java + native-lib.cpp)
- Qualquer falha Java ou nativa (SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL) é gravada com pilha, PC do jogo e estado do emulador.
- Na abertura seguinte aparece "O app fechou inesperadamente" com o relatório e o botão **Copiar relatório**. Se a inicialização falhar por
  uma exceção, a tela de erro mostra a pilha com o mesmo botão.

### Cartão de memória (sio.c)
- Gravação atômica (arquivo temporário + rename): fechar ou matar o app no meio da gravação não deixa mais o cartão truncado (isso apagava as saves).

### Outros
- spu.c: deslocamento de valor negativo (comportamento indefinido apontado pelo UBSan) corrigido.

## Verificação
- Núcleo: ASan/UBSan (acima) e tratador de falhas nativas testado no Linux provocando um SIGSEGV (relatório correto, processo termina normal).
- Java: sintaxe e símbolos conferidos com o compilador do JDK (só ficam sem resolver as classes do Android). NÃO foi compilado com o
  Gradle nem testado num aparelho.
- Se a falha acontecer de novo, abra o app, toque em "Copiar relatório" e envie o texto: ele diz exatamente onde está o erro.
