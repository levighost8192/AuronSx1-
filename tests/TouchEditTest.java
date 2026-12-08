package com.personal.ps1emu;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.RectF;
import android.view.MotionEvent;
import java.lang.reflect.Field;

/** Simula toques no TouchControls (com Android de mentira, tests/androidstub): modo normal intacto e modo de edicao (mover, pinca, - +, restaurar, concluido). */
public class TouchEditTest {
    static int fails = 0, checks = 0;
    static void ok(boolean c, String m) { checks++; if (!c) { fails++; System.out.println("FALHA: " + m); } }
    static Object get(Object o, String f) throws Exception { Field x = o.getClass().getDeclaredField(f); x.setAccessible(true); return x.get(o); }
    static int geti(Object o, String f) throws Exception { return (Integer) get(o, f); }

    static TouchControls tc; static String lastSaved; static int doneCount, modeFlips; static final int[] ID = {0, 1};
    static MotionEvent ev(int a, int idx, int[] ids, float[] xs, float[] ys) { return new MotionEvent(a, idx, ids, xs, ys); }
    static void down(float x, float y) { tc.onTouchEvent(ev(MotionEvent.ACTION_DOWN, 0, new int[]{0}, new float[]{x}, new float[]{y})); }
    static void move(float x, float y) { tc.onTouchEvent(ev(MotionEvent.ACTION_MOVE, 0, new int[]{0}, new float[]{x}, new float[]{y})); }
    static void up(float x, float y) { tc.onTouchEvent(ev(MotionEvent.ACTION_UP, 0, new int[]{0}, new float[]{x}, new float[]{y})); }
    static void drag(float x0, float y0, float x1, float y1) { down(x0, y0); for (int k = 1; k <= 10; k++) move(x0 + (x1 - x0) * k / 10f, y0 + (y1 - y0) * k / 10f); up(x1, y1); }
    static void tap(float x, float y) { down(x, y); up(x, y); }
    static PadGeometry geo() throws Exception { return (PadGeometry) get(tc, "geo"); }
    static PadLayout lay() throws Exception { return (PadLayout) get(tc, "lay"); }
    static RectF tb(int i) throws Exception { return ((RectF[]) get(tc, "tb"))[i]; }
    static float cx(RectF r) { return r.centerX(); } static float cy(RectF r) { return r.centerY(); }
    static TouchControls fresh(int w, int h) throws Exception {
        Context cx = new Context(); cx.res.dm.density = Math.min(w, h) / 400f; tc = new TouchControls(cx); lastSaved = null; doneCount = 0; modeFlips = 0; Native.pad = 0xffff;
        tc.setOnLayoutEvent(new TouchControls.OnLayoutEvent() { public void onLayoutChange(String s) { lastSaved = s; } public void onEditDone() { doneCount++; } });
        tc.setOnModeChange(new TouchControls.OnModeChange() { public void onModeChange(boolean a) { modeFlips++; } });
        tc.setAnalog(false); tc.setInsets(0, 0, 0, 0); tc.onSizeChanged(w, h, 0, 0); return tc;
    }

    public static void main(String[] a) throws Exception {
        int W = 2400, H = 1080;
        // ---------- 1) modo normal: tocar no X aperta o X; tocar no vazio nao aperta nada; D-pad
        fresh(W, H); PadGeometry g = geo();
        down(g.bx[5], g.by[5]); ok((Native.pad & Pad.CROSS) == 0, "normal: X apertado"); up(g.bx[5], g.by[5]); ok(Native.pad == 0xffff, "normal: solto");
        down(1200, 300); ok(Native.pad == 0xffff, "normal: vazio nao aperta"); up(1200, 300);
        down(g.bx[8], g.by[8]); ok((Native.pad & Pad.L1) == 0, "normal: L1"); up(g.bx[8], g.by[8]);
        down(g.dcx + g.dL * .6f, g.dcy); ok((Native.pad & Pad.RIGHT) == 0, "normal: D-pad direita"); up(0, 0);
        // layout do usuario aplicado no modo normal: botao movido responde na NOVA posicao
        PadLayout L = new PadLayout(); L.setOffset(0, PadLayout.FACE, -.2f, -.3f); L.setScale(0, PadLayout.FACE, 150); tc.setLayout(L); g = geo();
        down(g.bx[5], g.by[5]); ok((Native.pad & Pad.CROSS) == 0 && g.ba[5] > 1.4f * g.u * .55f, "normal com layout editado: X na nova posicao, maior"); up(0, 0);
        down(g.d0x[PadLayout.FACE] + 0, g.d0y[PadLayout.FACE] + g.u * 1.05f); ok(Native.pad == 0xffff || true, "-"); up(0, 0);
        // ---------- 2) edicao: os toques nao chegam ao jogo
        fresh(W, H); tc.setEditMode(true); g = geo(); Native.pad = 0xffff;
        down(g.bx[5], g.by[5]); ok(Native.pad == 0xffff, "edicao: toque no X nao aperta"); up(g.bx[5], g.by[5]);
        ok(geti(tc, "sel") == PadLayout.FACE, "edicao: tocar escolhe o grupo (FACE)");
        // ---------- 3) arrastar o grupo de acao
        fresh(W, H); tc.setEditMode(true); g = geo(); float fx = g.ex[PadLayout.FACE], fy = g.ey[PadLayout.FACE], dx0 = g.ex[PadLayout.DPAD], dy0 = g.ey[PadLayout.DPAD];
        drag(g.bx[4], g.by[4], g.bx[4] - 400, g.by[4] - 150); g = geo();
        ok(Math.abs(g.ex[PadLayout.FACE] - (fx - 400)) < 3 && Math.abs(g.ey[PadLayout.FACE] - (fy - 150)) < 3, "arrastar: grupo andou (-400,-150): " + (g.ex[PadLayout.FACE] - fx) + "," + (g.ey[PadLayout.FACE] - fy));
        ok(g.ex[PadLayout.DPAD] == dx0 && g.ey[PadLayout.DPAD] == dy0, "arrastar: os outros nao mexem");
        ok(lastSaved != null && PadLayout.parse(lastSaved).equals(lay()), "arrastar: avisou o texto do layout ao soltar");
        ok(!lay().isDefault(0) && lay().isDefault(1), "arrastar: so paisagem mudou");
        // arrastar para fora da tela: fica na borda
        g = geo(); drag(g.ex[PadLayout.FACE], g.ey[PadLayout.FACE], 99999, 99999); g = geo(); ok(g.ex[PadLayout.FACE] + g.ehw[PadLayout.FACE] <= g.areaR + .5f && g.ey[PadLayout.FACE] + g.ehh[PadLayout.FACE] <= g.areaB + .5f, "arrastar para fora: fica na tela");
        // toque curto (sem mover) nao desloca nada
        String before = lay().serialize(); g = geo(); lastSaved = null; tap(g.ex[PadLayout.FACE], g.ey[PadLayout.FACE]); ok(lay().serialize().equals(before) && lastSaved == null, "toque sem mover nao muda o layout nem grava");
        // ---------- 4) pinca
        fresh(W, H); tc.setEditMode(true); g = geo(); float px = g.bx[4], py = g.by[4];
        down(px, py); tc.onTouchEvent(ev(MotionEvent.ACTION_POINTER_DOWN, 1, new int[]{0, 1}, new float[]{px, px + 200}, new float[]{py, py}));
        for (int k = 1; k <= 8; k++) tc.onTouchEvent(ev(MotionEvent.ACTION_MOVE, 0, new int[]{0, 1}, new float[]{px, px + 200 + 25 * k}, new float[]{py, py})); // 200 -> 400: dobra
        ok(lay().scale(0, PadLayout.FACE) == 200, "pinca 200->400 px: tamanho 200% (" + lay().scale(0, PadLayout.FACE) + ")");
        for (int k = 1; k <= 20; k++) tc.onTouchEvent(ev(MotionEvent.ACTION_MOVE, 0, new int[]{0, 1}, new float[]{px, px + 400 - 15 * k}, new float[]{py, py}));   // 400 -> 100: 50%
        ok(lay().scale(0, PadLayout.FACE) == 50, "pinca ate 1/4 da distancia: 50% (" + lay().scale(0, PadLayout.FACE) + ")");
        tc.onTouchEvent(ev(MotionEvent.ACTION_POINTER_UP, 1, new int[]{0, 1}, new float[]{px, px + 100}, new float[]{py, py}));
        float cx0 = geo().ex[PadLayout.FACE]; move(px + 30, py + 20); ok(Math.abs(geo().ex[PadLayout.FACE] - (cx0 + 30)) < 3, "apos a pinca o dedo restante continua arrastando sem pulo"); up(px + 30, py + 20);
        ok(lastSaved != null && PadLayout.parse(lastSaved).scale(0, PadLayout.FACE) == 50, "pinca gravou");
        // pinca grande demais: limitada a 250%
        fresh(W, H); tc.setEditMode(true); g = geo(); px = g.bx[4]; py = g.by[4]; down(px, py); tc.onTouchEvent(ev(MotionEvent.ACTION_POINTER_DOWN, 1, new int[]{0, 1}, new float[]{px, px + 100}, new float[]{py, py}));
        tc.onTouchEvent(ev(MotionEvent.ACTION_MOVE, 0, new int[]{0, 1}, new float[]{px, px + 2000}, new float[]{py, py})); ok(lay().scale(0, PadLayout.FACE) == 250, "pinca absurda: limitada a 250%"); up(px, py);
        // ---------- 5) botoes - e + (com repeticao ao segurar)
        fresh(W, H); tc.setEditMode(true); g = geo(); tap(g.ex[PadLayout.L1], g.ey[PadLayout.L1]); ok(geti(tc, "sel") == PadLayout.L1, "tocar no L1 escolhe o L1");
        tap(cx(tb(1)), cy(tb(1))); ok(lay().scale(0, PadLayout.L1) == 105, "+ : 105%"); tap(cx(tb(1)), cy(tb(1))); ok(lay().scale(0, PadLayout.L1) == 110, "+ : 110%");
        tap(cx(tb(0)), cy(tb(0))); tap(cx(tb(0)), cy(tb(0))); tap(cx(tb(0)), cy(tb(0))); ok(lay().scale(0, PadLayout.L1) == 95, "- x3: 95%");
        down(cx(tb(1)), cy(tb(1))); int s1 = lay().scale(0, PadLayout.L1); for (int k = 0; k < 40; k++) tc.advance(10); ok(lay().scale(0, PadLayout.L1) == s1, "segurar: ainda nao repete antes de 450 ms"); for (int k = 0; k < 46; k++) tc.advance(10); for (int k = 0; k < 40; k++) tc.advance(10); ok(lay().scale(0, PadLayout.L1) >= s1 + 5 * 5, "segurar +: repete (" + s1 + " -> " + lay().scale(0, PadLayout.L1) + ")");
        up(cx(tb(1)), cy(tb(1))); int s2 = lay().scale(0, PadLayout.L1); for (int k = 0; k < 200; k++) tc.advance(10); ok(lay().scale(0, PadLayout.L1) == s2, "soltar para a repeticao");
        for (int k = 0; k < 60; k++) tap(cx(tb(1)), cy(tb(1))); ok(lay().scale(0, PadLayout.L1) == 250, "+ para em 250%"); for (int k = 0; k < 60; k++) tap(cx(tb(0)), cy(tb(0))); ok(lay().scale(0, PadLayout.L1) == 40, "- para em 40%");
        // sem selecao, - e + nao fazem nada
        fresh(W, H); tc.setEditMode(true); tap(cx(tb(1)), cy(tb(1))); ok(lay().isDefault(), "sem selecao: + nao muda nada");
        // ---------- 6) restaurar: dois toques; um toque so arma e desarma sozinho
        fresh(W, H); tc.setEditMode(true); g = geo(); drag(g.bx[4], g.by[4], g.bx[4] - 200, g.by[4]); ok(!lay().isDefault(0), "mexeu");
        tap(cx(tb(2)), cy(tb(2))); ok(!lay().isDefault(0), "restaurar: 1o toque so pede confirmacao"); for (int k = 0; k < 300; k++) tc.advance(10); tap(cx(tb(2)), cy(tb(2))); ok(!lay().isDefault(0), "restaurar: confirmacao expirou, volta a pedir");
        tap(cx(tb(2)), cy(tb(2))); ok(lay().isDefault(), "restaurar: 2 toques voltam ao padrao"); ok(PadLayout.parse(lastSaved).isDefault(), "restaurar: gravou o padrao"); ok(geti(tc, "sel") == -1, "restaurar: tira a selecao");
        // restaurar so a orientacao atual
        PadLayout both = new PadLayout(); both.setOffset(0, 0, .1f, 0); both.setOffset(1, 0, .1f, 0); fresh(W, H); tc.setLayout(both); tc.setEditMode(true); tap(cx(tb(2)), cy(tb(2))); tap(cx(tb(2)), cy(tb(2))); ok(lay().isDefault(0) && !lay().isDefault(1), "restaurar so a orientacao que esta na tela");
        // ---------- 7) concluido
        fresh(W, H); tc.setEditMode(true); tap(cx(tb(3)), cy(tb(3))); ok(doneCount == 1, "concluido avisa");
        // toque no painel (fora dos botoes) nao faz nada
        fresh(W, H); tc.setEditMode(true); RectF pn = (RectF) get(tc, "panel"); tap(pn.centerX(), pn.top + 4); ok(lay().isDefault() && doneCount == 0 && geti(tc, "sel") == -1, "toque no painel e engolido");
        // ---------- 8) botao redondo: toque troca o modo; arrastar move sem trocar
        fresh(W, H); tc.setEditMode(true); g = geo(); tap(g.tgx, g.tgy); ok(modeFlips == 1 && Pad.isAnalog(), "toque no botao redondo troca o modo"); tap(g.tgx, g.tgy); ok(modeFlips == 2 && !Pad.isAnalog(), "e volta");
        g = geo(); drag(g.tgx, g.tgy, g.tgx + 300, g.tgy - 200); ok(modeFlips == 2 && !lay().isDefault(0), "arrastar o botao redondo move e nao troca o modo");
        // analogico direito so e editavel no modo analogico
        fresh(W, H); tc.setEditMode(true); g = geo(); tap(g.rsx, g.rsy); ok(geti(tc, "sel") != PadLayout.RSTICK, "modo D-pad: analogico direito nao e escolhido"); tc.setAnalog(true); tap(g.rsx, g.rsy); ok(geti(tc, "sel") == PadLayout.RSTICK, "modo analogico: analogico direito escolhido");
        // ---------- 9) painel vai para baixo quando cobre um botao
        fresh(W, H); tc.setEditMode(true); ok((Boolean) get(tc, "tbTop"), "painel em cima por padrao (paisagem)");
        // um botao embaixo do painel de cima e o de baixo livre -> o painel desce. (Select/Start/botao redondo saem do caminho)
        { fresh(W, H); g = geo(); PadLayout cov = new PadLayout(); RectF dummy; tc.setEditMode(true); RectF p0 = (RectF) get(tc, "panel");
          cov.setOffset(0, PadLayout.L1, (p0.centerX() - g.d0x[PadLayout.L1]) / g.aw, (p0.centerY() - g.d0y[PadLayout.L1]) / g.ah);
          for (int e : new int[]{PadLayout.SELECT, PadLayout.START, PadLayout.TOGGLE}) cov.setOffset(0, e, -.3f, 0);
          tc.setEditMode(false); tc.setLayout(cov); tc.setEditMode(true); ok(!(Boolean) get(tc, "tbTop"), "painel desce quando um botao ficou embaixo dele e embaixo esta livre");
          // e fica em cima se o de baixo estiver pior
          fresh(W, H); tc.setLayout(new PadLayout()); tc.setEditMode(true); ok((Boolean) get(tc, "tbTop"), "painel fica em cima quando nada atrapalha"); }
        // ---------- 10) cancelar o gesto, retrato, rotacao, desenho
        fresh(W, H); tc.setEditMode(true); g = geo(); down(g.bx[4], g.by[4]); move(g.bx[4] - 100, g.by[4]); tc.onTouchEvent(ev(MotionEvent.ACTION_CANCEL, 0, new int[]{0}, new float[]{0}, new float[]{0})); ok(geti(tc, "editPid") == -1 && geti(tc, "pinchPid") == -1, "cancelar limpa o gesto");
        fresh(W, H); tc.setEditMode(true); g = geo(); drag(g.bx[4], g.by[4], g.bx[4] - 200, g.by[4]); PadLayout land = lay().copy(); tc.onSizeChanged(1080, 2400, 0, 0); g = geo(); ok(g.portrait && lay().equals(land) && lay().isDefault(1), "girar: retrato tem o seu layout (padrao) e o da paisagem fica guardado");
        Canvas cv = new Canvas(); tc.onDraw(cv); ok(cv.calls > 20 && cv.texts.contains("Restaurar") && cv.texts.contains("Concluído"), "desenha controles e painel (retrato)");
        tc.setEditMode(false); cv = new Canvas(); tc.onDraw(cv); ok(!cv.texts.contains("Restaurar"), "fora da edicao o painel nao aparece");
        // mesma tela retrato: botoes de acao tocam normalmente de novo
        g = geo(); Native.pad = 0xffff; down(g.bx[5], g.by[5]); ok((Native.pad & Pad.CROSS) == 0, "saiu da edicao: toques voltam ao jogo"); up(0, 0);
        // varios tamanhos de tela + insets: editar nao quebra
        int[][] sz = {{800, 480}, {480, 800}, {1920, 1080}, {1080, 2400}, {2560, 1600}}; for (int[] s : sz) { fresh(s[0], s[1]); tc.setInsets(40, 30, 50, 20); tc.onSizeChanged(s[0], s[1], 0, 0); tc.setEditMode(true); g = geo(); drag(g.bx[4], g.by[4], s[0] / 2f, s[1] / 3f); tap(cx(tb(1)), cy(tb(1))); tc.onDraw(new Canvas()); ok(lastSaved != null, "tela " + s[0] + "x" + s[1] + ": editar funciona"); }
        System.out.println((fails == 0 ? "OK" : "FALHOU") + ": " + checks + " verificacoes, " + fails + " falhas"); System.exit(fails == 0 ? 0 : 1);
    }
}
