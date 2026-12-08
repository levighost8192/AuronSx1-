package com.personal.ps1emu;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Outline;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewOutlineProvider;
import android.widget.AdapterView;
import android.widget.BaseAdapter;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.GridView;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.List;

/**
 * Tela inicial (sobre o jogo): passos de configuracao (BIOS e pasta dos jogos) e a biblioteca em grade de capas.
 * Visual escuro com linhas brancas finas, no mesmo estilo dos controles na tela.
 */
public class LibraryView extends FrameLayout {
    public interface Host { void pickBios(); void pickFolder(); void play(GameLibrary.Game g); void rescan(); void openSettings(); void openMenu(); void gameSettings(GameLibrary.Game g); }

    private final Host host; private final GameLibrary lib;
    private final LinearLayout bar; private final TextView title; private final Button[] btns; private final View gear, burger; private Boolean barNarrow = null; private int il, it, ir, ib;   // margens seguras (entalhe / barra de gestos)
    private final LinearLayout setup, libPage; private final TextView setupStep, setupMsg, count, empty; private final Button setupBtn;
    private final GridView grid; private final Adapter adapter = new Adapter();
    private final List<GameLibrary.Game> games = new ArrayList<>(); private final android.util.LruCache<String, Bitmap> placeholders = new android.util.LruCache<>(48);   // capas geradas: so as visiveis ficam na memoria

    public LibraryView(Context c, GameLibrary library, Host h) {
        super(c); host = h; lib = library; setBackgroundColor(0xFF0E0F13); setClickable(true);

        // ---------- passos de configuracao
        setup = new LinearLayout(c); setup.setOrientation(LinearLayout.VERTICAL); setup.setGravity(Gravity.CENTER); setup.setPadding(dp(32), dp(16), dp(32), dp(16)); setup.setBaselineAligned(false);
        TextView t = text("AuronSx1", 28, true); setup.addView(t);
        setupStep = text("", 18, true); setupStep.setPadding(0, dp(18), 0, dp(6)); setup.addView(setupStep);
        setupMsg = text("", 14, false); setupMsg.setAlpha(0.75f); setupMsg.setPadding(0, 0, 0, dp(20)); setup.addView(setupMsg);
        setupBtn = button("Selecionar"); setup.addView(setupBtn, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        addView(setup, new LayoutParams(-1, -1));

        // ---------- biblioteca
        libPage = new LinearLayout(c); libPage.setOrientation(LinearLayout.VERTICAL); libPage.setBaselineAligned(false);
        bar = new LinearLayout(c); bar.setPadding(dp(20), dp(10), dp(20), dp(6)); bar.setBaselineAligned(false);
        title = text("Meus jogos", 22, true);
        count = text("", 13, false); count.setAlpha(0.65f);
        Button bRescan = button("Atualizar"), bFolder = button("Pasta"), bBios = button("BIOS"); btns = new Button[]{bRescan, bFolder, bBios};
        bRescan.setOnClickListener(new OnClickListener() { public void onClick(View v) { host.rescan(); } });
        bFolder.setOnClickListener(new OnClickListener() { public void onClick(View v) { host.pickFolder(); } });
        bBios.setOnClickListener(new OnClickListener() { public void onClick(View v) { host.pickBios(); } });
        burger = new MenuButton(c); burger.setOnClickListener(new OnClickListener() { public void onClick(View v) { host.openMenu(); } });
        gear = new GearButton(c); gear.setOnClickListener(new OnClickListener() { public void onClick(View v) { host.openSettings(); } });
        layoutBar(false);
        libPage.addView(bar, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        FrameLayout body = new FrameLayout(c);
        grid = new GridView(c); grid.setAdapter(adapter); grid.setHorizontalSpacing(dp(14)); grid.setVerticalSpacing(dp(10)); grid.setPadding(dp(20), dp(8), dp(20), dp(20)); grid.setClipToPadding(false);
        grid.setStretchMode(GridView.STRETCH_COLUMN_WIDTH); grid.setNumColumns(5); grid.setSelector(stroke(0xCCFFFFFF, 2, 10, 0x00000000)); grid.setDrawSelectorOnTop(true);
        grid.setOnItemClickListener(new AdapterView.OnItemClickListener() { public void onItemClick(AdapterView<?> p, View v, int pos, long id) { if (pos >= 0 && pos < games.size()) host.play(games.get(pos)); } });
        // segurar um jogo abre as configuracoes so dele
        grid.setOnItemLongClickListener(new AdapterView.OnItemLongClickListener() { public boolean onItemLongClick(AdapterView<?> p, View v, int pos, long id) { if (pos >= 0 && pos < games.size()) { v.performHapticFeedback(android.view.HapticFeedbackConstants.LONG_PRESS); host.gameSettings(games.get(pos)); return true; } return false; } });
        body.addView(grid, new LayoutParams(-1, -1));
        empty = text("", 16, false); empty.setGravity(Gravity.CENTER); empty.setAlpha(0.8f); empty.setPadding(dp(40), dp(40), dp(40), dp(40)); body.addView(empty, new LayoutParams(-1, -1));
        libPage.addView(body, new LinearLayout.LayoutParams(-1, 0, 1f));
        addView(libPage, new LayoutParams(-1, -1));
        lib.setListener(new GameLibrary.Listener() { public void onChanged() { adapter.notifyDataSetChanged(); } });
        showSetupBios("");
    }

    // ------------------------------------------------------------------ estados
    public void showSetupBios(String msg) {
        setupStep.setText("Passo 1 de 2: selecione a BIOS do PS1");
        setupMsg.setText((msg == null || msg.isEmpty() ? "" : msg + "\n\n") + "Arquivo de 512 KB (ex.: SCPH1001.BIN). Ele fica salvo e so e pedido uma vez.");
        setupBtn.setText("Selecionar BIOS"); setupBtn.setOnClickListener(new OnClickListener() { public void onClick(View v) { host.pickBios(); } }); show(true);
    }
    public void showSetupFolder(String msg) {
        setupStep.setText("Passo 2 de 2: selecione a pasta dos jogos");
        setupMsg.setText((msg == null || msg.isEmpty() ? "" : msg + "\n\n") + "Todos os jogos da pasta (.chd, .cue/.bin, .iso) aparecem na biblioteca, com as capas.");
        setupBtn.setText("Selecionar pasta"); setupBtn.setOnClickListener(new OnClickListener() { public void onClick(View v) { host.pickFolder(); } }); show(true);
    }
    public void showLoading() { games.clear(); adapter.notifyDataSetChanged(); count.setText(""); empty.setText("Procurando jogos..."); empty.setVisibility(VISIBLE); show(false); }
    public void setGames(List<GameLibrary.Game> list) {
        games.clear(); games.addAll(list); adapter.notifyDataSetChanged(); grid.setSelection(0);
        count.setText(list.size() + (list.size() == 1 ? " jogo" : " jogos"));
        empty.setText("Nenhum jogo encontrado nesta pasta.\nToque em \"Pasta\" para escolher outra."); empty.setVisibility(list.isEmpty() ? VISIBLE : GONE); show(false);
        grid.requestFocus();
    }
    private void show(boolean setupPage) { setup.setVisibility(setupPage ? VISIBLE : GONE); libPage.setVisibility(setupPage ? GONE : VISIBLE); }

    /** margens seguras em px: recorte da camera/entalhe e barra de gestos */
    public void setInsets(int l, int t, int r, int bt) {
        il = l; it = t; ir = r; ib = bt;
        libPage.setPadding(l, t, r, bt); setup.setPadding(dp(32) + l, dp(16) + t, dp(32) + r, dp(16) + bt);
        if (getWidth() > 0) updateColumns(getWidth());
    }
    /**
     * A estrutura da barra (retrato x paisagem) e o numero de colunas dependem da largura, mas NAO podem ser alterados em onSizeChanged/onLayout:
     * ali a hierarquia ja foi medida, e as views novas (LinearLayout horizontal sem measure) quebravam com
     * NullPointerException em LinearLayout.layoutHorizontal (mMaxAscent nulo). Por isso e feito aqui, ANTES de medir os filhos.
     */
    @Override protected void onMeasure(int widthSpec, int heightSpec) {
        if (MeasureSpec.getMode(widthSpec) != MeasureSpec.UNSPECIFIED) {
            int w = MeasureSpec.getSize(widthSpec);
            if (w > 0) { layoutBar(w < dp(560)); updateColumns(w); }
        }
        super.onMeasure(widthSpec, heightSpec);
    }
    /** Colunas conforme a largura: ~3 em celular em pe, ~5 em celular deitado, mais em tablet. */
    private void updateColumns(int totalWidth) {
        int w = totalWidth - il - ir; if (w <= 0) return;
        int target = totalWidth < dp(560) ? dp(104) : dp(150);
        int cols = Math.max(2, (w - dp(40)) / target);
        if (grid.getNumColumns() != cols) grid.setNumColumns(cols);
    }
    /** Barra superior: em tela larga fica numa linha (titulo, contagem, botoes); em tela estreita (retrato) vira duas linhas. */
    private void layoutBar(boolean narrow) {
        if (barNarrow != null && barNarrow == narrow) return; barNarrow = narrow;
        detach(burger); detach(title); detach(count); detach(gear); for (Button b : btns) detach(b); bar.removeAllViews();
        if (!narrow) {
            bar.setOrientation(LinearLayout.HORIZONTAL); bar.setGravity(Gravity.CENTER_VERTICAL);
            count.setGravity(Gravity.CENTER); count.setPadding(dp(12), 0, 0, 0);
            LinearLayout.LayoutParams bl = new LinearLayout.LayoutParams(dp(38), dp(38)); bl.rightMargin = dp(12); bar.addView(burger, bl);
            bar.addView(title); bar.addView(count, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
            for (Button b : btns) { LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(38)); lp.leftMargin = dp(8); bar.addView(b, lp); }
            LinearLayout.LayoutParams gl = new LinearLayout.LayoutParams(dp(38), dp(38)); gl.leftMargin = dp(8); bar.addView(gear, gl);
        } else {
            bar.setOrientation(LinearLayout.VERTICAL); bar.setGravity(Gravity.NO_GRAVITY);
            LinearLayout r1 = new LinearLayout(getContext()); r1.setOrientation(LinearLayout.HORIZONTAL); r1.setGravity(Gravity.CENTER_VERTICAL); r1.setBaselineAligned(false);
            count.setGravity(Gravity.END | Gravity.CENTER_VERTICAL); count.setPadding(dp(12), 0, 0, 0);
            LinearLayout.LayoutParams bl = new LinearLayout.LayoutParams(dp(40), dp(40)); bl.rightMargin = dp(12); r1.addView(burger, bl);
            r1.addView(title); r1.addView(count, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
            LinearLayout.LayoutParams gl = new LinearLayout.LayoutParams(dp(40), dp(40)); gl.leftMargin = dp(10); r1.addView(gear, gl);
            bar.addView(r1, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
            LinearLayout r2 = new LinearLayout(getContext()); r2.setOrientation(LinearLayout.HORIZONTAL); r2.setBaselineAligned(false);
            for (int i = 0; i < btns.length; i++) { LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, dp(40), 1f); if (i > 0) lp.leftMargin = dp(8); r2.addView(btns[i], lp); }
            LinearLayout.LayoutParams lp2 = new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT); lp2.topMargin = dp(10); bar.addView(r2, lp2);
        }
    }
    private static void detach(View v) { if (v.getParent() instanceof ViewGroup) ((ViewGroup) v.getParent()).removeView(v); }

    // ------------------------------------------------------------------ grade de capas
    private class Adapter extends BaseAdapter {
        public int getCount() { return games.size(); }
        public Object getItem(int i) { return games.get(i); }
        public long getItemId(int i) { return i; }
        public View getView(int pos, View cv, ViewGroup parent) {
            Cell c = cv instanceof Cell ? (Cell) cv : new Cell(getContext());
            GameLibrary.Game g = games.get(pos); c.tv.setText(g.title);
            Bitmap b = lib.cached(g);
            if (b == null) { b = placeholders.get(g.id); if (b == null) { b = GameLibrary.placeholder(g.title); placeholders.put(g.id, b); } lib.request(g); }
            c.img.setImageBitmap(b); return c;
        }
    }
    private class Cell extends LinearLayout {
        final SquareImageView img; final TextView tv;
        Cell(Context c) {
            super(c); setOrientation(VERTICAL); setBaselineAligned(false); setPadding(dp(4), dp(4), dp(4), dp(4));
            img = new SquareImageView(c); img.setScaleType(ImageView.ScaleType.CENTER_CROP); img.setBackgroundColor(0xFF1A1C22);
            img.setOutlineProvider(new ViewOutlineProvider() { public void getOutline(View v, Outline o) { o.setRoundRect(0, 0, v.getWidth(), v.getHeight(), dp(8)); } }); img.setClipToOutline(true);
            addView(img, new LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
            tv = text("", 12, false); tv.setGravity(Gravity.CENTER); tv.setMaxLines(2); tv.setEllipsize(android.text.TextUtils.TruncateAt.END); tv.setPadding(0, dp(6), 0, 0);
            addView(tv, new LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        }
    }

    /** botao redondo com uma engrenagem desenhada com linhas finas (mesmo estilo dos outros botoes) */
    private static class GearButton extends View {
        private final android.graphics.Paint line = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG); private final android.graphics.Path gear = new android.graphics.Path();
        GearButton(Context c) { super(c); line.setStyle(android.graphics.Paint.Style.STROKE); line.setColor(0xFFFFFFFF); line.setStrokeJoin(android.graphics.Paint.Join.ROUND); setClickable(true); setFocusable(true); }
        @Override protected void onDraw(android.graphics.Canvas c) {
            float w = getWidth(), h = getHeight(), s = Math.min(w, h), cx = w / 2f, cy = h / 2f; line.setStrokeWidth(Math.max(2f, s * 0.05f)); line.setAlpha(0xB0);
            c.drawCircle(cx, cy, s / 2f - line.getStrokeWidth(), line);                       // contorno redondo do botao
            float ro = s * 0.27f, ri = s * 0.20f; gear.rewind();                              // 8 dentes
            for (int i = 0; i < 8; i++) { double a = Math.toRadians(i * 45.0);
                double[] da = {-14, -8, 8, 14}; double[] rr = {ri, ro, ro, ri};
                for (int k = 0; k < 4; k++) { double t = a + Math.toRadians(da[k]); float x = cx + (float) (Math.cos(t) * rr[k]), y = cy + (float) (Math.sin(t) * rr[k]); if (i == 0 && k == 0) gear.moveTo(x, y); else gear.lineTo(x, y); } }
            gear.close(); c.drawPath(gear, line); c.drawCircle(cx, cy, s * 0.085f, line);     // furo central
        }
    }
    private static class SquareImageView extends ImageView {
        SquareImageView(Context c) { super(c); }
        @Override protected void onMeasure(int w, int h) { super.onMeasure(w, w); int s = getMeasuredWidth(); setMeasuredDimension(s, s); }
    }

    // ------------------------------------------------------------------ utilidades de estilo
    private int dp(float v) { return (int) (v * getResources().getDisplayMetrics().density + .5f); }
    private TextView text(String s, float sp, boolean bold) { TextView t = new TextView(getContext()); t.setText(s); t.setTextColor(0xFFFFFFFF); t.setTextSize(sp); t.setFakeBoldText(bold); t.setGravity(Gravity.CENTER); return t; }
    private GradientDrawable stroke(int color, int widthDp, int radiusDp, int fill) { GradientDrawable g = new GradientDrawable(); g.setColor(fill); g.setStroke(dp(widthDp), color); g.setCornerRadius(dp(radiusDp)); return g; }
    private Button button(String t) {
        Button b = new Button(getContext()); b.setText(t); b.setAllCaps(false); b.setTextColor(0xFFFFFFFF); b.setTextSize(14); b.setMinHeight(0); b.setMinimumHeight(0); b.setMinWidth(0); b.setMinimumWidth(0);
        b.setBackground(stroke(0xB0FFFFFF, 2, 22, 0x00000000)); b.setPadding(dp(18), dp(8), dp(18), dp(8)); return b;
    }
}
