# ps1emu v6 — correção do travamento no CTR + controles estilo DuckStation

## Travamento em "Sony Computer Entertainment America Presents" (Crash Team Racing)
Causa provável (regressão da v5): na v5 os setores de áudio XA passaram a ir direto para o decodificador e **deixaram de atualizar
o cabeçalho do "último setor lido"**. O comando **GetlocL (0x10)** devolve justamente esse cabeçalho (minuto/segundo/frame + arquivo/canal/submode),
e o CTR o consulta enquanto a música XA toca para saber onde o fluxo está. Com o valor parado, o jogo espera para sempre
(a música continua porque o CD segue lendo sozinho). Na v4 isso funcionava por acaso, pois todo setor atualizava o buffer.
- `cd.c`: novo `lochdr` (bytes 12..19 do último setor lido, **inclusive XA**), usado pelo GetlocL. Verificado no teste: durante o XA
  o GetlocL passa a devolver `03 04 71 02 01 00 64 01` (posição, modo 2, arquivo 1, canal 0, submode 0x64, coding 1) acompanhando o fluxo.
- **GetlocP (0x11)** agora devolve o tempo relativo da faixa (antes repetia o absoluto).
- O buffer de dados (`sector`) continua só mudando com setores de dados (como no hardware).

O disco do CTR (CHD, 257 525 setores) abre e lê corretamente (ISO9660, SCUS_944.26, BIGFILE.BIG, XA/ENG, XA/MUSIC).
**Não foi possível rodar o CTR aqui (sem BIOS)**: se ainda travar, mande o `perf.txt` (estado do CD no momento da trava).

## Controles na tela
`TouchControls.java` redesenhado no estilo do DuckStation: só linhas brancas finas e translucidas, sem preenchimento
(o preenchimento aparece só enquanto o botão está pressionado). D-pad em cruz com setas, símbolos △ ○ ✕ □ desenhados com linhas,
L2/L1/R2/R1 e Select/Start em formato de pílula. Multitoque e diagonais continuam funcionando.
Ajustes rápidos no topo do arquivo: `LINE_ALPHA` (transparência das linhas) e `PRESS_ALPHA`.
