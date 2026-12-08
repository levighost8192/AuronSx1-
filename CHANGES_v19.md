# ps1emu v19 — aba "Controles" nas configurações + "Desativar segundo analógico"

Base: v18. Configurações agora tem três abas: **Geral | Gráficos | Controles**.

**Controles > Analógicos > Desativar segundo analógico** (desligado por padrão; preferência `norstick`, vale na hora ao voltar ao jogo):
- O analógico direito **some da tela** e deixa de capturar toques (o espaço fica livre).
- O analógico direito do **gamepad físico** (Z/RZ) também é ignorado, e o jogo recebe o analógico direito sempre no centro.
- O analógico esquerdo, o botão redondo D-pad ⇄ analógico e todos os botões continuam iguais.

Arquivos: `SettingsView.java` (aba, `Listener.onNoRightStick`, `setNoRightStick`; `addToggle/addSection` aceitam o painel de destino), `Pad.java` (`setRightStickDisabled`),
`TouchControls.java` (não desenha/não captura o direito), `MainActivity.java` (preferência e ligação).
Verificação: Java sem erros próprios (checado sem o android.jar); núcleo C inalterado desde a v18. Não rodei no aparelho.
