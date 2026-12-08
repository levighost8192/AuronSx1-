import com.personal.ps1emu.PadVisibility;
/** uso: javac -d /tmp/pvt android/app/src/main/java/com/personal/ps1emu/PadVisibility.java tests/PadVisibilityTest.java && java -cp /tmp/pvt PadVisibilityTest */
public class PadVisibilityTest {
    static int fails = 0;
    static void check(boolean c, String m) { if (!c) { System.out.println("FALHOU: " + m); fails++; } }
    public static void main(String[] a) {
        PadVisibility p = new PadVisibility();
        check(p.wanted(false), "sem gamepad: botoes visiveis no jogo");
        check(!p.wanted(true), "biblioteca aberta: sem botoes");
        // conecta
        check(p.setConnected(true), "conectar muda o estado"); check(!p.setConnected(true), "conectar de novo nao muda");
        check(!p.wanted(false), "gamepad conectado: botoes somem");
        // toque revela e e consumido
        check(p.touchDown(true), "primeiro toque so revela (consumido)"); check(p.swallowing(), "gesto consumido");
        check(p.wanted(false), "apos o toque: botoes visiveis"); p.touchEnd(); check(!p.swallowing(), "gesto acabou");
        // com botoes visiveis, o toque seguinte vai para os botoes
        check(!p.touchDown(true), "toque com botoes visiveis nao e consumido"); check(!p.swallowing(), "nao consumido");
        // pad enquanto o dedo esta na tela: nao esconde
        check(!p.padActivity(), "gamepad com dedo na tela: nada muda"); check(p.wanted(false), "continuam visiveis"); p.touchEnd();
        // pad sem dedo: esconde
        check(p.padActivity(), "gamepad sem dedo: esconde"); check(!p.wanted(false), "escondidos");
        check(!p.padActivity(), "outro aperto: sem mudanca");
        // toque fora do jogo (biblioteca/config na frente) nao revela
        check(!p.touchDown(false), "toque na biblioteca nao e consumido"); p.touchEnd(); check(!p.wanted(false), "continua oculto");
        // entrar/sair do jogo esquece o "revelado"
        p.touchDown(true); p.touchEnd(); check(p.wanted(false), "revelado"); p.resetReveal(); check(!p.wanted(false), "resetReveal esconde de novo");
        // desconectar
        check(p.setConnected(false), "desconectar muda"); check(p.wanted(false), "sem gamepad: botoes voltam");
        // desligar a opcao
        p.setConnected(true); check(!p.wanted(false), "oculto"); p.setAutoHide(false); check(p.wanted(false), "opcao desligada: sempre visiveis");
        check(!p.touchDown(true), "opcao desligada: toque nao e consumido"); p.touchEnd(); check(!p.padActivity(), "opcao desligada: gamepad nao muda nada");
        // ligar de novo
        p.setAutoHide(true); check(!p.wanted(false), "opcao ligada de novo com gamepad: oculto");
        // gamepad detectado so pelo primeiro evento (sem aviso do sistema)
        PadVisibility q = new PadVisibility(); check(q.padActivity(), "evento de gamepad desconhecido marca como conectado"); check(!q.wanted(false), "e esconde");
        // ACTION_CANCEL no meio do gesto consumido
        PadVisibility r = new PadVisibility(); r.setConnected(true); r.touchDown(true); r.touchEnd(); check(!r.swallowing(), "cancel/up limpa o consumo");
        System.out.println(fails == 0 ? "PadVisibility: tudo OK" : "PadVisibility: " + fails + " falhas"); System.exit(fails == 0 ? 0 : 1);
    }
}
