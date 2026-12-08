# AuronSx1 v37 — Mover e redimensionar os botões da tela

Base: **v35** (a v36 foi descartada: não está incluída). Nenhuma mudança no núcleo do emulador (C), no áudio nem na ponte nativa: só o app (Java) — o código do núcleo é idêntico ao da v35.

## Como usar
**Configurações → Controles → "Editar posição e tamanho dos botões"**. As configurações fecham e os botões ficam em modo de edição (o jogo continua pausado e os toques não chegam ao jogo):
- **Mover**: toque num botão (ou grupo) e arraste. Contorno tracejado = editável; contorno cheio = selecionado.
- **Tamanho**: com um botão selecionado, faça a **pinça** (um dedo nele e outro dedo se afastando/aproximando) ou use **−** e **+** no painel (passos de 5%, segurar repete). Vai de 40% a 250%.
- **Botão redondo** (modo D-pad/analógico): um toque simples troca o modo (para poder editar o analógico direito, que só aparece no modo analógico); arrastar move.
- **Restaurar**: pede um segundo toque (evita perder o layout sem querer) e volta ao padrão só a orientação que está na tela.
- **Concluído** (ou botão Voltar do Android) volta para as configurações. Tudo é gravado na hora.
- Em Configurações → Controles também há "Restaurar posição e tamanho padrão" (as duas orientações, pede confirmação).

Elementos editáveis (10): D-pad + analógico esquerdo (andam juntos), botões de ação (△ ○ ✕ □), analógico direito, L1, R1, L2, R2, Select, Start e o botão redondo. Cada botão é individual.

## Detalhes
- **Paisagem e retrato têm layouts separados** (a tela é muito diferente). O painel de edição fica em cima e desce sozinho se estiver cobrindo um botão.
- Os botões nunca saem da área segura (respeita entalhe/barra de gestos), mesmo depois de girar a tela ou mudar o tamanho.
- **Sem editar nada, o layout é exatamente o de antes** (comparado número a número com o cálculo antigo em 88 combinações de tela e margens).
- O layout é **global** (vale para todos os jogos), não por jogo; some do modo de configurações por jogo.
- Valores guardados em texto versionado (`padlayout`); texto estragado ou de outra versão vira o padrão, sem travar.
- Se a edição for aberta pela biblioteca (sem jogo na tela), os botões aparecem sobre fundo preto durante a edição.

## Arquivos
Novos: `PadLayout.java` (dados + gravação), `PadGeometry.java` (cálculo das posições, sem Android).
Alterados: `TouchControls.java` (usa PadGeometry; modo de edição), `SettingsView.java` (seção na aba Controles), `MainActivity.java` (liga a edição, guarda o layout).
Testes: `tests/PadLayoutTest.java` (266 verificações: igual ao antigo, gravação, limites, 4000 layouts aleatórios dentro da tela, mover/redimensionar, escolha de botão), `tests/TouchEditTest.java` (57 verificações simulando toques: modo normal intacto, arrastar, pinça, −/+, segurar, restaurar com confirmação, concluído, botão redondo, rotação, cancelar), rodados por `sh tests/touchedit_test.sh` (usa um "Android de mentira" em `tests/androidstub`). Mutação: remover o desvio do modo de edição ou escalar o deslocamento em 10% faz os testes falharem.

## O que NÃO foi verificado
Não há SDK do Android aqui: `TouchControls` rodou nos testes com classes de mentira, mas `SettingsView` e `MainActivity` (botões, abertura/fechamento da edição) **não foram compilados nem executados** — só revisados. Teste no aparelho: abrir a edição pelas configurações, voltar com o botão Voltar, girar a tela durante a edição, e abrir pela biblioteca.
