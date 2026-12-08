# AuronSx1 v32 — Save states (10 slots por jogo, cada jogo na sua pasta)

Base: **v31**. Arquivos novos: `emu/savestate.c`, `tests/savestate_test.c`, `tests/savestate_test.sh`, `SaveStates.java`, `SaveStateView.java`.
Arquivos alterados: `emu/emu.h`, `psx.h`, `psx.c`, `cpu.c`, `bus.c`, `gpu.c`, `spu.c`, `cd.c`, `sio.c`, `mdec.c`, `xa.c`, `fastboot.c`, `Makefile`, `CMakeLists.txt`, `native-lib.cpp`, `Native.java`, `MenuDrawer.java`, `MainActivity.java`.

## O que você pediu
Salvar e carregar o estado do jogo, 10 slots por jogo, o emulador cria uma pasta para os saves, visual de grade de slots (sem nome nem referência de outro emulador).

## Como usar
Durante o jogo: botão hamburguer → **Salvar estado** ou **Carregar estado**. Abre a tela com os **10 slots** (miniatura, "Slot N", data e hora; o mais recente tem a borda branca) e as abas **Salvar | Carregar**.
- Aba Salvar: tocar num slot salva (se já tem estado, pede para confirmar). Aba Carregar: tocar num slot carrega. O ícone de lixeira na miniatura apaga o slot (com confirmação).
- Depois de salvar ou carregar, a tela fecha e o jogo continua. O jogo fica pausado enquanto a tela está aberta. O botão Voltar fecha a tela.
- Também funciona na **BIOS sem disco** (Memory Card / CD Player): pasta `BIOS`.

## Onde ficam os arquivos
`Android/data/com.personal.ps1emu/files/savestates/<Título> [<SERIAL>]/slot_01.state … slot_10.state`
(se o armazenamento externo do app não estiver disponível, usa a pasta interna do app). A pasta é achada pelo **serial do disco**, então renomear o arquivo do jogo não perde os saves. Jogos sem serial usam só o título. Cada estado guarda o identificador do jogo e o CRC da BIOS: **não carrega estado de outro jogo nem de outra BIOS** (mostra o motivo e não altera nada).

## O que entra no estado
CPU/GTE/COP0, RAM e scratchpad, barramento, DMA, timers, IRQs, VBlank, **GPU** (VRAM e todos os registradores/comandos pendentes), **SPU** (RAM de som, vozes, envelopes, reverb, IRQ), **CD-ROM** (fila de eventos, setor em transferência, posição, XA), **MDEC**, **SIO/controle**, **cartão de memória**, boot rápido. Não entram (e são refeitos ao carregar): cache de blocos da CPU, espelho de resolução interna alta (refeito da VRAM; a imagem fica "nativa" até o jogo redesenhar o quadro), buffer de saída de áudio.
- **Cartão de memória:** o cartão do estado substitui o atual (o jogo guardou na RAM o que viu nele; sem isso o jogo se confundiria). Se o cartão atual for diferente, ele é guardado antes em `memcard1.mcr.undo`.
- Tipo de controle, botão Analog e preferências **não** são restaurados (são suas, não do jogo).

## Formato / segurança
Um arquivo por slot: cabeçalho + miniatura 192×144 + estado comprimido (zlib), ~0,5–1 MB. Gravação atômica (`.tmp` + rename). Ao carregar: confere magia, versão, jogo, BIOS e CRC32 **antes** de tocar no console; se a aplicação falhar no meio, o estado anterior é restaurado automaticamente. Se mudar a estrutura de algum módulo, aumente `SS_LAYOUT` em `savestate.c` (estados antigos passam a ser recusados com mensagem clara em vez de corromper o jogo).
Com o jogo rodando o pedido é executado pela thread de emulação entre fatias de CPU; com ele parado, direto.

## Verificação (PC, gcc, BIOS SCPH1001 que você mandou) — `sh tests/savestate_test.sh BIOS.BIN [disco|-]`
Para cada ponto: salva → roda N quadros → carrega → roda N quadros e compara **quadro a quadro** o CRC do estado serializado inteiro, a imagem e o áudio. Resultado: **0 falhas** em:
- BIOS sozinha (menu, cartão, CD player com roteiro de botões), até 2400 quadros; BIOS + disco sintético (boot normal e boot rápido), varrendo **todos os quadros** da janela de leitura do CD;
- pontos de salvamento **no meio de um quadro** (como o botão Voltar/menu faz); interpretador de CPU simples e o de blocos; resolução interna 720p; controle digital;
- **outro processo** carregando o arquivo e reproduzindo os mesmos quadros; ida e volta exata (salvar → carregar → CRC igual);
- erros: arquivo inexistente, magia errada, truncado, byte corrompido, versão, BIOS e jogo diferentes, e estado com conteúdo curto (restauração automática): o console fica **intacto** em todos;
- a própria suíte foi validada removendo campos do estado de propósito (timers, envelope da SPU, fila do CD): ela acusa a divergência.
- Ponte JNI (biblioteca nativa no Linux + JVM): salvar/carregar 30× com a emulação rodando em outra thread, e com ela parada: OK.

## Limites — leia
- **Não testei com jogos comerciais** (só BIOS e um disco sintético); a interface Android foi conferida por compilação contra stubs, não num aparelho. Teste num aparelho e me diga se algum jogo se comporta mal ao carregar.
- Estados da v32 não carregam em versões futuras se `SS_LAYOUT` mudar.
