# AuronSx1 v26 — novo núcleo de CPU (blocos com "threaded code") + salto de laços de espera

Base: **v25** (a que você mandou, com CD-DA/TOC/`.cue` multi-faixa — tudo isso foi mantido intacto). Mudanças só no núcleo (`emu/cpu.c`, ganchos em `bus.c`, `spu.c`, `fastboot.c`, `psx.c`, `emu.h`) e em testes novos. GPU, CD, controles e interface Android não mudaram.

## Resumo honesto
- O que foi feito: o interpretador do R3000A deixou de decodificar cada instrução a cada execução. Agora o código é decodificado **uma vez** em blocos e executado por *threaded code* (`goto` computado). Também há um salto **exato** de laços de espera.
- Ganho medido (x86, só CPU+barramento, BIOS por 1200 quadros, mesma máquina, A/B contra o núcleo da v25):
  - gcc -O2: **123,7 → 175,3 Minsn/s** (≈ 1,4x no total, com GPU/SPU inclusos);
  - clang -O2 (compilador do NDK): **137,1 → 159,1 Minsn/s** (≈ 1,16x no total);
  - só a parte da CPU (microbench de 400 quadros, gcc): 212 → 355 Minsn/s (**≈ 1,7x**).
  O total sobe menos que a CPU pura porque, no boot da BIOS, a GPU (`tri_run`, ~50% do tempo) e o SPU (~15%) dominam.
- O que **não** foi possível: não tenho celular/ARM nem nenhum jogo comercial aqui. **Nenhum número é de ARM** e não testei jogo real. Não espere "nativo": isso exigiria um JIT/dynarec (gerar código de máquina), que o Android permite mas que não dá para validar sem hardware ARM nem discos — preferi não entregar um dynarec sem teste. O núcleo de blocos é o passo seguro e verificável.

## Como funciona o novo núcleo (`emu/cpu.c`)
- Blocos de até 64 instruções (e no máximo até o fim do trecho de 256 bytes), decodificados para `Ins{h,imm,a,b,d,x}` (16 bytes). Cada instrução é um rótulo `goto *ins->h`.
- Atraso de carga resolvido **estaticamente** na montagem do bloco (modelo "imediato" com valor antigo em `r[33]`, ou "pendente" para a última carga do bloco). Destino `$zero` vai para `r[32]`. Overflow de ADD/SUB/ADDI levanta exceção com a flag de delay slot correta.
- Encadeamento direto entre blocos (cache de 2 destinos por bloco, validado por geração global). Fatias de 2000 ciclos, IRQ, `until` e dispositivos continuam **exatamente** como antes: o despachante cai para o interpretador simples (`exec_one`) sempre que o bloco não cabe antes do fim da fatia, em delay slot pendente, `IsC`, endereço desalinhado, hook do boot rápido etc.
- Código novo/modificado invalida o cache: escritas da CPU em RAM (`smc`), DMA (MDEC, OTC, GPU→RAM, CD→RAM, SPU→RAM) e carga do EXE (`cpu_inval_ram`). Um trecho de 256 bytes reescrito 24 vezes vira "não cacheável" (roda no interpretador simples). Limite de 24 MB de blocos (depois esvazia o cache).
- Blocos são indexados pelo endereço físico mas guardam endereços virtuais absolutos; o mesmo código visto por KUSEG/KSEG0/KSEG1 reconstrói o bloco (`b->pc==pc`) — isso foi um bug real achado pelo fuzz e corrigido.
- Código fora da RAM/BIOS (ex.: scratchpad, E/S) não é compilado: roda no interpretador simples.
- O interpretador antigo continua no código (`cpu_set_ref(1)`), usado como referência dos testes.

### Salto exato de laços de espera
Um bloco que volta para si mesmo, só com instruções "puras" (ALU, deslocamentos, mult/div, desvios, cargas), sem escrever na memória e sem ler E/S: se uma volta inteira deixa **todos os registradores e HI/LO iguais**, as voltas seguintes são idênticas até o fim da fatia, então o relógio avança de uma vez, em múltiplos de volta inteira, com o mesmo critério de saída do laço normal. Resultado idêntico bit a bit (verificado), só que sem gastar CPU do aparelho girando em `while(!vsync)` de RAM. Laços que leem registradores de E/S (I_STAT, GPUSTAT, timers) **não** são pulados (dependem do tempo). Obs.: o laço final da BIOS no boot não se enquadra (chama sub-rotina), então não dá para medir esse ganho aqui; ele aparece em jogos que esperam o VBlank lendo uma variável da RAM.

## Como foi verificado
Teste **diferencial** núcleo simples (REF=1) × blocos (REF=0), comparando hash do estado completo (RAM 2 MB, scratchpad, 32 registradores, HI/LO, COP0, PC/NPC, ld/bd, I_STAT/I_MASK, ciclos, insns):
- BIOS, 1500 quadros: **idêntico** a cada 250 quadros (`tests/cpueq_test.c`), também com o salto de ociosidade ligado.
- `tests/cpufuzz.c`: programas MIPS aleatórios (atrasos de carga em todas as combinações, LWL/LWR/SWL/SWR, delay slots, desvio no delay slot, overflow, syscall/break/instrução inválida, mfc0/mtc0, RFE, GTE, E/S, espelhos KSEG0/KSEG1, scratchpad, BIOS, escrita no próprio código, IRQ intensa): sementes 1–150 (+ 300 numa rodada anterior) — **0 falhas**; 48 programas dirigidos (RFE, MTC0, escrita em I_MASK, escrita no código do mesmo bloco, DMA por cima do código) — **0 falhas**; 72 programas de laço de espera (sementes 2000000+) — **0 falhas**.
- Testes de mutação (quebrei de propósito o núcleo e conferi que o teste pega): sem redirecionar o registrador após carga, RFE, escrita de E/S, escrita no código, MTC0, invalidação por DMA, encadeamento com IRQ, e contagem do salto de ociosidade — todos detectados. (Um "mutante" — ignorar o cancelamento de carga — é semanticamente equivalente, o teste corretamente não o pega.)
- Regressões anteriores, todas passando com o núcleo novo: `cdda_toc_test` (55 verificações), `padtest`, `cdseq_test`, `gpuspec_test`, `framedirty_test` (3 sementes, 0 divergências), `hr_regression.sh`, `fastboot_conf_test.sh` (boot rápido com disco sintético), compilação com gcc **e clang** x86-64, `clang++ -fsyntax-only` do JNI.
- **Não verificado:** compilação/execução em ARM64 (não há sysroot/dispositivo aqui — `goto` computado é suportado pelo clang do NDK, mas confira que o build do Android compila), nenhum jogo comercial rodado, nenhum medidor de desempenho em aparelho real.

## Arquivos
- `emu/cpu.c` (reescrito), `emu/emu.h` (`r[34]`, novas funções), `emu/bus.c`, `emu/spu.c`, `emu/fastboot.c`, `emu/psx.c` (ganchos de invalidação/flush).
- Testes novos: `tests/cpubench.c` (Minsn/s), `tests/cpueq_test.c` (hash do estado: `REF=0|1 cpueq_test bios quadros [a_cada] [disco]`), `tests/cpufuzz.c` (fuzz diferencial; sementes 1.. aleatórias, 1000000.. dirigidas, 2000000.. laços de espera). `cdseq_test.c`/`cdspu_test.c` ganharam um stub de `cpu_inval_ram` (o `spu.c` agora chama a função).
- Depuração opcional: compile com `-DCPU_STATS` e chame `cpu_stats_print()` para ver os motivos de saída dos blocos.

## Próximos passos possíveis
GPU (`tri_run` é o maior custo no boot) e SPU (pular vozes mudas) são onde sobra tempo; um dynarec ARM64 só faz sentido com aparelho e jogos para validar.
