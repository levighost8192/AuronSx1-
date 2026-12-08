package com.personal.ps1emu;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Outline;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewOutlineProvider;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.text.DateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;

/**
 * Tela dos 10 slots de estado salvo do jogo atual: grade de cartoes com miniatura, "Slot N" e data/hora. Duas abas, Salvar e Carregar.
 * Tocar num slot salva (pedindo confirmacao se ja tem estado) ou carrega, conforme a aba; o "x" no canto da miniatura apaga o slot.
 * A tela so mostra e avisa; quem salva/carrega de verdade e o dono (MainActivity), que depois chama {@link #refresh()}.
 */
public class SaveStateView extends FrameLayout {
    public static final int SAVE = 0, LOAD = 1;
    public interface Listener { void onSave(int slot, boolean occupied); void onLoad(int slot); void onDelete(int slot); void onClose(); }

    private static final int BG = 0xFF0E0F13, CARD = 0xFF1B1D24, CARD_EMPTY = 0xFF15171C, DIM = 0xFF9AA0AA, LINE = 0x33FFFFFF, ACCENT = 0xFFFFFFFF;
    private final Listener listener; private final LinearLayout content, grid; private final ScrollView scroll; private final TextView title, subtitle, tabSave, tabLoad;
    private int mode = LOAD, il, it, ir, ib, gen = 0; private File dir; private String gameName = "";
    private final List<Bitmap> bitmaps = new ArrayList<Bitmap>(); private SaveStates.Info[] infos; private Bitmap[] thumbs; private int lastSlot = -1;

    public SaveStateView(Context c, Listener l) {
        super(c); listener = l; setBackgroundColor(BG); setClickable(true);
        content = new LinearLayout(c); content.setOrientation(LinearLayout.VERTICAL); addView(content, new LayoutParams(-1, -1));
        // topo: voltar + titulo + abas
        LinearLayout top = new LinearLayout(c); top.setOrientation(LinearLayout.HORIZONTAL); top.setGravity(Gravity.CENTER_VERTICAL);
        View back = new SettingsView.BackButton(c); back.setOnClickListener(new OnClickListener() { public void onClick(View v) { listener.onClose(); } });
        top.addView(back, new LinearLayout.LayoutParams(dp(40), dp(40)));
        LinearLayout tt = new LinearLayout(c); tt.setOrientation(LinearLayout.VERTICAL);
        title = text("Estados salvos", 20, true); subtitle = text("", 12, false); subtitle.setTextColor(DIM); subtitle.setSingleLine(true); subtitle.setEllipsize(android.text.TextUtils.TruncateAt.END);
        tt.addView(title); tt.addView(subtitle);
        LinearLayout.LayoutParams tp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f); tp.leftMargin = dp(8); top.addView(tt, tp);
        LinearLayout tabs = new LinearLayout(c); tabs.setOrientation(LinearLayout.HORIZONTAL); GradientDrawable tbg = new GradientDrawable(); tbg.setColor(CARD); tbg.setCornerRadius(dp(20)); tabs.setBackground(tbg); tabs.setPadding(dp(3), dp(3), dp(3), dp(3));
        tabSave = tab("Salvar", SAVE); tabLoad = tab("Carregar", LOAD); tabs.addView(tabSave); tabs.addView(tabLoad); top.addView(tabs);
        content.addView(top, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        View line = new View(c); line.setBackgroundColor(LINE); LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, Math.max(1, dp(1))); lp.topMargin = dp(10); content.addView(line, lp);
        scroll = new ScrollView(c); scroll.setVerticalScrollBarEnabled(false); scroll.setFillViewport(false);
        grid = new LinearLayout(c); grid.setOrientation(LinearLayout.VERTICAL); scroll.addView(grid, new ViewGroup.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        content.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1f));
        applyPadding();
    }
    private int dp(float v) { return (int) (v * getResources().getDisplayMetrics().density + .5f); }
    private TextView text(String s, float sp, boolean bold) { TextView t = new TextView(getContext()); t.setText(s); t.setTextColor(0xFFFFFFFF); t.setTextSize(sp); t.setFakeBoldText(bold); return t; }
    private TextView tab(String s, final int m) {
        TextView t = text(s, 14, true); t.setGravity(Gravity.CENTER); t.setPadding(dp(16), dp(7), dp(16), dp(7)); t.setClickable(true);
        t.setOnClickListener(new OnClickListener() { public void onClick(View v) { setMode(m); } }); return t; }
    private void paintTabs() {
        TextView[] ts = {tabSave, tabLoad};
        for (int i = 0; i < 2; i++) { boolean on = (i == SAVE) == (mode == SAVE); TextView t = ts[i]; GradientDrawable g = new GradientDrawable(); g.setCornerRadius(dp(17)); g.setColor(on ? ACCENT : 0x00000000); t.setBackground(g); t.setTextColor(on ? 0xFF0E0F13 : 0xFFFFFFFF); }
    }
    public void setInsets(int l, int t, int r, int b) { il = l; it = t; ir = r; ib = b; applyPadding(); }
    private void applyPadding() { content.setPadding(il + dp(12), it + dp(10), ir + dp(12), ib + dp(8)); }
    @Override protected void onSizeChanged(int w, int h, int ow, int oh) { super.onSizeChanged(w, h, ow, oh); if (infos != null && w != ow) buildGrid(); }

    /** abre a tela para um jogo: mode = SAVE ou LOAD */
    public void show(int mode, File dir, String gameName) {
        this.dir = dir; this.gameName = gameName == null ? "" : gameName; setMode(mode); scroll.scrollTo(0, 0); refresh(); }
    public void setMode(int m) {
        mode = m; title.setText(m == SAVE ? "Salvar estado" : "Carregar estado");
        subtitle.setText(gameName + (dir != null ? "  ·  " + dir.getName() : "")); paintTabs(); if (infos != null) buildGrid(); }

    /** le os 10 slots (em outra thread) e redesenha */
    public void refresh() {
        if (dir == null) return; final int g = ++gen; final File d = dir;
        new Thread(new Runnable() { public void run() {
            final SaveStates.Info[] in = new SaveStates.Info[SaveStates.SLOTS]; final Bitmap[] th = new Bitmap[SaveStates.SLOTS]; int last = -1; long lt = -1;
            for (int i = 0; i < SaveStates.SLOTS; i++) { in[i] = SaveStates.info(d, i + 1); if (in[i].exists && in[i].valid) { th[i] = SaveStates.thumb(in[i].file); if (in[i].timeMs > lt) { lt = in[i].timeMs; last = i; } } }
            final int lastF = last;
            post(new Runnable() { public void run() {
                if (g != gen) { for (Bitmap b : th) if (b != null) b.recycle(); return; }
                for (Bitmap b : bitmaps) b.recycle(); bitmaps.clear(); for (Bitmap b : th) if (b != null) bitmaps.add(b);
                infos = in; thumbs = th; lastSlot = lastF; buildGrid(); } });
        } }, "slots").start();
    }
    /** libera as miniaturas (ao fechar a tela) */
    public void release() { gen++; grid.removeAllViews(); for (Bitmap b : bitmaps) b.recycle(); bitmaps.clear(); infos = null; thumbs = null; }

    private void buildGrid() {
        grid.removeAllViews(); if (infos == null) return;
        int w = getWidth() - il - ir - dp(24); if (w <= 0) w = getResources().getDisplayMetrics().widthPixels; int cols = Math.max(2, Math.min(5, w / dp(190)));
        for (int i = 0; i < SaveStates.SLOTS; i += cols) {
            LinearLayout row = new LinearLayout(getContext()); row.setOrientation(LinearLayout.HORIZONTAL);
            for (int j = 0; j < cols; j++) {
                int s = i + j; LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f); lp.setMargins(dp(6), dp(6), dp(6), dp(6));
                if (s < SaveStates.SLOTS) row.addView(new Card(getContext(), s), lp); else { View sp = new View(getContext()); row.addView(sp, lp); }
            }
            grid.addView(row, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        }
        View pad = new View(getContext()); grid.addView(pad, new LinearLayout.LayoutParams(-1, dp(16)));
    }

    /** miniatura com proporcao 4:3 fixa */
    private static class Ratio extends FrameLayout {
        Ratio(Context c) { super(c); }
        @Override protected void onMeasure(int wSpec, int hSpec) { int w = MeasureSpec.getSize(wSpec); super.onMeasure(MeasureSpec.makeMeasureSpec(w, MeasureSpec.EXACTLY), MeasureSpec.makeMeasureSpec(w * 3 / 4, MeasureSpec.EXACTLY)); }
    }
    /** "x" do canto (apagar) */
    private static class Cross extends View {
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG); private final Path path = new Path();
        Cross(Context c) { super(c); p.setStyle(Paint.Style.STROKE); p.setColor(0xFFFFFFFF); p.setStrokeCap(Paint.Cap.ROUND); setClickable(true); }
        @Override protected void onDraw(Canvas c) {
            float s = Math.min(getWidth(), getHeight()), k = s / 24f; p.setStrokeWidth(Math.max(1.6f, 2f * k)); float cx = getWidth() / 2f, cy = getHeight() / 2f;
            // lixeira simples
            c.drawLine(cx - 6 * k, cy - 5 * k, cx + 6 * k, cy - 5 * k, p); c.drawLine(cx - 2.5f * k, cy - 8 * k, cx + 2.5f * k, cy - 8 * k, p);
            path.rewind(); path.moveTo(cx - 5 * k, cy - 5 * k); path.lineTo(cx - 4 * k, cy + 8 * k); path.lineTo(cx + 4 * k, cy + 8 * k); path.lineTo(cx + 5 * k, cy - 5 * k); c.drawPath(path, p);
            c.drawLine(cx - 1.5f * k, cy - 2 * k, cx - 1.5f * k, cy + 5 * k, p); c.drawLine(cx + 1.5f * k, cy - 2 * k, cx + 1.5f * k, cy + 5 * k, p);
        }
    }

    private class Card extends LinearLayout {
        Card(Context c, final int s) {
            super(c); setOrientation(VERTICAL); setClickable(true); setFocusable(true);
            final SaveStates.Info in = infos[s]; final boolean has = in.exists;
            GradientDrawable bg = new GradientDrawable(); bg.setCornerRadius(dp(14)); bg.setColor(has ? CARD : CARD_EMPTY);
            if (s == lastSlot) bg.setStroke(Math.max(2, dp(2)), ACCENT); else bg.setStroke(Math.max(1, dp(1)), LINE);
            setBackground(bg); setClipToOutline(true);
            setOutlineProvider(new ViewOutlineProvider() { @Override public void getOutline(View v, Outline o) { o.setRoundRect(0, 0, v.getWidth(), v.getHeight(), dp(14)); } });
            FrameLayout th = new Ratio(c); th.setBackgroundColor(0xFF000000);
            if (thumbs[s] != null) { ImageView iv = new ImageView(c); iv.setScaleType(ImageView.ScaleType.FIT_XY); iv.setImageBitmap(thumbs[s]); th.addView(iv, new FrameLayout.LayoutParams(-1, -1)); }
            else { TextView e = text(has ? "Estado ilegível" : "Vazio", 14, false); e.setTextColor(DIM); e.setGravity(Gravity.CENTER); th.addView(e, new FrameLayout.LayoutParams(-1, -1)); }
            TextView num = text(String.valueOf(s + 1), 12, true); num.setGravity(Gravity.CENTER); num.setPadding(dp(8), dp(2), dp(8), dp(2));
            GradientDrawable nb = new GradientDrawable(); nb.setColor(0xB0000000); nb.setCornerRadius(dp(10)); num.setBackground(nb);
            FrameLayout.LayoutParams np = new FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.START); np.setMargins(dp(6), dp(6), 0, 0); th.addView(num, np);
            if (has) {
                View del = new Cross(c); GradientDrawable db = new GradientDrawable(); db.setShape(GradientDrawable.OVAL); db.setColor(0xB0000000); del.setBackground(db); del.setPadding(dp(5), dp(5), dp(5), dp(5));
                del.setOnClickListener(new OnClickListener() { public void onClick(View v) { listener.onDelete(s + 1); } });
                FrameLayout.LayoutParams dlp = new FrameLayout.LayoutParams(dp(30), dp(30), Gravity.TOP | Gravity.END); dlp.setMargins(0, dp(6), dp(6), 0); th.addView(del, dlp);
            }
            addView(th, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
            LinearLayout info = new LinearLayout(c); info.setOrientation(VERTICAL); info.setPadding(dp(10), dp(8), dp(10), dp(10));
            TextView n = text("Slot " + (s + 1), 15, true); n.setSingleLine(true);
            TextView d = text(has ? (in.valid ? DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT).format(new Date(in.timeMs)) : "Arquivo inválido") : "Slot vazio", 12, false);
            d.setTextColor(DIM); d.setSingleLine(true); d.setEllipsize(android.text.TextUtils.TruncateAt.END);
            info.addView(n); info.addView(d); addView(info, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
            setOnClickListener(new OnClickListener() { public void onClick(View v) {
                if (mode == SAVE) listener.onSave(s + 1, has);
                else if (has && in.valid) listener.onLoad(s + 1);
                else android.widget.Toast.makeText(getContext(), has ? "Estado inválido neste slot" : "Slot " + (s + 1) + " está vazio", android.widget.Toast.LENGTH_SHORT).show(); } });
            if (mode == LOAD && !(has && in.valid)) setAlpha(0.6f);
        }
    }
}
