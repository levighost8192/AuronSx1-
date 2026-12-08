# ps1emu v10 — app Android em pé (retrato) e deitado, bem adaptado

## O que mudou
Antes o app era travado em paisagem (`sensorLandscape`). Agora funciona em pé e deitado, e gira junto com o aparelho
sem reiniciar o jogo (a atividade não é recriada na rotação).

### AndroidManifest.xml
- `screenOrientation="fullUser"`: segue a rotação automática do sistema (se você travar a rotação, o app respeita).
- `configChanges` inclui `smallestScreenSize|screenLayout` para o jogo continuar rodando ao girar.

### Biblioteca (LibraryView.java)
- Barra superior responsiva: deitado fica numa linha ("Meus jogos", contagem, Atualizar/Pasta/BIOS); em pé vira duas linhas
  (título + contagem em cima, os 3 botões ocupando a largura embaixo).
- Colunas de capas adaptativas: ~3 em celular em pé, ~5 deitado, mais em tablet.
- As telas de configuração (BIOS / pasta) também respeitam as margens seguras.

### Jogo em pé (GameView.java + TouchControls.java)
- Imagem 4:3 na largura total, encostada no topo (abaixo do entalhe/câmera); deitado continua centralizada como antes.
- Controles na tela com layout próprio para retrato, tudo na zona do polegar, abaixo da imagem:
  L2/L1 e R2/R1 acima do D-pad e dos botões, D-pad à esquerda, △○✕□ à direita, SELECT e START empilhados no meio.
- Deitado: layout igual ao anterior, agora também respeitando entalhe e barra de gestos.

### Margens seguras (MainActivity.java)
- Janela usa a tela toda (`LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES`, API 28+) e repassa as margens (barras do sistema "estáveis" + recorte
  da câmera) para biblioteca, controles e imagem. Os botões não ficam sob o entalhe nem na faixa do gesto de voltar/home.

## Verificação
- Sintaxe dos .java conferida com o compilador do JDK (só reclama dos símbolos do Android, que não existem fora do SDK).
- Geometria dos controles simulada em 1080x2400 e 720x1280 (retrato) e 2400x1080 (paisagem): sem sobreposição entre botões.
- NÃO foi compilado com o Gradle nem testado num aparelho (não há SDK Android neste ambiente). Se o build reclamar de algo, mande o log.
- Núcleo em C inalterado em relação à v9.
