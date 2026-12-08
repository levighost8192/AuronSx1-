# ps1emu v11 — engrenagem de configurações + boot rápido

## Novidade para o usuário
- **Engrenagem** na biblioteca ("Meus jogos"), ao lado de Atualizar / Pasta / BIOS (em pé: na linha do título).
  Abre a tela **Configurações** (botão voltar no topo; o botão voltar do Android também fecha). Funciona em pé e deitado.
- Primeira configuração: **Boot rápido**. Ligado, o jogo abre direto, sem o logo e a vinheta de abertura da BIOS
  (o CTR chega na própria tela do jogo ~10 quadros após o reset, em vez de ~700). A BIOS continua sendo necessária.
  Vale ao iniciar um jogo ou em "Reiniciar". A escolha fica salva. Padrão: desligado.
- A biblioteca não mostra mais o arquivo da BIOS (.bin de exatamente 512 KB) como se fosse um jogo.

## Como o boot rápido funciona (núcleo em C)
A BIOS inicia o kernel e entrega o controle ao shell em 0x80030000; o shell é quem mostra o logo, toca a vinheta e confere a licença.
- `cpu.c`: gancho de execução (`hook_pc`): `cpu_run` para quando o PC chega no endereço marcado.
- `fastboot.c` (novo): ao chegar em 0x80030000 lê o ISO9660 do disco, acha o `BOOT = cdrom:\...` no SYSTEM.CNF (ou PSX.EXE),
  carrega o PS-EXE na RAM, ajusta PC/GP/SP e salta para o jogo, como o `Exec()` do shell. Se algo não bater (sem disco, sem
  SYSTEM.CNF, EXE inválido) não altera nada e a BIOS segue o boot normal.
- `psx.c/psx.h`: `psx_set_fastboot(int)`; o gancho é armado em `psx_reset`. `emu_test`: variável `FASTBOOT=1`.
- JNI: `Native.setFastBoot(boolean)`. Arquivos novos no build: `fastboot.c` (Makefile e CMakeLists já atualizados).

## Interface (Android)
- `SettingsView.java` (novo): tela de configurações no mesmo estilo (linhas brancas finas); cada opção é uma linha com título,
  descrição e chave; novas opções entram com uma chamada `addToggle(...)`.
- `LibraryView.java`: botão de engrenagem desenhado em código (sem imagens). `MainActivity.java`: guarda a opção em SharedPreferences
  (`fastboot`), aplica no núcleo ao abrir o app e ao mudar, e trata o botão voltar.

## Verificação
- Linux (BIOS SCPH1001 + CTR .chd): boot rápido dispara no quadro 9 e o jogo vai direto para "Presents" -> copyright -> logo Naughty Dog.
  Boot normal inalterado (~6x tempo real). Com boot rápido ligado e SEM disco, a BIOS segue normal.
- Java: sintaxe conferida com o compilador do JDK (sem o SDK Android só aparecem símbolos do Android não resolvidos).
  NÃO foi compilado com o Gradle nem testado num aparelho.
