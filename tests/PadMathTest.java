import com.personal.ps1emu.PadMath;
/** uso: javac -d /tmp/pmt android/app/src/main/java/com/personal/ps1emu/PadMath.java tests/PadMathTest.java && java -cp /tmp/pmt PadMathTest */
public class PadMathTest {
    static int fails = 0;
    static void check(boolean c, String m) { if (!c) { System.out.println("FALHOU: " + m); fails++; } }
    static final int U = PadMath.UP, R = PadMath.RIGHT, D = PadMath.DOWN, L = PadMath.LEFT;
    static int at(double deg, double mag, int prev) { double a = Math.toRadians(deg); return PadMath.dpad8((float) (Math.cos(a) * mag), (float) (Math.sin(a) * mag), prev, 0.22f, 0.15f); }   // 0 graus = direita, 90 = baixo (Y para baixo)
    public static void main(String[] a) {
        // direcoes puras e diagonais
        check(at(0, 1, 0) == R, "direita"); check(at(90, 1, 0) == D, "baixo"); check(at(180, 1, 0) == L, "esquerda"); check(at(270, 1, 0) == U, "cima");
        check(at(45, 1, 0) == (R | D), "diag dir+baixo"); check(at(135, 1, 0) == (L | D), "diag esq+baixo"); check(at(225, 1, 0) == (L | U), "diag esq+cima"); check(at(315, 1, 0) == (R | U), "diag dir+cima");
        // largura dos setores (sem histerese, de 0.5 graus em 0.5): cardinais ~53 graus, diagonais ~37 graus
        int card = 0, diag = 0; for (int i = 0; i < 720; i++) { int r = at(i * 0.5, 1, 0); if (Integer.bitCount(r) == 1) card++; else if (Integer.bitCount(r) == 2) diag++; else check(false, "setor invalido " + i); }
        double cw = card * 0.5 / 4, dw = diag * 0.5 / 4;
        check(Math.abs(cw - 53.1) < 1.0, "cardeal ~53 graus, deu " + cw); check(Math.abs(dw - 36.9) < 1.0, "diagonal ~37 graus, deu " + dw);
        // simetria: as 4 direcoes cardeais tem a mesma largura; as diagonais tambem
        int[] cnt = new int[4]; for (int i = 0; i < 3600; i++) { int r = at(i * 0.1, 1, 0); if (r == R) cnt[0]++; else if (r == D) cnt[1]++; else if (r == L) cnt[2]++; else if (r == U) cnt[3]++; }
        check(Math.abs(cnt[0] - cnt[1]) <= 2 && Math.abs(cnt[1] - cnt[2]) <= 2 && Math.abs(cnt[2] - cnt[3]) <= 2, "cardeais simetricos");
        // um empurrao quase reto (15 graus fora do eixo) nao vira diagonal
        check(at(15, 1, 0) == R && at(-15, 1, 0) == R && at(75, 1, 0) == D, "quase reto continua cardeal");
        // zona morta com histerese
        check(at(0, 0.10, 0) == 0, "dentro da zona morta"); check(at(0, 0.20, 0) == 0, "abaixo de enter sem estar ligado"); check(at(0, 0.25, 0) == R, "acima de enter");
        check(at(0, 0.18, R) == R, "ligado continua ate exit"); check(at(0, 0.14, R) == 0, "abaixo de exit desliga");
        // histerese de diagonal: liga em >50% do dominante, so solta abaixo de 34%
        float ax = 1f; check(PadMath.dpad8(ax, 0.45f, 0, .22f, .15f) == R, "45% nao liga a diagonal"); check(PadMath.dpad8(ax, 0.55f, 0, .22f, .15f) == (R | D), "55% liga");
        check(PadMath.dpad8(ax, 0.40f, R | D, .22f, .15f) == (R | D), "40% continua"); check(PadMath.dpad8(ax, 0.30f, R | D, .22f, .15f) == R, "30% solta");
        // sem piscar: um dedo oscilando 1% em volta do limite muda no maximo 1 vez
        { int prev = 0, changes = 0, last = -1; for (int i = 0; i < 400; i++) { float y = 0.50f + (float) Math.sin(i * 0.7) * 0.02f; int r = PadMath.dpad8(1f, y, prev, .22f, .15f); if (r != last) { changes++; last = r; } prev = r; }
          check(changes <= 2, "oscilacao em torno do limite: " + changes + " mudancas (sem histerese seriam dezenas)"); }
        // zona morta radial: continua (sem degrau) e reescalada
        float[] o = new float[2];
        PadMath.radial(0.10f, 0, 0.12f, 0.95f, o); check(o[0] == 0 && o[1] == 0, "dentro da zona morta = 0");
        PadMath.radial(0.1201f, 0, 0.12f, 0.95f, o); check(o[0] < 0.01f, "logo apos a zona morta o valor quase nao pula: " + o[0]);
        PadMath.radial(0.95f, 0, 0.12f, 0.95f, o); check(Math.abs(o[0] - 1f) < 1e-5, "na saturacao = 1"); PadMath.radial(0.5f, 0.5f, 0.12f, 0.95f, o);
        check(Math.abs(o[0] - o[1]) < 1e-6 && o[0] > 0 && o[0] < 1, "direcao preservada na diagonal");
        { float prev = -1; boolean mono = true; for (int i = 0; i <= 100; i++) { PadMath.radial(i / 100f, 0, 0.12f, 0.95f, o); if (o[0] < prev - 1e-6) mono = false; prev = o[0]; } check(mono, "monotonico"); }
        PadMath.radial(0.7f, 0.7f, 0.12f, 0.95f, o); check(Math.hypot(o[0], o[1]) <= 1.0001, "norma nunca passa de 1 (diagonal do gate quadrado: " + Math.hypot(o[0], o[1]) + ")");
        PadMath.radial(1f, 1f, 0.12f, 0.95f, o); check(Math.hypot(o[0], o[1]) <= 1.0001 && Math.abs(Math.hypot(o[0], o[1]) - 1) < 1e-5, "canto do gate quadrado vira a borda do circulo");
        // byte do PS1
        check(PadMath.toByte(0) == 128, "centro 128"); check(PadMath.toByte(1) == 255, "direita 255"); check(PadMath.toByte(-1) == 0, "esquerda 0"); check(PadMath.toByte(2) == 255 && PadMath.toByte(-3) == 0, "limites");
        check(PadMath.toByte(0.5f) == 192 && PadMath.toByte(-0.5f) == 64, "meio curso");
        System.out.println(fails == 0 ? "PadMathTest: tudo OK" : "PadMathTest: " + fails + " FALHA(S)"); System.exit(fails == 0 ? 0 : 1);
    }
}
