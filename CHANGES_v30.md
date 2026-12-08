# AuronSx1 v30 — botão hambúrguer + menu lateral com "Iniciar BIOS" (Memory Card)

Base: **v29**. Mudanças: `emu/cd.c`, `emu/psx.c/.h`, `emu/emu.h`, JNI (`native-lib.cpp`), `Native.java`, `MainActivity.java`, `LibraryView.java` e duas classes novas: `MenuButton.java` e `MenuDrawer.java`. GPU, CPU, SPU e controles não mudaram.

## O que você pediu
O botão de três barras (hambúrguer) e, dentro dele, um menu lateral "mais vazio", como o da imagem, com a função **BIOS** para entrar direto na BIOS e no gerenciador de Memory Card do emulador.

## O que foi feito
**Botão hambúrguer** (`MenuButton`): três barras brancas sobre fundo escuro arredondado, desenhado no canvas (sem arquivo de imagem).
- Na **biblioteca**: fica no canto esquerdo da barra de cima, antes do título.
- **Durante o jogo**: botão flutuante, **centralizado no topo** (escolhi o centro para não ficar em cima dos ombros L1/L2/R1/R2 da tela). Respeita o entalhe da câmera. Some quando a biblioteca, as configurações ou o próprio menu estão abertos. Também dá para abrir com o botão Voltar do Android.

**Menu lateral** (`MenuDrawer`): gaveta que desliza da esquerda, fundo marrom-escuro, cantos arredondados, "pílula" marrom no item apertado, ícones de traço fino. Toque fora ou Voltar fecha. Itens (só o essencial):
1. **Biblioteca de jogos**
2. **Iniciar BIOS (Memory Card)**
3. **Reiniciar jogo** (só aparece com jogo/BIOS rodando)
4. **Configurações**
5. **Sair**

Abrir o menu com jogo rodando **pausa** a emulação; fechar retoma (também ao voltar das Configurações). O antigo diálogo de lista (`menu()`) foi substituído por esta gaveta. "Trocar pasta" e "Trocar BIOS" continuam na barra da biblioteca.

**Iniciar BIOS**: tira o disco (fecha o arquivo), reinicia o console e roda a BIOS sem disco. A BIOS então mostra o **menu principal (Memory Card / CD Player)**, e de lá o gerenciador de Memory Card (copiar/apagar saves). O cartão é o `memcard1.mcr` do emulador, o mesmo dos jogos.

## Mudança no núcleo (necessária para isso)
Sem disco, o CD-ROM respondia "tampa fechada, sem disco" e a BIOS parava em "Please insert PlayStation CD-ROM", sem chegar ao menu. Agora, **sem disco**, o status do CD informa **tampa aberta** (bit 0x10, como no console real com a tampa aberta), e a BIOS vai ao menu principal. `cd_eject()` / `psx_eject_disc()` / `Native.ejectDisc()` são novos. **Com disco, o comportamento é idêntico ao da v29** (conferido: `fastboot_conf_test`, `cdseq`, `cdda_toc_test` passam).

## Verificação (honesta)
- **Verificado no PC** (teste sem interface, BIOS SCPH1001, sem disco): a BIOS chega ao **MAIN MENU com MEMORY CARD / CD PLAYER** e, escolhendo Memory Card, ao gerenciador. Conferi por capturas de tela do VRAM.
- Regressões que passam: `fastboot_conf_test.sh`, `cdseq_test`, `cdda_toc_test` (55 verificações, 0 falhas), `padtest`, `PadMathTest`, e a checagem de sintaxe do JNI com `clang++`.
- **NÃO verificado**: a parte Android (`MenuButton`, `MenuDrawer`, ligações em `MainActivity`/`LibraryView`). Não tenho Android Studio, aparelho nem `android.jar` aqui, então **não compilei nem rodei**. O `javac` só acusa símbolos do Android (esperado); não há erro de tipo nas minhas classes. Layout, animação, posição do botão e o pausar/retomar precisam ser testados no aparelho. **Compile e me mande qualquer erro ou ajuste visual.**
- O visual segue o modelo (cores, cantos, ícones, "pílula"), mas é uma interpretação minha: não é cópia de pixel.

## Limitações
- Com "Iniciar BIOS" o **boot rápido é ignorado** (não há disco). Para voltar a um jogo, escolha-o na biblioteca.
- Sem disco, o "CD Player" da BIOS mostra a tampa aberta; nada a tocar.
- Se a BIOS ainda não foi selecionada, "Iniciar BIOS" leva à biblioteca com o aviso para selecionar.

## Se quiser mudar
Posição do botão no jogo (hoje topo-centro; dá para trocar para o canto esquerdo em `MainActivity` — `Gravity.CENTER_HORIZONTAL` e `applyInsets`), largura da gaveta (84% da tela, máx. 340 dp, em `MenuDrawer.applyLayout`) e os itens (em `MenuDrawer`).
