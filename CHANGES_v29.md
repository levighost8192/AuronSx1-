# AuronSx1 v29 — controle: analógico que o jogo reconhece + toques mais precisos

Base: **v28** (a que você mandou). Mudanças: `emu/sio.c` (protocolo do controle), `emu/psx.c/.h`, JNI (`native-lib.cpp`), Java (`Pad`, `PadMath` novo, `TouchControls`, `MainActivity`, `SettingsView`, `Native`) e testes. GPU, CPU, CD e o resto não mudaram.

## O problema do analógico ("controle irreconhecível")
Leitura do código da v28: o botão redondo da tela **trocava o tipo do controle** (`setPadType 0 ↔ 1`) no meio do jogo, e o DualShock já **nascia em modo analógico** (ID 0x73). Então:
- o jogo, que já tinha identificado um controle digital (ID 0x41), de repente via outro tipo de controle com o estado zerado (sem a conversa de configuração que jogos DualShock fazem só no início) → "controle não reconhecido";
- em jogos só digitais, o ID 0x73 desde o início também podia não ser reconhecido.

O controle de verdade **nasce em modo digital** (ID 0x41, 2 bytes) e só vira analógico (ID 0x73, 6 bytes) quando o próprio jogo pede (modo de configuração, comandos 43h/44h…) ou quando se aperta o botão Analog. Conferi isso na documentação do hardware (psx-spx) e no comportamento descrito para o DuckStation.

## O que mudou
1. **O app agora emula sempre um DualShock que começa em modo digital** e o tipo nunca muda durante o jogo. Jogos com suporte a analógico ligam o modo sozinhos; jogos digitais veem um controle digital normal.
2. **O botão redondo da tela passou a ser o "botão Analog" de verdade**: só avisa o núcleo que você quer analógico (vale se o jogo não travou o botão com o comando 44h, igual ao controle físico) e troca o que a tela mostra (cruz ↔ analógicos). Se você já estava em analógico quando o jogo faz a primeira conversa com o DualShock, vale na hora.
3. **Jogo que nunca fala com o DualShock** (digital puro): continua vendo um controle digital mesmo com o analógico ligado, e o analógico esquerdo vira a cruz (8 direções). Assim nenhum jogo "perde" o controle.
4. **Nova opção: Configurações → Controles → "Analógico real em jogos antigos (Dual Analog)"** (desligada por padrão). Para jogos antigos que só olham o ID do controle e não configuram nada (se algum não reconhecer o analógico, ligue): aí o botão redondo muda o ID para 0x73 de verdade, como apertar Analog no controle físico. Se um jogo ficar sem reconhecer o controle com ela ligada, desligue.
5. **Bug corrigido no protocolo**: o tamanho da resposta de uma transferência passava a depender do modo *durante* a transferência. Quando o jogo mandava o comando de configuração (5 bytes) com o analógico já ligado, a transferência ficava com tamanho errado e desalinhava a leitura seguinte. Agora o tamanho é fixado pelo ID enviado (como no hardware). Um dos testes novos reproduz isso (verifiquei que ele falha com o bug).
6. **Gamepad físico**: os analógicos agora são sempre enviados como analógicos (antes dependiam do botão da tela); se o jogo vê um controle digital, o núcleo transforma o analógico esquerdo em cruz. Um gamepad que o jogo trata como digital funciona sem apertar nada.

## Precisão dos controles
- **Cruz da tela (D-pad)**: antes eram 4 círculos com buraco no meio e diagonais muito estreitas. Agora é **uma região única de 8 direções** por setores: o dedo que encosta a segura e pode deslizar de uma direção para outra sem soltar; o centro funciona; empurrar quase reto não vira diagonal (cardeais ~53°, diagonais ~37°); zona morta central com histerese (o dedo parado no limite não pisca).
- **Botões de rosto e ombros**: área de toque maior que o desenho e ainda maior enquanto o botão já está apertado (o dedo pode escorregar sem soltar); um dedo no vão entre dois símbolos vizinhos aperta os dois (X+O com um dedo só).
- **Analógico da tela**: a bolinha agora acompanha o dedo até tocar a borda, e esse é o curso total (antes precisava arrastar até a borda do círculo grande para chegar a 100%); zona morta radial pequena com reescala (sem o "degrau" que fazia arrancar).
- **Gamepad físico**: zona morta **radial** com reescala (antes era por eixo e dava um salto ao sair do centro), configurável em Configurações → Controles (Pequena 8% / Média 12% (padrão) / Grande 20%); o analógico direito usa Z/RZ, ou RX/RY quando o controle não tem Z (alguns genéricos); gatilhos aceitam LTRIGGER/RTRIGGER ou BRAKE/GAS; analógico esquerdo → cruz com histerese e 8 direções em jogos digitais (antes: limiar fixo por eixo, sem histerese).
- L3/R3 só chegam ao jogo no modo analógico (como no hardware).

## Verificação (honesta)
- `tests/padtest.c` (reescrito, 40+ verificações): ID e comprimento em cada modo; DualShock nasce digital; comandos 43h/44h/45h/46h/47h/4Ch/4Dh; travar/destravar o botão Analog; "jogo conhece/não conhece o DualShock"; opção "analógico real"; cruz a partir do analógico com zona morta e histerese; reset do console; **mutantes**: com o comprimento da transferência recalculado no meio e com o pedido do usuário ignorado na primeira conversa, o teste falha (conferido).
- `tests/PadMathTest.java` (novo, roda no PC): setores da cruz (largura, simetria, histerese, sem piscar), zona morta radial (contínua, monótona, preserva direção, saturação), byte do PS1.
- BIOS rodando 900 quadros com controle digital × DualShock: **VRAM idêntica**; `fastboot_conf_test.sh` passa também com o DualShock; núcleo de CPU (REF 0 × 1) idêntico; `cdseq`, `framedirty` e checagem de sintaxe do JNI passam.
- **Não verificado**: não tenho Android Studio/aparelho aqui (nem o `android.jar`), então **não compilei nem rodei** `TouchControls`, `MainActivity` e `SettingsView`. Conferi só a sintaxe com o `javac` e que nenhuma das minhas classes novas tem erro de tipo; o resto das mensagens do `javac` são só símbolos do Android. **Compile no Android Studio e me mande qualquer erro.** Toque (cruz por setores, raios dos botões) e gamepad físico precisam ser testados no aparelho: se a cruz ou os botões ficarem sensíveis demais ou de menos, ajusto os números (`0.22/0.15` da zona morta, `1.45` do raio de captura, `1.55/1.8` dos botões). Não testei jogo comercial nenhum.
- Não há luz indicadora de qual modo o jogo está vendo. Se quiser, adiciono um pontinho vermelho no botão redondo quando o jogo estiver em modo analógico (o JNI já expõe `Native.padMode()`).

## Como usar
- Jogo digital: use a cruz da tela (ou o analógico, que vira cruz). Não precisa mexer em nada.
- Jogo com analógico (DualShock): ele liga o modo sozinho; toque no botão redondo para mostrar os analógicos na tela.
- Jogo antigo de Dual Analog que não reconhece o analógico: ligue "Analógico real em jogos antigos" nas Configurações e toque no botão redondo.
