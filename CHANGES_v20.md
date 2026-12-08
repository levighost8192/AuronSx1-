# ps1emu v20 — correções para jogos com tela preta depois do menu (ex.: Tomb Raider)

Base: v19. **Aviso honesto:** não tenho o disco do Tomb Raider (só a BIOS), então não consegui reproduzir o jogo em si. Encontrei e corrigi
**dois defeitos reais** que fazem jogos travarem/ficarem pretos justamente depois do menu (quando o jogo começa a carregar o nível), e reproduzi
os dois com testes sintéticos. Se o seu Tomb Raider continuar preto, me mande a linha de depuração (veja o fim deste arquivo).

## 1. CD-ROM: ReadN/ReadS sem SetLoc relia o setor errado (`emu/cd.c`)
No hardware, SetLoc só "marca" um endereço que vale **uma vez** (para ReadN/ReadS/Seek). Um ReadN depois de Pause (ou durante uma leitura) **sem** novo
SetLoc continua do setor atual. O emulador voltava sempre ao último SetLoc, então jogos que carregam arquivos grandes em pedaços (Pause → ReadN) recebiam
setores repetidos/errados: carregamento corrompido, travado ou tela preta.
- Novo `loc_pending` (ligado pelo SetLoc, consumido por ReadN/ReadS/SeekL/SeekP, zerado no reset do CD).
- SeekL/SeekP também param a leitura em andamento (antes continuavam entregando setores).
- Teste `tests/cdseq_test.c` (disco ISO sintético onde cada setor guarda o próprio número): na v19 **falha** (Pause→ReadN relê o 100; ReadN repetido volta ao 200),
  na v20 passa os 6 cenários.

## 2. Boot rápido ignorava EVENT/TCB do SYSTEM.CNF (`emu/fastboot.c`, `emu/psx.c`)
O boot normal chama `SetConf(EVENT, TCB, STACK)` da BIOS com os valores (hexadecimais) do SYSTEM.CNF do jogo; o boot rápido pulava isso e deixava o kernel
com a configuração padrão. Jogos que pedem mais eventos/threads recebiam erro em `OpenEvent`/`OpenTh` e ficavam sem tela depois do menu.
- Agora o boot rápido lê EVENT/TCB/STACK, chama o próprio `SetConf` (A0:9C) da BIOS com interrupções desligadas, e só então carrega o EXE (`fastboot_apply` devolve 1 enquanto espera o retorno; `psx.c` rearma o gancho). A pilha também usa o STACK do SYSTEM.CNF quando o EXE não define uma.
- Teste `tests/fastboot_conf_test.sh` (disco sintético bootável + EXE que abre 40 eventos, rodado com a BIOS real): boot rápido agora dá **o mesmo resultado do boot normal**
  (EVENT=10 → 11, EVENT=20 → 27, EVENT=32 → 40; antes sempre 16).
- Se você usa o boot rápido e o jogo ainda falhar, teste com o boot rápido **desligado** (Geral) — assim o jogo passa pela BIOS completa.

## Verificado (x86, sem aparelho e sem disco comercial)
- `cdseq_test`, `padtest`, `hr_regression.sh` (saída idêntica com 0–4 threads), boot da BIOS em 240p e 720p, `fastboot_conf_test.sh`: tudo OK.
- Revisei também: GTE (todas as operações), DMA, timers, SPU, parser de comandos da GPU, tamanho/textura do quadro no GameView/native-lib — sem defeito encontrado.
- Não rodei no Android (ARM) nem com jogos reais.

## Para me ajudar se ainda houver tela preta
Rode com `CDTRACE=1` (desktop) ou me diga se funciona com boot rápido desligado e em resolução nativa (240p) — isso separa CD/kernel (esta versão) de GPU em alta resolução.
`psx_debug_state()` imprime PC, estado da GPU e do CD num instante de travamento.
