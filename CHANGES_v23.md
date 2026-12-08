# ps1emu v23 — controle Bluetooth/USB: botões da tela somem e voltam ao tocar

Base: v22 (núcleo/GPU inalterados nesta versão; só o app Android).

## Comportamento
- **Conectou um controle** (Bluetooth ou USB, qualquer gamepad/joystick que o Android reconheça): os botões e analógicos da tela somem (com um fade curto) e aparece um aviso "Controle conectado: botões da tela ocultos. Toque na tela para mostrá-los."
- **Tocou na tela:** os botões voltam. Esse primeiro toque **só revela** — o gesto inteiro é consumido, então não aperta nenhum botão por acidente.
- **Apertou um botão/gatilho/direcional/analógico do controle** (sem dedo na tela): os botões somem de novo. Ruído de analógico não conta (só movimento acima de ~60%).
- **Desconectou o controle:** os botões voltam sozinhos (com aviso). Se o controle desconectar com algum botão pressionado, ele é solto (antes podia ficar "preso").
- Na biblioteca/configurações nada muda; ao entrar num jogo o estado "revelado" é esquecido (com controle conectado, começa sem botões na tela).
- **Opção** em Configurações → Controles → "Ocultar botões com controle conectado" (ligada por padrão). Desligada, os botões ficam sempre visíveis, como antes. O controle físico funciona nos dois casos.
- Ao ocultar, qualquer botão/analógico da tela que estivesse pressionado é solto (`TouchControls.releaseAll`).

## Onde
- `PadVisibility.java` (novo): a regra (conectado × revelado × dedo na tela), sem dependência do Android.
- `MainActivity.java`: detecta gamepads (`InputManager.InputDeviceListener` enquanto o app está em primeiro plano + checagem ao abrir/voltar), `dispatchTouchEvent` para o toque que revela, avisos de conexão. Só conta como gamepad dispositivo com fonte GAMEPAD/JOYSTICK e não virtual — teclado Bluetooth não esconde os botões.
- `SettingsView.java`: a chave nova. `Pad.java`: `clearHw()`. `TouchControls.java`: `releaseAll()`.

## Verificação — leia
- `tests/PadVisibilityTest.java` (Java puro, roda no PC): 30 verificações da regra — conectar/desconectar, toque que revela e é consumido, gamepad com dedo na tela não esconde, toque na biblioteca não revela, opção desligada, evento de gamepad sem aviso prévio. **Passa.**
  `javac -d /tmp/pvt android/app/src/main/java/com/personal/ps1emu/PadVisibility.java tests/PadVisibilityTest.java && java -cp /tmp/pvt PadVisibilityTest`
- **Não consegui compilar o app nem rodar em aparelho/controle real** (não há Android SDK neste ambiente). O código do Android (MainActivity/SettingsView/TouchControls) passou só por checagem de sintaxe com `javac` (sem erros de estrutura; os demais erros são só "classe do Android não encontrada"). Se o Gradle reclamar de algo, me mande a mensagem.
- Pontos a observar no aparelho: (1) alguns controles chegam a reportar-se só como teclado — nesse caso o app só os detecta no primeiro botão apertado (o primeiro evento já marca "conectado"); (2) o botão "voltar" do sistema continua abrindo o menu do jogo, útil com a tela sem botões.
