package com.personal.ps1emu;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.DecelerateInterpolator;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/**
 * Menu lateral (gaveta que desliza da esquerda, fundo escuro e itens com icone, como nos emuladores de PS1 para Android), bem enxuto:
 * Biblioteca de jogos, Iniciar BIOS (Memory Card / CD Player), Reiniciar jogo (so com jogo aberto), Configuracoes e Sair.
 */
public class MenuDrawer extends FrameLayout {
    public interface Listener { void onLibrary(); void onBios(); void onSaveState(); void onLoadState(); void onRestart(); void onSettings(); void onExit(); void onDismiss(); }
    private static final int PANEL = 0xFF211A18, PRESSED = 0xFF5D4037, TEXT = 0xFFEDE0DC, ICON = 0xFFDCC8C3, LINE = 0xFF6B5A56;
    private final Listener listener; private final View scrim; private final ScrollView panel; private final LinearLayout list; private final Row rowRestart, rowSave, rowLoad; private final View divRestart;
    private boolean open = false; private int il, it, ir, ib;

    public MenuDrawer(Context c, Listener l) {
        super(c); listener = l; setVisibility(GONE); setClickable(true);
        scrim = new View(c); scrim.setBackgroundColor(0xFF000000); scrim.setAlpha(0f); scrim.setOnClickListener(new OnClickListener() { public void onClick(View v) { dismiss(); } });
        addView(scrim, new LayoutParams(-1, -1));
        panel = new ScrollView(c); panel.setFillViewport(false); panel.setVerticalScrollBarEnabled(false);
        GradientDrawable pbg = new GradientDrawable(); pbg.setColor(PANEL); float rad = dp(28); pbg.setCornerRadii(new float[]{0, 0, rad, rad, rad, rad, 0, 0}); panel.setBackground(pbg);
        list = new LinearLayout(c); list.setOrientation(LinearLayout.VERTICAL); panel.addView(list, new ViewGroup.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        addView(panel, new LayoutParams(dp(300), -1, Gravity.START));
        list.addView(new Row(c, Icon.LIBRARY, "Biblioteca de jogos", new Runnable() { public void run() { listener.onLibrary(); } }));
        list.addView(new Row(c, Icon.POWER, "Iniciar BIOS (Memory Card)", new Runnable() { public void run() { listener.onBios(); } }));
        divRestart = divider(c); list.addView(divRestart);
        rowSave = new Row(c, Icon.SAVE, "Salvar estado", new Runnable() { public void run() { listener.onSaveState(); } }); list.addView(rowSave);
        rowLoad = new Row(c, Icon.LOAD, "Carregar estado", new Runnable() { public void run() { listener.onLoadState(); } }); list.addView(rowLoad);
        rowRestart = new Row(c, Icon.RESTART, "Reiniciar jogo", new Runnable() { public void run() { listener.onRestart(); } }); list.addView(rowRestart);
        list.addView(divider(c));
        list.addView(new Row(c, Icon.GEAR, "Configurações", new Runnable() { public void run() { listener.onSettings(); } }));
        list.addView(divider(c));
        list.addView(new Row(c, Icon.EXIT, "Sair", new Runnable() { public void run() { listener.onExit(); } }));
    }
    private int dp(float v) { return (int) (v * getResources().getDisplayMetrics().density + .5f); }
    private View divider(Context c) { View v = new View(c); v.setBackgroundColor(LINE); LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, Math.max(1, dp(1))); p.setMargins(dp(24), dp(8), dp(24), dp(8)); v.setLayoutParams(p); return v; }
    /** margens seguras (entalhe / barras) */
    public void setInsets(int l, int t, int r, int b) { il = l; it = t; ir = r; ib = b; applyLayout(getWidth()); }
    @Override protected void onSizeChanged(int w, int h, int ow, int oh) { super.onSizeChanged(w, h, ow, oh); applyLayout(w); if (!open) panel.setTranslationX(-panel.getLayoutParams().width); }
    /** largura: 84% da tela em retrato (como no modelo), no maximo 340 dp em telas largas */
    private void applyLayout(int w) {
        if (w <= 0) return; int pw = Math.min(dp(340), (int) (w * 0.84f)); FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) panel.getLayoutParams();
        if (lp.width != pw) { lp.width = pw; panel.setLayoutParams(lp); }
        list.setPadding(il + dp(18), it + dp(22), dp(18), ib + dp(22));
    }
    public boolean isOpen() { return open; }
    /** @param hasGame mostra "Reiniciar jogo" (so quando ha jogo ou BIOS rodando) */
    public void show(boolean hasGame) {
        if (open) return; open = true; rowRestart.setVisibility(hasGame ? VISIBLE : GONE); rowSave.setVisibility(hasGame ? VISIBLE : GONE); rowLoad.setVisibility(hasGame ? VISIBLE : GONE); divRestart.setVisibility(hasGame ? VISIBLE : GONE);
        setVisibility(VISIBLE); panel.scrollTo(0, 0); panel.setTranslationX(-panel.getLayoutParams().width); scrim.setAlpha(0f);
        panel.animate().translationX(0f).setDuration(220).setInterpolator(new DecelerateInterpolator()).start(); scrim.animate().alpha(0.6f).setDuration(220).start();
    }
    /** fecha (animado) e avisa o dono para retomar o jogo se ele estava pausado */
    public void dismiss() { close(true); }
    private void close(final boolean notify) {
        if (!open) return; open = false;
        panel.animate().translationX(-panel.getWidth()).setDuration(180).start();
        scrim.animate().alpha(0f).setDuration(180).withEndAction(new Runnable() { public void run() { if (!open) setVisibility(GONE); } }).start();
        if (notify) listener.onDismiss();
    }
    /** um item foi escolhido: fecha sem "retomar" (o item decide o que fazer com o jogo) e executa a acao */
    private void choose(Runnable action) { close(false); action.run(); }
    @Override public boolean onTouchEvent(MotionEvent e) { return true; }   // nada passa para o jogo por baixo

    /** linha do menu: icone + texto; apertada ganha a "pilula" marrom */
    private class Row extends LinearLayout {
        Row(Context c, Icon type, String label, final Runnable action) {
            super(c); setOrientation(HORIZONTAL); setGravity(Gravity.CENTER_VERTICAL); setClickable(true); setMinimumHeight(dp(56)); setPadding(dp(16), 0, dp(16), 0);
            StateListDrawable sl = new StateListDrawable(); GradientDrawable pr = new GradientDrawable(); pr.setColor(PRESSED); pr.setCornerRadius(dp(28));
            GradientDrawable no = new GradientDrawable(); no.setColor(0x00000000); no.setCornerRadius(dp(28));
            sl.addState(new int[]{android.R.attr.state_pressed}, pr); sl.addState(new int[]{android.R.attr.state_focused}, pr); sl.addState(new int[]{}, no); setBackground(sl); setFocusable(true);
            IconView iv = new IconView(c, type); LinearLayout.LayoutParams ip = new LinearLayout.LayoutParams(dp(26), dp(26)); ip.rightMargin = dp(22); addView(iv, ip);
            TextView t = new TextView(c); t.setText(label); t.setTextColor(TEXT); t.setTextSize(17); t.setSingleLine(true); addView(t, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
            setOnClickListener(new OnClickListener() { public void onClick(View v) { choose(action); } });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, dp(56)); lp.topMargin = dp(2); setLayoutParams(lp);
        }
    }

    enum Icon { LIBRARY, POWER, SAVE, LOAD, RESTART, GEAR, EXIT }
    /** icones de traco fino (mesmo estilo do resto do app), desenhados no canvas: sem arquivos de imagem */
    private static class IconView extends View {
        private final Icon type; private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG); private final Path path = new Path(); private final RectF r = new RectF();
        IconView(Context c, Icon t) { super(c); type = t; p.setStyle(Paint.Style.STROKE); p.setColor(ICON); p.setStrokeCap(Paint.Cap.ROUND); p.setStrokeJoin(Paint.Join.ROUND); }
        @Override protected void onDraw(Canvas c) {
            float s = Math.min(getWidth(), getHeight()), cx = getWidth() / 2f, cy = getHeight() / 2f, k = s / 24f; p.setStrokeWidth(Math.max(1.6f, 2f * k)); path.rewind();
            switch (type) {
                case LIBRARY: { float a = 3.5f * k, b = 11f * k; for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { float x = cx - 8.5f * k + i * 9.5f * k, y = cy - 8.5f * k + j * 9.5f * k; r.set(x, y, x + 7.5f * k, y + 7.5f * k); c.drawRoundRect(r, 1.8f * k, 1.8f * k, p); } break; }
                case POWER: { r.set(cx - 7f * k, cy - 6.5f * k, cx + 7f * k, cy + 7.5f * k); c.drawArc(r, -60, 300, false, p); c.drawLine(cx, cy - 10f * k, cx, cy - 1f * k, p); break; }
                case SAVE: { path.moveTo(cx - 8f * k, cy - 8f * k); path.lineTo(cx + 5f * k, cy - 8f * k); path.lineTo(cx + 8f * k, cy - 5f * k); path.lineTo(cx + 8f * k, cy + 8f * k); path.lineTo(cx - 8f * k, cy + 8f * k); path.close(); c.drawPath(path, p);
                    r.set(cx - 4.5f * k, cy - 8f * k, cx + 3f * k, cy - 3.2f * k); c.drawRect(r, p); r.set(cx - 5f * k, cy + 1.5f * k, cx + 5f * k, cy + 8f * k); c.drawRect(r, p); break; }
                case LOAD: { path.moveTo(cx - 8f * k, cy + 2f * k); path.lineTo(cx - 8f * k, cy + 8f * k); path.lineTo(cx + 8f * k, cy + 8f * k); path.lineTo(cx + 8f * k, cy + 2f * k); c.drawPath(path, p);
                    c.drawLine(cx, cy + 4f * k, cx, cy - 9f * k, p); c.drawLine(cx - 4.2f * k, cy - 5f * k, cx, cy - 9f * k, p); c.drawLine(cx + 4.2f * k, cy - 5f * k, cx, cy - 9f * k, p); break; }
                case RESTART: { r.set(cx - 8f * k, cy - 8f * k, cx + 8f * k, cy + 8f * k); c.drawArc(r, -50, 290, false, p);
                    path.moveTo(cx + 5.2f * k, cy - 9.5f * k); path.lineTo(cx + 5.2f * k, cy - 4.2f * k); path.lineTo(cx + 10.2f * k, cy - 4.8f * k); c.drawPath(path, p); break; }
                case GEAR: { float ro = 10f * k, ri = 7.6f * k; for (int i = 0; i < 8; i++) { double a = Math.toRadians(i * 45.0); double[] da = {-14, -8, 8, 14}; double[] rr = {ri, ro, ro, ri};
                        for (int q = 0; q < 4; q++) { double t = a + Math.toRadians(da[q]); float x = cx + (float) (Math.cos(t) * rr[q]), y = cy + (float) (Math.sin(t) * rr[q]); if (i == 0 && q == 0) path.moveTo(x, y); else path.lineTo(x, y); } }
                    path.close(); c.drawPath(path, p); c.drawCircle(cx, cy, 3.2f * k, p); break; }
                case EXIT: { path.moveTo(cx + 1f * k, cy - 9f * k); path.lineTo(cx - 8f * k, cy - 9f * k); path.lineTo(cx - 8f * k, cy + 9f * k); path.lineTo(cx + 1f * k, cy + 9f * k); c.drawPath(path, p);
                    c.drawLine(cx - 2f * k, cy, cx + 9f * k, cy, p); c.drawLine(cx + 5.5f * k, cy - 3.5f * k, cx + 9f * k, cy, p); c.drawLine(cx + 5.5f * k, cy + 3.5f * k, cx + 9f * k, cy, p); break; }
            }
        }
    }
}
