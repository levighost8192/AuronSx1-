# ps1emu v17 — proporção da tela (4:3, 16:9, preencher)

Base: v16. Nova seção **Configurações > Gráficos > Proporção da tela** (escolha única; salva na preferência `aspect`; vale na hora):

| opção | efeito |
|---|---|
| 4:3 (original) | padrão e igual ao comportamento anterior: proporção da TV do PS1, faixas pretas nas laterais em tela larga |
| 16:9 (widescreen) | caixa 16:9 centralizada (no topo em retrato); a imagem é **esticada** na horizontal |
| Preencher a tela | ocupa a tela inteira, sem faixas pretas; deforma conforme a proporção do aparelho |

Importante: 16:9 aqui é esticamento da imagem 4:3. O jogo continua sendo desenhado em 4:3 e **não ganha campo de visão extra** (isso exigiria patches
por jogo, como "widescreen hacks"). Não afeta o desempenho.

Arquivos: `GameView.java` (`setAspect`, cálculo do quadrilátero), `SettingsView.java` (seção + `Listener.onAspect`), `MainActivity.java` (pref e ligação).
Retrato: 4:3 e 16:9 continuam encostados no topo (a área de baixo fica para os controles); "Preencher" ocupa a tela toda, inclusive atrás dos controles.
Conferido: sintaxe/tipos do Java próprios do projeto e a geometria (paisagem 1600×720: 960×720 / 1280×720 / 1600×720). Não rodei no aparelho.
