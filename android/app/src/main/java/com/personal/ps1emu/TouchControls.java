package com.personal.ps1emu;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.CornerPathEffect;
import android.graphics.DashPathEffect;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;

/**
 * Controles na tela (multitoque) no estilo do controle de PS1 do DuckStation: so linhas brancas finas e translucidas,
 * sem preenchimento (o preenchimento so aparece enquanto o botao esta pressionado).
 * D-pad em cruz, simbolos triangulo/circulo/xis/quadrado, L1/L2/R1/R2 e Select/Start em formato de pilula.
 * Entre Select e Start ha um botao redondo pequeno que alterna entre D-pad e ANALOGICOS (DualShock): no modo analogico a cruz some e entram
 * dois analogicos (esquerdo no lugar da cruz, direito perto dos simbolos). Cada analogico acompanha o dedo que o tocou (multitoque) e
 * a posicao e relativa ao centro dele, como no DuckStation.
 *
 * v37: modo de EDICAO (setEditMode): arrastar um botao/grupo o move, pinca (dois dedos) ou os botoes - e + mudam o tamanho; o layout fica num PadLayout
 * (um para paisagem e outro para retrato) e a conta das posicoes esta em PadGeometry (testada no PC). Sem editar, tudo funciona como antes.
 */
public class TouchControls extends View {
    private static final int LINE_ALPHA = 0xB0;     // 0..255: transparencia das linhas (menor = mais transparente)
    private static final int PRESS_ALPHA = 0x50;    // preenchimento enquanto pressionado
    private static final int CIRCLE = 0, RECT = 1, ARM = 2;

    private final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG), fill = new Paint(Paint.ANTI_ALIAS_FLAG), text = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path tmp = new Path(), cross = new Path();
    private final RectF rf = new RectF();
    private float u; private CornerPathEffect corner;
    private final PadGeometry geo = new PadGeometry(); private PadLayout lay = new PadLayout();   // posicoes calculadas e layout do usuario

    /** avisado quando o botao redondo troca o modo (true = analogico) */
    public interface OnModeChange { void onModeChange(boolean analog); }
    private OnModeChange modeListener; private boolean analog;
    public void setOnModeChange(OnModeChange l) { modeListener = l; }
    /** define o modo sem avisar o ouvinte (usado ao iniciar com a preferencia salva) */
    public void setAnalog(boolean on) { analog = on; Pad.setAnalog(on); invalidate(); }
    /** edicao do layout: onLayoutChange recebe o texto do layout para guardar; onEditDone = o usuario tocou em Concluido */
    public interface OnLayoutEvent { void onLayoutChange(String serialized); void onEditDone(); }
    private OnLayoutEvent layoutListener;
    public void setOnLayoutEvent(OnLayoutEvent l) { layoutListener = l; }
    /** define o layout (posicao e tamanho dos botoes) sem avisar o ouvinte */
    public void setLayout(PadLayout l) { lay = l == null ? new PadLayout() : l.copy(); relayout(); }
    private void relayout() { if (lw > 0 && lh > 0) doLayout(lw, lh); invalidate(); }

    private static class Stick { float cx, cy, r, kr, dx, dy, kx, ky; int pid = -1; }   // dx,dy = saida (-1..1, Y para baixo, com zona morta); kx,ky = posicao da bolinha (sem zona morta)
    private final Stick ls = new Stick(), rs = new Stick();
    private float tgx, tgy, tgr; private int togglePid = -1;                         // botao redondo (centro e raio)
    private float dcx, dcy, dL; private int dpPid = -1, dpBits, dpBits_prev;                      // cruz: centro, alcance e o dedo que a segura; direcoes ligadas
    private final boolean[] was = new boolean[14];                                    // botoes que ja estavam apertados (histerese do toque)
    private final float[] tmpv = new float[2];

    private static class Btn {
        final int bit, shape; final String label; float cx, cy, a, b; boolean down;   // a,b = raio ou meia-largura/meia-altura
        Btn(int bit, int shape, String label) { this.bit = bit; this.shape = shape; this.label = label; }
    }
    // 0-3 direcoes | 4-7 simbolos | 8-11 ombros | 12-13 start/select
    private final Btn[] b = {
        new Btn(Pad.UP, ARM, "U"), new Btn(Pad.DOWN, ARM, "D"), new Btn(Pad.LEFT, ARM, "L"), new Btn(Pad.RIGHT, ARM, "R"),
        new Btn(Pad.TRIANGLE, CIRCLE, "T"), new Btn(Pad.CROSS, CIRCLE, "X"), new Btn(Pad.SQUARE, CIRCLE, "S"), new Btn(Pad.CIRCLE, CIRCLE, "O"),
        new Btn(Pad.L1, RECT, "L1"), new Btn(Pad.R1, RECT, "R1"), new Btn(Pad.L2, RECT, "L2"), new Btn(Pad.R2, RECT, "R2"),
        new Btn(Pad.START, RECT, "START"), new Btn(Pad.SELECT, RECT, "SELECT") };

    public TouchControls(Context c) {
        super(c);
        line.setStyle(Paint.Style.STROKE); line.setStrokeJoin(Paint.Join.ROUND); line.setStrokeCap(Paint.Cap.ROUND); line.setColor(0xFFFFFFFF);
        fill.setStyle(Paint.Style.FILL); fill.setColor(0xFFFFFFFF);
        text.setTextAlign(Paint.Align.CENTER); text.setColor(0xFFFFFFFF); text.setFakeBoldText(true);
        setBackgroundColor(0);
    }

    private int il, it, ir, ib, lw, lh;   // recortes (entalhe, barra de gestos) e tamanho atual da view
    /** margens seguras em px (esquerda, topo, direita, base); reposiciona os botoes */
    public void setInsets(int l, int t, int r, int bt) {
        if (l == il && t == it && r == ir && bt == ib) return;
        il = l; it = t; ir = r; ib = bt; if (lw > 0 && lh > 0) doLayout(lw, lh); invalidate();
    }
    @Override protected void onSizeChanged(int w, int h, int ow, int oh) { lw = w; lh = h; doLayout(w, h); }

    /** Paisagem: D-pad e simbolos nos cantos de baixo, ombros nos cantos de cima.
     *  Retrato: a imagem 4:3 fica no topo (ver GameView) e todos os controles ficam agrupados na area de baixo, ao alcance dos polegares.
     *  A conta esta em PadGeometry (com o layout padrao da exatamente as posicoes de sempre; o layout do usuario desloca/escala cada grupo). */
    private void doLayout(int w, int h) {
        geo.compute(w, h, il, it, ir, ib, lay); u = geo.u;
        line.setStrokeWidth(Math.max(2f, u * 0.045f)); text.setTextSize(u * 0.36f); corner = new CornerPathEffect(u * .14f);
        for (int i = 0; i < b.length; i++) place(i, geo.bx[i], geo.by[i], geo.ba[i], geo.bb[i]);
        tgx = geo.tgx; tgy = geo.tgy; tgr = geo.tgr;                                   // botao redondo entre Select e Start
        ls.cx = geo.lsx; ls.cy = geo.lsy; ls.r = geo.lsr; ls.kr = geo.lskr;             // analogicos: o esquerdo no lugar da cruz
        rs.cx = geo.rsx; rs.cy = geo.rsy; rs.r = geo.rsr; rs.kr = geo.rskr;
        dcx = geo.dcx; dcy = geo.dcy; dL = geo.dL;
        float lx = dcx, ly = dcy, a = geo.crossA, L = dL; cross.rewind();               // contorno unico da cruz do D-pad
        cross.moveTo(lx - a, ly - L); cross.lineTo(lx + a, ly - L); cross.lineTo(lx + a, ly - a); cross.lineTo(lx + L, ly - a); cross.lineTo(lx + L, ly + a);
        cross.lineTo(lx + a, ly + a); cross.lineTo(lx + a, ly + L); cross.lineTo(lx - a, ly + L); cross.lineTo(lx - a, ly + a); cross.lineTo(lx - L, ly + a);
        cross.lineTo(lx - L, ly - a); cross.lineTo(lx - a, ly - a); cross.close();
        if (editMode) layoutToolbar();
    }
    private void place(int i, float x, float y, float a, float bb) { b[i].cx = x; b[i].cy = y; b[i].a = a; b[i].b = bb; }

    @Override protected void onDraw(Canvas c) {
        line.setAlpha(LINE_ALPHA); text.setAlpha(LINE_ALPHA);
        line.setPathEffect(corner);
        // --- D-pad: contorno em cruz + preenchimento do braco pressionado + seta em cada braco
        fill.setAlpha(PRESS_ALPHA); float sd = geo.sd, sf = geo.sf;       // sd/sf: tamanho escolhido do D-pad e dos botoes de acao
        if (!analog) for (int i = 0; i < 4; i++) if (b[i].down) { float ax = b[i].cx, ay = b[i].cy; rf.set(ax - u * .42f * sd, ay - u * .5f * sd, ax + u * .42f * sd, ay + u * .5f * sd);
            if (i >= 2) rf.set(ax - u * .5f * sd, ay - u * .42f * sd, ax + u * .5f * sd, ay + u * .42f * sd); c.drawRoundRect(rf, u * .1f * sd, u * .1f * sd, fill); }
        if (!analog) c.drawPath(cross, line);
        line.setPathEffect(null);
        if (!analog) for (int i = 0; i < 4; i++) arrow(c, b[i].cx, b[i].cy, i, sd);
        else { drawStick(c, ls); if (!Pad.isRightStickDisabled()) drawStick(c, rs); }
        drawToggle(c);
        // --- simbolos
        for (int i = 4; i < 8; i++) { Btn x = b[i]; if (x.down) { fill.setAlpha(PRESS_ALPHA); c.drawCircle(x.cx, x.cy, x.a, fill); } c.drawCircle(x.cx, x.cy, x.a, line); glyph(c, x.cx, x.cy, i, sf); }
        // --- ombros e start/select (pilulas)
        for (int i = 8; i < 14; i++) { Btn x = b[i]; rf.set(x.cx - x.a, x.cy - x.b, x.cx + x.a, x.cy + x.b); float r = x.b;
            if (x.down) { fill.setAlpha(PRESS_ALPHA); c.drawRoundRect(rf, r, r, fill); }
            c.drawRoundRect(rf, r, r, line);
            float ts = (i >= 12 ? u * .26f : u * .34f) * geo.es[SH_ELEM[i - 8]]; text.setTextSize(ts); c.drawText(x.label, x.cx, x.cy + ts * .35f, text); }
        text.setTextSize(u * .36f);
        if (editMode) drawEdit(c);
    }
    private static final int[] SH_ELEM = {PadLayout.L1, PadLayout.R1, PadLayout.L2, PadLayout.R2, PadLayout.START, PadLayout.SELECT};   // botao 8..13 -> elemento do layout
    /** analogico: circulo externo + botao (bolinha) que acompanha o dedo; a bolinha fica preenchida enquanto tocada */
    private void drawStick(Canvas c, Stick s) {
        c.drawCircle(s.cx, s.cy, s.r, line);
        float reach = s.r - s.kr, kx = s.cx + s.kx * reach, ky = s.cy + s.ky * reach;
        if (s.pid >= 0) { fill.setAlpha(PRESS_ALPHA); c.drawCircle(kx, ky, s.kr, fill); }
        c.drawCircle(kx, ky, s.kr, line); c.drawCircle(kx, ky, s.kr * .45f, line);
    }
    /** botao redondo: mostra o modo atual (cruz = D-pad, circulo com bolinha = analogico); tocar alterna */
    private void drawToggle(Canvas c) {
        c.drawCircle(tgx, tgy, tgr, line); float s = tgr * .5f;
        if (analog) { c.drawCircle(tgx, tgy, s * 1.05f, line); fill.setAlpha(LINE_ALPHA); c.drawCircle(tgx, tgy, s * .38f, fill); }
        else { c.drawLine(tgx - s, tgy, tgx + s, tgy, line); c.drawLine(tgx, tgy - s, tgx, tgy + s, line); }
    }
    /** seta (triangulo vazado) apontando para fora, dentro do braco da cruz */
    private void arrow(Canvas c, float x, float y, int dir, float k) {
        float s = u * .2f * k; tmp.rewind();
        switch (dir) { case 0: tmp.moveTo(x, y - s); tmp.lineTo(x - s, y + s * .7f); tmp.lineTo(x + s, y + s * .7f); break;
            case 1: tmp.moveTo(x, y + s); tmp.lineTo(x - s, y - s * .7f); tmp.lineTo(x + s, y - s * .7f); break;
            case 2: tmp.moveTo(x - s, y); tmp.lineTo(x + s * .7f, y - s); tmp.lineTo(x + s * .7f, y + s); break;
            default: tmp.moveTo(x + s, y); tmp.lineTo(x - s * .7f, y - s); tmp.lineTo(x - s * .7f, y + s); }
        tmp.close(); c.drawPath(tmp, line);
    }
    /** simbolos do PS1 desenhados com linhas: triangulo, xis, quadrado, circulo */
    private void glyph(Canvas c, float x, float y, int i, float k) {
        float s = u * .24f * k;
        if (i == 4) { tmp.rewind(); tmp.moveTo(x, y - s * 1.05f); tmp.lineTo(x - s * 1.05f, y + s * .85f); tmp.lineTo(x + s * 1.05f, y + s * .85f); tmp.close(); c.drawPath(tmp, line); }
        else if (i == 5) { c.drawLine(x - s, y - s, x + s, y + s, line); c.drawLine(x + s, y - s, x - s, y + s, line); }
        else if (i == 6) { rf.set(x - s, y - s, x + s, y + s); c.drawRect(rf, line); }
        else c.drawCircle(x, y, s * 1.05f, line);
    }

    private boolean inToggle(float x, float y) { float dx = x - tgx, dy = y - tgy, r = Math.max(tgr * 1.2f, u * .3f); return dx * dx + dy * dy <= r * r; }
    /** atualiza o analogico a partir do dedo `i`: a bolinha acompanha o dedo ate encostar na borda (o curso total e a bolinha tocando o circulo, como se ve);
     *  a saida tem zona morta radial pequena com reescala, sem degrau, e o dedo parado no centro nao mexe o personagem */
    private void moveStick(Stick s, MotionEvent e, int i) {
        float reach = s.r - s.kr;
        float dx = (e.getX(i) - s.cx) / reach, dy = (e.getY(i) - s.cy) / reach, len = (float) Math.sqrt(dx * dx + dy * dy);
        if (len > 1f) { dx /= len; dy /= len; }
        s.kx = dx; s.ky = dy;
        PadMath.radial(dx, dy, 0.07f, 1f, tmpv); s.dx = tmpv[0]; s.dy = tmpv[1];
    }
    /** solta todos os botoes e analogicos (usado quando os controles somem da tela por causa de um gamepad fisico) */
    public void releaseAll() {
        for (Btn x : b) x.down = false;
        ls.pid = rs.pid = togglePid = dpPid = -1; ls.dx = ls.dy = rs.dx = rs.dy = ls.kx = ls.ky = rs.kx = rs.ky = 0; dpBits = 0; java.util.Arrays.fill(was, false);
        Pad.setTouch(0); Pad.setTouchSticks(0, 0, 0, 0); invalidate();
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        if (editMode) return editTouch(e);
        int act = e.getActionMasked(), ai = e.getActionIndex(), n = e.getPointerCount();
        boolean cancel = act == MotionEvent.ACTION_CANCEL, lifting = act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_POINTER_UP;
        int upId = lifting ? e.getPointerId(ai) : -1;
        // 1) botao redondo: alterna no momento em que o dedo encosta (nao fica "segurado" e o dedo nao aciona outros botoes depois)
        if (act == MotionEvent.ACTION_DOWN || act == MotionEvent.ACTION_POINTER_DOWN) {
            if (inToggle(e.getX(ai), e.getY(ai))) { togglePid = e.getPointerId(ai); analog = !analog; Pad.setAnalog(analog);
                ls.pid = rs.pid = -1; ls.dx = ls.dy = rs.dx = rs.dy = ls.kx = ls.ky = rs.kx = rs.ky = 0; dpPid = -1; dpBits = 0; Pad.setTouchSticks(0, 0, 0, 0);
                if (modeListener != null) modeListener.onModeChange(analog); }
        }
        if (cancel || upId == togglePid) togglePid = -1;
        // 2) analogicos (so no modo analogico): cada um segue o seu dedo ate ele levantar
        if (analog) {
            if (cancel || upId == ls.pid) { ls.pid = -1; ls.dx = ls.dy = ls.kx = ls.ky = 0; }
            if (cancel || upId == rs.pid || Pad.isRightStickDisabled()) { rs.pid = -1; rs.dx = rs.dy = rs.kx = rs.ky = 0; }
            if (!cancel) for (int i = 0; i < n; i++) {
                int id = e.getPointerId(i); if (id == upId || id == togglePid || id == ls.pid || id == rs.pid) continue;
                float px = e.getX(i), py = e.getY(i);
                if (ls.pid < 0 && Math.hypot(px - ls.cx, py - ls.cy) <= ls.r * 1.45f) ls.pid = id;
                else if (rs.pid < 0 && !Pad.isRightStickDisabled() && Math.hypot(px - rs.cx, py - rs.cy) <= rs.r * 1.2f) rs.pid = id;     // zona menor: nao invade os simbolos
            }
            if (ls.pid >= 0) { int i = e.findPointerIndex(ls.pid); if (i >= 0) moveStick(ls, e, i); }
            if (rs.pid >= 0) { int i = e.findPointerIndex(rs.pid); if (i >= 0) moveStick(rs, e, i); }
            Pad.setTouchSticks(ls.dx, ls.dy, rs.dx, rs.dy);
        }
        // 3) cruz (so no modo D-pad): UMA regiao com 8 direcoes por setores. O dedo que encosta nela a segura ate levantar (pode deslizar de uma direcao
        //    para outra sem soltar, e o centro nao e um buraco); muito longe da cruz o dedo e solto e pode apertar outros botoes.
        if (!analog) {
            if (cancel || upId == dpPid) dpPid = -1;
            if (!cancel && dpPid < 0) for (int i = 0; i < n; i++) {
                int id = e.getPointerId(i); if (id == upId || id == togglePid) continue;
                if (Math.hypot(e.getX(i) - dcx, e.getY(i) - dcy) <= dL * 1.45f) { dpPid = id; break; }
            }
            dpBits = 0;
            if (dpPid >= 0) { int i = e.findPointerIndex(dpPid);
                if (i < 0) dpPid = -1;
                else { float dx = (e.getX(i) - dcx) / dL, dy = (e.getY(i) - dcy) / dL;
                    if (dx * dx + dy * dy > 2.6f * 2.6f) dpPid = -1;
                    else dpBits = PadMath.dpad8(dx, dy, dpBits_prev, 0.22f, 0.15f); } }
        } else { dpPid = -1; dpBits = 0; }
        dpBits_prev = dpBits;
        // 4) botoes de rosto e ombros: raio de toque maior que o desenho (mais facil acertar) e ainda maior enquanto ja estao apertados (o dedo
        //    pode escorregar um pouco sem soltar). Um dedo entre dois simbolos vizinhos aperta os dois (combinacoes como X+O com um dedo so).
        for (int k = 0; k < b.length; k++) was[k] = b[k].down;
        for (Btn x : b) x.down = false;
        for (int k = 0; k < 4; k++) b[k].down = (dpBits & b[k].bit) != 0;
        for (int i = 0; i < n; i++) {
            int id = e.getPointerId(i); if (id == upId || cancel || id == togglePid || id == ls.pid || id == rs.pid || id == dpPid) continue;
            float px = e.getX(i), py = e.getY(i);
            for (int k = 4; k < b.length; k++) { Btn x = b[k];
                float dx = px - x.cx, dy = py - x.cy;
                if (x.shape == RECT) { if (Math.abs(dx) <= x.a * (was[k] ? 1.4f : 1.2f) && Math.abs(dy) <= x.b * (was[k] ? 1.9f : 1.5f)) x.down = true; }
                else { float rr = x.a * (was[k] ? 1.8f : 1.55f); if (dx * dx + dy * dy <= rr * rr) x.down = true; }
            }
        }
        int m = 0; for (Btn x : b) if (x.down) m |= x.bit; Pad.setTouch(m); invalidate(); return true;
    }

    // ================================================================== modo de edicao do layout (mover e redimensionar)
    private boolean editMode; private int sel = -1;                           // elemento selecionado (PadLayout.*) ou -1
    private int editPid = -1, pinchPid = -1, tbPid = -1, tbPress = -1; private boolean moved, changed, resetArmed, tbTop = true;
    private float sx, sy, cx0, cy0, pinchD0; private int pinchS0;
    private final RectF[] tb = {new RectF(), new RectF(), new RectF(), new RectF()}; private final RectF panel = new RectF();   // - | + | restaurar | concluido; painel todo
    private final Paint pfill = new Paint(Paint.ANTI_ALIAS_FLAG); private DashPathEffect dash;
    private float dp() { return getResources().getDisplayMetrics().density; }
    /** liga/desliga a edicao: com ela ligada os toques NAO chegam ao jogo; arrastar move o botao, pinca ou - / + muda o tamanho */
    public void setEditMode(boolean on) {
        if (editMode == on) return;
        releaseAll(); editMode = on; sel = -1; editPid = pinchPid = tbPid = tbPress = -1; moved = changed = resetArmed = false; removeCallbacks(repeat); removeCallbacks(disarm);
        if (on) { pickToolbarSide(); layoutToolbar(); }
        invalidate();
    }
    public boolean isEditMode() { return editMode; }
    private boolean[] editVis() { boolean[] v = new boolean[PadLayout.N]; java.util.Arrays.fill(v, true); v[PadLayout.RSTICK] = analog && !Pad.isRightStickDisabled(); return v; }
    private int orient() { return geo.portrait ? PadLayout.PORT : PadLayout.LAND; }

    /** painel de edicao (dica, nome/tamanho, - +, Restaurar, Concluido): em cima ao centro; vai para baixo se estiver cobrindo algum botao */
    private void layoutToolbar() {
        float d = dp(), aw = Math.max(1f, geo.aw), k = Math.min(1f, (aw - 16f * d) / (260f * d)); if (k < .4f) k = .4f;
        float pw = 260f * d * k, ph = 132f * d * k, cx = geo.areaL + aw / 2f, top = tbTop ? geo.areaT + 8f * d : geo.areaB - 8f * d - ph;
        panel.set(cx - pw / 2f, top, cx + pw / 2f, top + ph);
        float bh = 46f * d * k, y1 = top + 24f * d * k, y2 = y1 + bh + 8f * d * k, bw = 56f * d * k;
        tb[0].set(panel.left + 6f * d * k, y1, panel.left + 6f * d * k + bw, y1 + bh); tb[1].set(panel.right - 6f * d * k - bw, y1, panel.right - 6f * d * k, y1 + bh);
        float half = (pw - 18f * d * k) / 2f; tb[2].set(panel.left + 6f * d * k, y2, panel.left + 6f * d * k + half, y2 + 40f * d * k); tb[3].set(panel.right - 6f * d * k - half, y2, panel.right - 6f * d * k, y2 + 40f * d * k);
    }
    /** em cima, a menos que cubra algum botao e embaixo nao cubra (decidido so com os dedos fora da tela, para o painel nao pular durante o arrasto) */
    private void pickToolbarSide() {
        tbTop = true; layoutToolbar(); int hitTop = covers();
        tbTop = false; layoutToolbar(); int hitBot = covers(); tbTop = hitTop == 0 || hitTop <= hitBot; layoutToolbar();
    }
    private int covers() { int n = 0; boolean[] v = editVis(); for (int i = 0; i < PadLayout.N; i++) if (v[i] && geo.ex[i] + geo.ehw[i] > panel.left && geo.ex[i] - geo.ehw[i] < panel.right && geo.ey[i] + geo.ehh[i] > panel.top && geo.ey[i] - geo.ehh[i] < panel.bottom) n++; return n; }
    private int tbHit(float x, float y) { if (!panel.contains(x, y)) return -1; for (int i = 0; i < 4; i++) if (tb[i].contains(x, y)) return i; return 4; }   // 4 = no painel, fora dos botoes (so engole o toque)

    private void drawEdit(Canvas c) {
        boolean[] v = editVis(); float d = dp(); if (dash == null) dash = new DashPathEffect(new float[]{8f * d, 6f * d}, 0);   // criado uma vez (nao a cada quadro)
        for (int i = 0; i < PadLayout.N; i++) { if (!v[i]) continue; boolean s = i == sel;
            rf.set(geo.ex[i] - geo.ehw[i], geo.ey[i] - geo.ehh[i], geo.ex[i] + geo.ehw[i], geo.ey[i] + geo.ehh[i]);
            float p = 4f * d; rf.inset(-p, -p);
            if (s) { pfill.setStyle(Paint.Style.FILL); pfill.setColor(0x2AFFFFFF); c.drawRoundRect(rf, 10f * d, 10f * d, pfill); }
            pfill.setStyle(Paint.Style.STROKE); pfill.setStrokeWidth(s ? 2.5f * d : 1.2f * d); pfill.setColor(s ? 0xFFFFFFFF : 0x80FFFFFF); pfill.setPathEffect(s ? null : dash); c.drawRoundRect(rf, 10f * d, 10f * d, pfill); pfill.setPathEffect(null); }
        float k = Math.min(1f, panel.width() / (260f * d));
        pfill.setStyle(Paint.Style.FILL); pfill.setColor(0xE60E0F13); c.drawRoundRect(panel, 16f * d, 16f * d, pfill);
        pfill.setStyle(Paint.Style.STROKE); pfill.setStrokeWidth(1.5f * d); pfill.setColor(0x80FFFFFF); c.drawRoundRect(panel, 16f * d, 16f * d, pfill);
        text.setAlpha(0xFF); text.setTextSize(11f * d * k); text.setFakeBoldText(false); text.setAlpha(0xB0);
        c.drawText(sel < 0 ? "Toque em um bot\u00e3o para escolher" : "Arraste para mover \u00b7 pin\u00e7a ou use \u2212 +", panel.centerX(), panel.top + 16f * d * k, text);
        text.setFakeBoldText(true);
        for (int i = 0; i < 4; i++) { boolean pr = tbPress == i; pfill.setStyle(Paint.Style.FILL); pfill.setColor(pr ? 0x55FFFFFF : 0x00000000); c.drawRoundRect(tb[i], 12f * d * k, 12f * d * k, pfill);
            pfill.setStyle(Paint.Style.STROKE); pfill.setStrokeWidth(1.6f * d); pfill.setColor(i == 2 && resetArmed ? 0xFFFFC107 : 0xCCFFFFFF); c.drawRoundRect(tb[i], 12f * d * k, 12f * d * k, pfill); }
        text.setAlpha(0xFF); text.setTextSize(24f * d * k); c.drawText("\u2212", tb[0].centerX(), tb[0].centerY() + 8.5f * d * k, text); c.drawText("+", tb[1].centerX(), tb[1].centerY() + 8.5f * d * k, text);
        text.setTextSize(13f * d * k); float mid = (tb[0].right + tb[1].left) / 2f;
        c.drawText(sel < 0 ? "\u2014" : PadLayout.NAMES[sel], mid, tb[0].centerY() - 2f * d * k, text);
        if (sel >= 0) { text.setTextSize(15f * d * k); c.drawText(lay.scale(orient(), sel) + "%", mid, tb[0].centerY() + 16f * d * k, text); }
        text.setTextSize(13f * d * k); c.drawText(resetArmed ? "Confirmar?" : "Restaurar", tb[2].centerX(), tb[2].centerY() + 5f * d * k, text); c.drawText("Conclu\u00eddo", tb[3].centerX(), tb[3].centerY() + 5f * d * k, text);
        text.setFakeBoldText(true); text.setTextSize(u * .36f); text.setAlpha(LINE_ALPHA);
    }

    private final Runnable repeat = new Runnable() { @Override public void run() { if (editMode && (tbPress == 0 || tbPress == 1)) { toolbarAct(tbPress); postDelayed(this, 80); } } };
    private final Runnable disarm = new Runnable() { @Override public void run() { resetArmed = false; invalidate(); } };
    private void notifyLayout() { changed = false; if (layoutListener != null) layoutListener.onLayoutChange(lay.serialize()); }
    private void toolbarAct(int t) {
        if (t == 0 || t == 1) { if (sel < 0) return; int cur = lay.scale(orient(), sel), nv = t == 0 ? cur - PadLayout.SCALE_STEP : cur + PadLayout.SCALE_STEP;
            nv = Math.round(nv / (float) PadLayout.SCALE_STEP) * PadLayout.SCALE_STEP; if (nv == cur) nv += t == 0 ? -PadLayout.SCALE_STEP : PadLayout.SCALE_STEP;
            geo.setScalePct(lay, sel, nv); relayout(); notifyLayout(); }
        else if (t == 2) { if (!resetArmed) { resetArmed = true; removeCallbacks(disarm); postDelayed(disarm, 2500); invalidate(); return; }   // 2 toques: evita perder o layout sem querer
            resetArmed = false; removeCallbacks(disarm); lay.reset(orient()); sel = -1; relayout(); notifyLayout(); }
        else if (t == 3) { if (changed) notifyLayout(); if (layoutListener != null) layoutListener.onEditDone(); }
    }
    private void flipMode() { analog = !analog; Pad.setAnalog(analog); if (modeListener != null) modeListener.onModeChange(analog); }
    private boolean editDown(MotionEvent e, int ai) {
        float x = e.getX(ai), y = e.getY(ai); int t = tbHit(x, y);
        if (t >= 0) { tbPress = t; tbPid = e.getPointerId(ai); if (t < 4) { toolbarAct(t); if (t < 2) { removeCallbacks(repeat); postDelayed(repeat, 450); } } invalidate(); return true; }
        int i = geo.pick(editVis(), x, y, 6f * dp());
        if (i >= 0) { sel = i; editPid = e.getPointerId(ai); sx = x; sy = y; cx0 = geo.ex[i]; cy0 = geo.ey[i]; moved = false; }
        invalidate(); return true;
    }
    private boolean editTouch(MotionEvent e) {
        int act = e.getActionMasked(), ai = e.getActionIndex();
        if (act == MotionEvent.ACTION_DOWN) { editPid = pinchPid = tbPid = -1; tbPress = -1; pickToolbarSide(); return editDown(e, 0); }
        if (act == MotionEvent.ACTION_POINTER_DOWN) {
            if (tbPress >= 0) return true;                                                          // um dedo no painel: o resto e ignorado
            if (editPid < 0) return editDown(e, ai);
            if (pinchPid < 0 && sel >= 0) { pinchPid = e.getPointerId(ai); int i1 = e.findPointerIndex(editPid);
                pinchD0 = (float) Math.hypot(e.getX(ai) - e.getX(i1), e.getY(ai) - e.getY(i1)); pinchS0 = lay.scale(orient(), sel); moved = true; }
            return true; }
        if (act == MotionEvent.ACTION_MOVE) {
            if (pinchPid >= 0) { int i1 = e.findPointerIndex(editPid), i2 = e.findPointerIndex(pinchPid);
                if (i1 >= 0 && i2 >= 0 && pinchD0 > 8f) { float dd = (float) Math.hypot(e.getX(i2) - e.getX(i1), e.getY(i2) - e.getY(i1)); int pct = Math.round(pinchS0 * dd / pinchD0);
                    if (pct != lay.scale(orient(), sel)) { geo.setScalePct(lay, sel, pct); changed = true; relayout(); } } }
            else if (editPid >= 0 && sel >= 0) { int i1 = e.findPointerIndex(editPid);
                if (i1 >= 0) { float dx = e.getX(i1) - sx, dy = e.getY(i1) - sy;
                    if (!moved && Math.hypot(dx, dy) > 8f * dp()) moved = true;
                    if (moved) { geo.setCenter(lay, sel, cx0 + dx, cy0 + dy); changed = true; relayout(); } } }
            return true; }
        if (act == MotionEvent.ACTION_POINTER_UP) { int id = e.getPointerId(ai);
            if (id == tbPid) return true;
            if (id == pinchPid) { pinchPid = -1; int i1 = e.findPointerIndex(editPid); if (i1 >= 0) { sx = e.getX(i1); sy = e.getY(i1); cx0 = geo.ex[sel]; cy0 = geo.ey[sel]; } }
            else if (id == editPid) { if (pinchPid >= 0) { editPid = pinchPid; pinchPid = -1; int i1 = e.findPointerIndex(editPid); if (i1 >= 0) { sx = e.getX(i1); sy = e.getY(i1); cx0 = geo.ex[sel]; cy0 = geo.ey[sel]; } } else editPid = -1; }
            return true; }
        if (act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL) {
            removeCallbacks(repeat); boolean up = act == MotionEvent.ACTION_UP;
            if (up && tbPress < 0 && editPid >= 0 && !moved && sel == PadLayout.TOGGLE) flipMode();      // toque simples no botao redondo troca o modo (arrastar o move)
            if (changed) notifyLayout();
            editPid = pinchPid = tbPid = -1; tbPress = -1; pickToolbarSide(); invalidate(); return true; }
        return true;
    }
}
