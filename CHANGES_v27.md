# AuronSx1 v27 — CD-DA em `.chd` portado para o núcleo de CPU em blocos da v26

Base: **a v26 que você mandou** (núcleo de CPU com "threaded code" + salto de laços de espera; mantido sem nenhuma alteração: `cpu.c`, `bus.c`, `spu.c`, `fastboot.c`, `psx.c`, `emu.h`).
Acrescentado: o trabalho de CD-DA em `.chd` (Fase 2). O Android não mudou (o app já abre CHD por descritor).

## O que foi portado
- `emu/chd.c`, `emu/chd.h`: metadados de todas as faixas (`CHT2`/`CHTR`), mapa v5 sem compressão, decodificador FLAC (`cdfl`), leitura de frame sem regenerar sync em áudio.
  (O `chd.c` da sua v26 era idêntico ao da v24, então foi substituído por inteiro.)
- `emu/cd.c`: tabela de faixas a partir do CHD (pré-lacuna no arquivo `V...` ou virtual, preenchimento de 4 frames, pré-lacuna virtual da faixa 1 ignorada, lacuna padrão de 2 s do áudio depois de dados),
  inversão de bytes do áudio (CHD guarda big-endian), leitura de serial protegida contra o layout do jogo carregado. Seu `cd.c` era exatamente o da v25, então o delta é só isso.
- `emu/emu_test.c`: variável `CPUREF=1` (usa o interpretador antigo) para testes diferenciais com jogo real. Só afeta o programa de teste.
- Testes novos: `chd_audio_test.c`, `mkchd_test.py`, `flac_test.c`, `flac_vectors.py`, `cue2chd.py` (converte um `.cue/.bin` em CHD para testar com disco real).
- Detalhes do CHD (formato, regras de layout, limites): ver o que foi descrito na Fase 2 acima (`CHD sem compressão`, `cdfl`, `PGTYPE`); `cdzs` (zstd) continua sem suporte (silêncio).

## Verificação — leia
Tudo no PC (x86-64, gcc), com a BIOS SCPH1001 e o Tomb Raider (USA, Rev 1), a partir de `.cue` e de CHD (o disco inteiro convertido por `tests/cue2chd.py`, 57 faixas):
- **Núcleo antigo × núcleo em blocos, jogo real, 4200 quadros com roteiro de botões (menu → fase → Lara andando):** os quadros e o **áudio gravado são idênticos** nas 4 combinações (antigo/novo × `.cue`/CHD).
- **Velocidade (mesma máquina, mesma sessão, sem limite de quadros):** interpretador antigo ≈ 554–564 fps; núcleo em blocos ≈ 1096–1142 fps — **cerca de 2×** no Tomb Raider (CPU+GPU+SPU+CD, só emulação, sem tela). Número de x86; **não é ARM**.
- `cpueq_test` (hash do estado completo: RAM, registradores, COP0, ciclos, instruções, VRAM) com o Tomb Raider em CHD, 2600 quadros: **idêntico** entre REF=1 e REF=0. (Sem botões: o jogo fica na abertura/menu; o trecho de fase foi coberto pela comparação de quadros e áudio acima.)
- `cpufuzz`: 10 sementes (aleatórias e dirigidas), 0 divergências.
- `cdda_toc_test` (55), `chd_audio_test` (43), `flac_test` (144 vetores), `cdseq_test`, `padtest`, `gpuspec_test`, `framedirty_test` (3 sementes, 0 divergências), `hr_regression.sh`, `fastboot_conf_test.sh`: **passam**.
- **Não verificado:** compilação e execução em ARM64 / no NDK (o `goto` computado do seu núcleo é suportado pelo clang do NDK, mas não há clang aqui), APK não compilado e nada testado no aparelho,
  nenhum CHD feito pelo `chdman` de verdade (os de teste foram gravados por mim; ver limites no CHANGES da Fase 2), áudio comparado em arquivos, não ouvido.

## Para você testar
Compile o APK, abra o Tomb Raider em `.cue` e em `.chd`: a tela preta depois do "Start Game" não deve mais acontecer e deve haver música. Se aparecer alguma diferença entre o núcleo novo e o antigo no aparelho,
o teste diferencial acima aponta o caminho (`CPUREF=1` no `emu_test`).
