package com.personal.ps1emu;
/**
 * Regra de visibilidade dos botoes na tela quando ha gamepad fisico (Bluetooth/USB). Sem dependencia do Android para poder ser testada no PC
 * (tests/PadVisibilityTest.java).
 *  - gamepad conectado (e a opcao ligada): os botoes somem;
 *  - tocar na tela: os botoes voltam (esse primeiro toque nao aperta nada: o gesto inteiro e consumido);
 *  - apertar um botao/analogico do gamepad (sem dedo na tela): somem de novo;
 *  - gamepad desconectado, opcao desligada ou fora do jogo (biblioteca aberta): vale o comportamento normal.
 */
public final class PadVisibility {
    private boolean autoHide = true, connected = false, reveal = false, touching = false, swallow = false;

    public void setAutoHide(boolean on) { autoHide = on; reveal = false; }
    public boolean autoHide() { return autoHide; }
    public boolean connected() { return connected; }
    /** os botoes da tela devem estar visiveis agora? */
    public boolean wanted(boolean libraryVisible) { return !libraryVisible && !(autoHide && connected && !reveal); }
    /** ao entrar no jogo (ou na biblioteca) a escolha "mostrar por toque" e esquecida */
    public void resetReveal() { reveal = false; }
    /** lista de dispositivos mudou; devolve true se o estado "ha gamepad" mudou */
    public boolean setConnected(boolean now) { if (now == connected) return false; connected = now; reveal = false; return true; }
    /** o usuario usou o gamepad; devolve true se a visibilidade pode ter mudado */
    public boolean padActivity() {
        if (!autoHide) return false; boolean ch = false;
        if (!connected) { connected = true; ch = true; }
        if (reveal && !touching) { reveal = false; ch = true; }
        return ch; }
    /** ACTION_DOWN com o jogo em primeiro plano (sem biblioteca/configuracoes na frente). Devolve true se este gesto deve ser consumido (so revelou os botoes). */
    public boolean touchDown(boolean gameInFront) {
        touching = true; swallow = false;
        if (gameInFront && autoHide && connected && !reveal) { reveal = true; swallow = true; }
        return swallow; }
    /** o gesto atual (qualquer evento) deve ser consumido? */
    public boolean swallowing() { return swallow; }
    public void touchEnd() { touching = false; swallow = false; }
}
