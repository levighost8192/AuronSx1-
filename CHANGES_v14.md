# ps1emu v14 — correção do crash ao abrir a biblioteca (NullPointerException em LinearLayout.layoutHorizontal)

Base: v13. Mudanças só em `LibraryView.java`, `SettingsView.java` e `MainActivity.java`. O núcleo (`emu/`) não foi alterado.

## Sintoma
```
CRASH JAVA na thread "main"
java.lang.NullPointerException: Attempt to read from null array
 at android.widget.LinearLayout.layoutHorizontal(LinearLayout.java:1837)
 ...
```
e, na abertura seguinte, a mensagem "O app fechou ao ler a pasta de jogos. Selecione a pasta novamente." (e a pasta era apagada).
Aparelho: moto g05, Android 15, retrato.

## Causa
`LibraryView.layoutBar()` troca a estrutura da barra superior (1 linha em tela larga x 2 linhas em tela estreita) e era chamado de
`onSizeChanged()`, que roda **dentro do passe de layout**. Em retrato (< 560 dp) isso criava `LinearLayout`s horizontais novos (`r1`, `r2`)
depois do `measure`. Um `LinearLayout` horizontal que nunca foi medido tem `mMaxAscent == null`; como os filhos (Buttons) têm linha de base,
o `layoutHorizontal` lia esse vetor nulo -> NPE. Só acontecia em tela estreita, por isso não aparecia em paisagem/tablet.

A mensagem sobre a "pasta" era consequência: o estágio gravado no momento da queda era `folder` (a varredura da pasta estava em andamento
quando o primeiro layout aconteceu), e `recoverFrom()` apagava a pasta salva para qualquer queda nesse estágio.

## Correções
1. `LibraryView`: a escolha do modo da barra e do número de colunas passou de `onSizeChanged` para `onMeasure`, **antes** de medir os filhos.
   Assim as views novas são medidas normalmente.
2. `setBaselineAligned(false)` em todos os `LinearLayout` horizontais/da biblioteca e das configurações (nenhum precisa de alinhamento por
   linha de base). Mesmo que a hierarquia mude de novo no futuro, esse NPE não pode mais ocorrer.
3. `SettingsView`: o ajuste de margens laterais também foi para `onMeasure` (não mexe mais em padding no meio do layout).
4. `MainActivity.recoverFrom()`: BIOS, pasta e cartão de memória só são descartados quando a queda foi **nativa** (`CRASH NATIVO`). Queda
   Java (erro de interface) mantém as escolhas do usuário e só mostra o aviso.

## Verificação
- BIOS SCPH1001 fornecida: 524288 bytes, SHA-1 `10155d8d6e6e832d6ea66db9bc098321fb5e8ebf` (SCPH-1001 NTSC-U, conhecida e correta).
- Núcleo recompilado no PC e BIOS iniciada sem disco: logo Sony -> "Please insert PlayStation CD-ROM", 400 quadros a ~580 fps (≈9,7x tempo real).
- Java: análise de sintaxe com `javac` sem erros de sintaxe (sem Android SDK aqui, então a compilação completa e a execução no aparelho
  **não** foram testadas — compile no Android Studio e teste no moto g05).
