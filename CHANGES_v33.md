# AuronSx1 v33 — Continuar de onde parou (estado automático + diálogo ao abrir o jogo)

Base: **v32**. Arquivos alterados: `MainActivity.java`, `SaveStates.java`, `Native.java`, `native-lib.cpp`.

## O que você pediu
Ao tocar num jogo na biblioteca, se existe um salvamento automático, aparece o diálogo
"Deseja carregar o salvamento automático criado em <data>?" com a miniatura do momento salvo e os botões **Apagar estado / Início limpo / Carregar estado** (comportamento do DuckStation).

## Como funciona
- **Salvamento automático:** o emulador grava `resume.state` na pasta do jogo (a mesma dos 10 slots, mas fora deles) sempre que você **sai do jogo**: Home / trocar de app / tela apagada / fechar o app (o app pode ser encerrado em segundo plano), abrir a biblioteca pelo menu, ou iniciar a BIOS pelo menu. A BIOS sem disco não gera estado automático.
- **Ao tocar num jogo:** se há estado automático válido, aparece o diálogo:
  - **Carregar estado** — continua exatamente de onde parou. Se não der para carregar (outra BIOS, arquivo corrompido), avisa o motivo e faz início limpo.
  - **Início limpo** — inicia o jogo do começo; o estado antigo é mantido até o próximo salvamento automático.
  - **Apagar estado** — apaga o estado automático e inicia o jogo do começo.
  - Tocar fora do diálogo / Voltar — não abre o jogo, volta para a biblioteca.
  Sem estado automático o jogo inicia direto, como antes.
- **Cartão de memória por jogo (mudança importante):** carregar um estado também restaura o cartão de memória que o jogo viu. Com um cartão compartilhado, continuar o jogo A desfaria os saves feitos no jogo B. Por isso agora **cada jogo usa o seu cartão**: `<pasta do jogo>/memcard1.mcr`. Na primeira vez o cartão do jogo nasce como **cópia do cartão antigo** (`memcard1.mcr` do app), então nada do que você já salvou se perde. A BIOS sem disco continua usando o cartão compartilhado antigo (ele não recebe mais os saves dos jogos). Se a pasta do jogo não for gravável, usa o cartão compartilhado.

## Arquivos
`Android/data/com.personal.ps1emu/files/savestates/<Título> [<SERIAL>]/` → `resume.state`, `memcard1.mcr`, `slot_01.state … slot_10.state`.

## Verificação
- `tests/savestate_test.sh` (v32) continua com 0 falhas: o estado automático usa exatamente o mesmo caminho de salvar/carregar dos slots (determinismo quadro a quadro, cross-process, erros, rollback).
- Novo teste JVM+JNI com a biblioteca nativa real (`switchMemcard` + `saveState`/`loadState`), em **dois processos separados** que imitam o app: sessão 1 abre BIOS+disco, troca para o cartão do jogo, joga 3 s, para e grava `resume.state` (180 quadros); sessão 2 (processo novo) abre BIOS+disco, troca o cartão, carrega o estado **sem reset**, continua (180 → 270 quadros), recusa jogo errado (-5) e arquivo corrompido (-7) sem derrubar o console.
- Não foi possível compilar/rodar o app Android completo aqui (sem SDK do Android): a parte Java nova foi conferida por compilação parcial com stubs (sem erros de sintaxe) e revisão. **Precisa ser compilada e testada no aparelho.**
