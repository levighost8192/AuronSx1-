package com.personal.ps1emu;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.os.Build;
import android.util.TypedValue;
import android.view.View;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * Estatisticas na tela durante o jogo, no estilo do OSD do PCSX2: fonte Roboto, texto branco com sombra preta, sem caixa de fundo,
 * alinhado a direita no canto superior direito. Nao captura toques (passam para os controles). Atualiza a cada 0,5 s.
 * A medicao no nucleo (Native.setStats) so fica ligada enquanto alguma linha esta visivel.
 */
public class StatsOverlay extends View {
    public static final int FPS = 1, CPU = 2, GPU = 4, RES = 8, ALL = 15;
    private static Typeface roboto; private static boolean robotoTried;

    private int mask, il, it, ir, ib; private boolean active;
    private final double[] st = new double[9]; private final Paint text = new Paint(Paint.ANTI_ALIAS_FLAG), shadow = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final List<String> lines = new ArrayList<String>();
    private final Runnable tick = new Runnable() { @Override public void run() { update(); if (isOn()) postDelayed(this, 500); } };

    public StatsOverlay(Context c) {
        super(c); setClickable(false); setFocusable(false); setVisibility(GONE);
        Typeface tf = loadRoboto(c); float px = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 13f, getResources().getDisplayMetrics());
        for (Paint p : new Paint[]{text, shadow}) { p.setTypeface(tf); p.setTextSize(px); p.setTextAlign(Paint.Align.RIGHT); p.setSubpixelText(true);
            if (Build.VERSION.SDK_INT >= 26) { try { p.setFontVariationSettings("'wght' 500"); } catch (Throwable ignored) {} } }   // Roboto variavel: peso "Medium", como o texto do OSD do PCSX2
        text.setColor(0xFFFFFFFF); shadow.setColor(0xCC000000);
    }

    /** Roboto embutida no app (assets/fonts); se nao der para carregar, usa a fonte medium do sistema (que na maioria dos aparelhos tambem e Roboto) */
    private static Typeface loadRoboto(Context c) {
        if (!robotoTried) { robotoTried = true; try { roboto = Typeface.createFromAsset(c.getAssets(), "fonts/Roboto.ttf"); } catch (Throwable ignored) { roboto = null; } }
        return roboto != null ? roboto : Typeface.create("sans-serif-medium", Typeface.NORMAL);
    }

    /** quais linhas mostrar (soma de FPS, CPU, GPU, RES) */
    public void setMask(int m) { mask = m & ALL; refresh(); }
    /** true enquanto um jogo esta rodando na tela */
    public void setActive(boolean a) { active = a; refresh(); }
    /** margens seguras em px (entalhe / barra de gestos) */
    public void setInsets(int l, int t, int r, int b) { il = l; it = t; ir = r; ib = b; invalidate(); }

    private boolean isOn() { return active && mask != 0; }
    private void refresh() {
        boolean on = isOn(); removeCallbacks(tick);
        try { Native.setStats(on); } catch (Throwable ignored) {}
        setVisibility(on ? VISIBLE : GONE);
        if (on) { lines.clear(); post(tick); }
    }
    @Override protected void onDetachedFromWindow() { removeCallbacks(tick); super.onDetachedFromWindow(); }

    private void update() {
        try { Native.stats(st); } catch (Throwable t) { return; }
        lines.clear(); Locale us = Locale.US;
        if ((mask & FPS) != 0) lines.add(String.format(us, "%.1f FPS", st[0]));
        if ((mask & CPU) != 0) lines.add(String.format(us, "CPU: %.1f%%", st[1]));
        if ((mask & GPU) != 0) lines.add(String.format(us, "GPU: %.1f%%", st[2]));
        if ((mask & RES) != 0) {
            int gw = (int) st[3], gh = (int) st[4], fw = (int) st[5], fh = (int) st[6]; double sc = st[7] / 2.0;
            if (sc <= 1.0 || fw <= 0) lines.add(String.format(us, "%d×%d (nativa)", gw, gh));
            else lines.add(String.format(us, "%d×%d → %d×%d (%s×)", gw, gh, fw, fh, sc == Math.rint(sc) ? String.valueOf((int) sc) : String.format(us, "%.1f", sc)));
        }
        invalidate();
    }

    @Override protected void onDraw(Canvas c) {
        if (lines.isEmpty()) return;
        float d = getResources().getDisplayMetrics().density, lh = text.getFontSpacing() * 1.02f, x = getWidth() - ir - 10f * d, y = it + 8f * d - text.ascent(), so = Math.max(1f, 1.2f * d);
        for (String s : lines) { c.drawText(s, x + so, y + so, shadow); c.drawText(s, x, y, text); y += lh; }
    }
}
