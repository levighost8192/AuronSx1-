# ps1emu v7 — menu inicial com biblioteca de jogos e capas

## Fluxo
1. Primeira vez: o app pede a **BIOS** (passo 1 de 2) e depois a **pasta dos jogos** (passo 2 de 2). As duas escolhas ficam salvas.
2. Depois disso o app abre direto na **biblioteca**: grade de capas de todos os jogos da pasta (e subpastas, até 3 níveis). Toque numa capa para jogar.
3. Botões no topo da biblioteca: **Atualizar** (reler a pasta), **Pasta** (trocar), **BIOS** (trocar).
4. Dentro do jogo, o botão Voltar abre o menu: Continuar, **Biblioteca de jogos**, Reiniciar, Trocar pasta, Trocar BIOS, Sair.
   Na biblioteca aberta a partir de um jogo, Voltar retorna ao jogo de onde parou.
5. Controle físico (gamepad) navega pela grade (direcional + A).

## Como as capas funcionam
- O serial do jogo (ex.: SCUS-94426) é lido do `SYSTEM.CNF` do próprio disco, em segundo plano (nativo: `cd_probe_serial_fd`,
  que **não mexe no disco carregado**). Fica em cache, então só leva tempo na primeira vez.
- A capa vem do repositório `xlenore/psx-covers` (o mesmo que o DuckStation usa) e fica salva em disco: só baixa uma vez.
  Se não houver capa lá, tenta o libretro-thumbnails pelo nome do arquivo; se também não houver (ou sem internet), mostra uma capa
  gerada (disco + título). Capa inexistente não é pesquisada de novo por 3 dias. Nova permissão: INTERNET.
- Arquivos `.cue`: aparece só o .cue (os .bin citados ficam escondidos). Leitura via SAF (nenhuma permissão de armazenamento).

## Arquivos
`GameLibrary.java` (varredura, serial, capas), `LibraryView.java` (telas de passos + grade), `MainActivity.java` (fluxo),
`native-lib.cpp`/`cd.c`/`psx.c` (`Native.discSerial`). **Não pude compilar o Java aqui**: se o Gradle reclamar de algo, mande o log.
