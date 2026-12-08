# AuronSx1 v25 — CD-DA, TOC e `.cue` multi-faixa (corrige a tela preta do Tomb Raider)

Base: v24. Mudanças no núcleo (`emu/`) e na integração Android (biblioteca, `MainActivity`, JNI). GPU, SPU e controles não mudaram.

## Problema
No **Tomb Raider (USA, Rev 1)** o jogo chegava ao menu e, depois de "Start Game", ficava em tela preta. Depois de carregar a fase o jogo
toca a música em **CD-DA** (faixas de áudio 2–57 do disco). O núcleo só abria a faixa 1 do `.cue`, respondia `GetTN` = "1 faixa",
`GetTD` = 00:02 para qualquer faixa e o comando `Play` (03h) não fazia nada. O jogo consultava `GetlocP` num laço, esperando a
posição andar, e nunca saía. (O app Android tinha o mesmo limite: só entregava o `.bin` da faixa de dados ao núcleo.)

## O que mudou
**Núcleo (`emu/cd.c`, `emu/xa.c`, `emu/psx.c/.h`, `emu/emu.h`)**
- `.cue` multi-faixa: lê todos os `FILE`/`TRACK`/`INDEX`/`PREGAP`. Os arquivos ficam em sequência (LBA 0 = 00:02:00). `PREGAP` vira silêncio
  virtual; faixa de áudio logo depois de dados, sem `INDEX 00` nem `PREGAP`, ganha a lacuna padrão de 2 s. Arquivo de áudio ausente = faixa muda
  (só o arquivo de dados é obrigatório). Aceita setores de 2352 e de 2048 bytes.
- `GetTN` (primeira/última faixa), `GetTD` (início do INDEX 01; faixa 0 = fim do disco; faixa inexistente = INT5 03h,10h) e `GetlocP`
  (faixa, índice, tempo relativo — regressivo na pré-lacuna —, tempo absoluto) com valores reais.
- `Play [faixa]` (03h): sem parâmetro toca do `Setloc` pendente ou da posição atual; com parâmetro toca o INDEX 01 da faixa; faixa além da última
  reinicia a atual. Fase de busca (stat bit 6) e depois reprodução (bit 7), 1 setor a cada 1/75 s.
  - **Report** (modo bit 2): INT1 com 8 bytes (stat, faixa, índice, tempo, pico), a cada 10 setores; absoluto em 00/20/40/60, relativo (ss|80h) em 10/30/50/70.
  - **AutoPause** (modo bit 1): INT4 e pausa ao mudar de faixa (a pré-lacuna pertence à faixa seguinte, como no subcanal Q). Sem AutoPause, INT4 só no fim do disco.
  - Setores de uma faixa de dados tocam como silêncio. `Pause`, `Stop`, `Init`, `SeekL/SeekP` e `ReadN/ReadS` encerram a reprodução (bit 7 da 1ª resposta do `Pause` ainda aparece, como no hardware).
- O PCM entra no mesmo buffer do XA (`xa_push_cdda`): matriz de volume do CD, Mute/Demute e o bit 0 do controle do SPU valem igual.
- Nova API: `psx_load_cue_fds(texto, fds, n)` — carrega o `.cue` a partir do texto e de um descritor por `FILE` (-1 = ausente). O leitor de serial não é afetado.

**Android**
- `GameLibrary`: cada jogo vindo de `.cue` guarda o Uri do `.cue` e um Uri por linha `FILE` (na ordem do `.cue`, `null` se não está na pasta).
- `MainActivity.openDisc(Game)`: lê o `.cue`, abre um descritor por faixa, chama `Native.loadCue(...)` e fecha os descritores (o núcleo duplica). Se algo falhar, cai no
  modo antigo (só a faixa de dados). `.chd`, `.iso` e `.bin` soltos seguem como antes.
- `Native.loadCue(String, int[])` + função JNI em `native-lib.cpp`.

## Verificação — leia
- **Tomb Raider (USA, Rev 1) + SCPH1001, núcleo no PC (x86-64):** abertura em vídeo → menu → "Start Game" → tela de carregamento → fase (Lara andando, responde ao controle) por 6000 quadros. Com a v24 a mesma sequência para na tela preta.
  A música do CD aparece no áudio gravado (RMS ~600–1000 nos trechos com música). Imagens em `imagens/`.
- `tests/cdda_toc_test.c` (novo, sem BIOS nem jogo, disco sintético de 3 faixas): 55 verificações — TOC, `GetlocP` (dados, índice 0/1, faixas 2 e 3), `Play` com Report (48 relatórios em 6 s), AutoPause, fim do disco, `Pause`, lacuna padrão,
  carga por descritores, faixa ausente. **Passa.**
  `gcc -O1 -w -D_FILE_OFFSET_BITS=64 -I emu tests/cdda_toc_test.c emu/cd.c emu/xa.c emu/chd.c emu/lzma_raw.c -o cddatest -lz -lm && ./cddatest`
- Regressões que continuam passando: `cdseq_test`, `padtest`, `gpuspec_test`, `hr_regression.sh`.
- **Não verificado:** não compilei o APK (sem Android SDK/javac aqui; o Java só passou por checagem de balanceamento e o JNI por checagem de sintaxe com stub), nada rodou em ARM nem no aparelho, e o app ainda não foi testado com o `.cue` real do Tomb Raider (só o núcleo).
  O áudio foi medido nos arquivos gravados, não ouvido.

## Limites conhecidos
- **`.chd`:** faixas de áudio dentro de CHD ainda não têm tabela de faixas (precisa ler os metadados do CHD). Jogos que tocam música CD-DA a partir de um `.chd` continuam sem ela.
- Tempos de busca do `Play` são aproximados (≈45 ms + 40 ciclos de CPU por setor de distância); `Forward`/`Backward` (04h/05h) não foram implementados.
- Pico do Report calculado por setor (o hardware reporta o pico entre leituras do subcanal).
- Na captura do teste o aviso "memory card" aparece porque o frontend de teste roda sem cartão de memória; no app há cartão virtual.
- Comportamento do `Report` e do AutoPause segue a documentação (psx-spx); não foi comparado com hardware real.
