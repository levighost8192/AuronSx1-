# AuronSx1 v24 — novo nome e ícone

O emulador e o projeto agora se chamam **AuronSx1** (antes "Emulador PS1" / "Crash2Port"). Núcleo, GPU e controles não mudaram em relação à v23.

## Ícone
- A imagem enviada (cubo vermelho/branco sobre preto) virou o ícone do app, em dois formatos:
  - **Ícone adaptativo** (Android 8+): fundo preto + camada da frente com o cubo reduzido a 80% para ficar dentro da área segura — não é cortado em ícone redondo, "squircle" ou quadrado, conforme o launcher do aparelho.
  - **Ícones antigos** (Android 7.x, o `minSdk` é 24): quadrado de cantos arredondados e redondo.
- Arquivos: `android/app/src/main/res/mipmap-*/` (mdpi a xxxhdpi) e `mipmap-anydpi-v26/`; `AndroidManifest.xml` aponta para eles (`android:icon` e `android:roundIcon`).
- `android/icon/AuronSx1_icon_source.png` é a imagem original; `android/icon/AuronSx1_icon_512.png` é a versão 512×512 (para loja/avatar). Para trocar o ícone no futuro: substitua a imagem-fonte e rode `python3 tools/make_icons.py`.

## Nome
- Nome do app (na gaveta de apps e em "Informações do app"): **AuronSx1**, definido em `res/values/strings.xml` (`app_name`).
- Título na tela inicial da biblioteca e no menu do jogo; `rootProject.name` do Gradle; título do README; tag do log (`AuronSx1`).
- A pasta do projeto e o zip passam a se chamar `AuronSx1`.

## O que deliberadamente NÃO mudei
- O **ID do pacote** (`com.personal.ps1emu`) e o nome da biblioteca nativa (`libps1emu.so`). O ID é invisível para o usuário; trocá-lo faria o Android tratar o app como outro (perdendo BIOS/pasta escolhidas, configurações e cartão de memória do app já instalado) e exigiria renomear as funções JNI. Se quiser mudar mesmo assim (ex.: `com.auron.sx1`), é uma etapa separada — me avise.
- Os documentos antigos (`CHANGES_v4` a `v23`) continuam com os nomes da época.

## Verificação
- Os XMLs (manifest, ícones adaptativos, strings) estão bem formados; o núcleo continua compilando; a sintaxe do Java segue sem erros de estrutura. Gerei uma prévia com máscaras de círculo/squircle/quadrado e o cubo cabe com folga.
- **Não compilei o APK nem vi o ícone num launcher real** (não há Android SDK aqui). O ícone adaptativo é um caso em que o aparelho pode variar o recorte; se algo ficar cortado, ajuste o `0.80` em `tools/make_icons.py` e rode de novo. Se o aparelho continuar mostrando o ícone antigo após instalar por cima, é cache do launcher: reinicie-o ou reinstale o app.
