package com.personal.ps1emu;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/**
 * Tela de configuracoes (abre pela engrenagem da biblioteca). Mesmo visual escuro com linhas brancas finas do resto do app.
 * Cada configuracao e uma linha "titulo + descricao + chave"; para adicionar outra, basta chamar addToggle(...).
 */
public class SettingsView extends FrameLayout {
    public interface Listener { void onFastBoot(boolean on); void onResolution(int index); void onThreads(int index); void onAspect(int index); void onWidescreen(boolean on); void onOsd(int mask); void onNoRightStick(boolean disabled); void onAnalogReal(boolean on); void onDeadzone(int index); void onAutoHide(boolean on); void onSpeed(int percent); void onResetGame(); void onEditLayout(); void onResetLayout(); void onClose(); }
    /** 2*escala de cada opcao de resolucao interna (Native.setResolution): 240p, 480p, 720p, 1080p, 1440p, 4K */
    public static final int[] RES_S2 = {2, 4, 6, 9, 12, 18};
    /** threads de renderizacao de cada opcao (Native.setRenderThreads): automatico, desligado, 2, 3, 4 */
    public static final int[] THR_VAL = {-1, 0, 2, 3, 4};
    /** zona morta radial dos analogicos do gamepad fisico (fracao do curso): pequena, media, grande */
    public static final float[] DZ_VAL = {0.08f, 0.12f, 0.20f};

    private final Listener listener; private final LinearLayout content; private final ScrollView scroll; private final LinearLayout page;
    private final java.util.Map<String, TextView> marks = new java.util.HashMap<String, TextView>(); private LinearLayout gameBox; private TextView gameInfo, barTitle; private View[] globalOnly = new View[0];
    private final Toggle fastBoot, autoHide, analogReal; private final java.util.List<Choice> dzChoices = new java.util.ArrayList<Choice>(); private int il, it, ir, ib; private int osdMask; private final Toggle[] osdT = new Toggle[4];
    private final LinearLayout gfx, ctl, sys; private TextView tabSys, speedValue, speedHint; private Slider speedSlider; private final java.util.List<TextView> speedChips = new java.util.ArrayList<TextView>(); private int speed = 100;
    private static final int[] SPEED_PRESETS = {25, 50, 75, 100, 150, 200, 300}; private Toggle wide; private final Toggle noRs; private TextView tabGeneral, tabGfx, tabCtl; private final java.util.List<Choice> resChoices = new java.util.ArrayList<Choice>(); private final java.util.List<Choice> thrChoices = new java.util.ArrayList<Choice>(); private final java.util.List<Choice> aspChoices = new java.util.ArrayList<Choice>();

    public SettingsView(Context c, Listener l) {
        super(c); listener = l; setBackgroundColor(0xFF0E0F13); setClickable(true);
        page = new LinearLayout(c); page.setOrientation(LinearLayout.VERTICAL);

        // ---------- barra superior: voltar + titulo
        LinearLayout bar = new LinearLayout(c); bar.setBaselineAligned(false); bar.setOrientation(LinearLayout.HORIZONTAL); bar.setGravity(Gravity.CENTER_VERTICAL); bar.setPadding(dp(14), dp(10), dp(20), dp(6));
        View back = new BackButton(c); back.setOnClickListener(new OnClickListener() { public void onClick(View v) { listener.onClose(); } });
        bar.addView(back, new LinearLayout.LayoutParams(dp(42), dp(42)));
        TextView title = text("Configura\u00e7\u00f5es", 22, true); barTitle = title; title.setGravity(Gravity.CENTER_VERTICAL); title.setPadding(dp(12), 0, 0, 0);
        bar.addView(title, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        page.addView(bar, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));

        // ---------- faixa "configuracoes deste jogo" (so no modo por jogo): explica e oferece voltar as globais
        gameBox = new LinearLayout(c); gameBox.setOrientation(LinearLayout.VERTICAL); gameBox.setPadding(dp(18), 0, dp(18), dp(8)); gameBox.setVisibility(GONE);
        gameInfo = text("", 13, false); gameInfo.setGravity(Gravity.START); gameInfo.setAlpha(0.8f); gameBox.addView(gameInfo);
        TextView resetBtn = text("Usar as configura\u00e7\u00f5es globais neste jogo", 14, true); resetBtn.setGravity(Gravity.CENTER); resetBtn.setPadding(dp(16), dp(9), dp(16), dp(9)); resetBtn.setBackground(stroke(0xB0FFFFFF, 2, 18, 0x00000000)); resetBtn.setClickable(true);
        resetBtn.setOnClickListener(new OnClickListener() { public void onClick(View v) { listener.onResetGame(); } });
        LinearLayout.LayoutParams rbp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT); rbp.topMargin = dp(8); gameBox.addView(resetBtn, rbp);
        page.addView(gameBox, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));

        // ---------- abas: Geral | Gr\u00e1ficos
        LinearLayout tabs = new LinearLayout(c); tabs.setBaselineAligned(false); tabs.setOrientation(LinearLayout.HORIZONTAL); tabs.setPadding(dp(14), 0, dp(14), dp(6));
        tabGeneral = text("Geral", 15, true); tabGfx = text("Gr\u00e1ficos", 15, true); tabCtl = text("Controles", 15, true); tabSys = text("Sistema", 15, true);
        for (TextView tv : new TextView[]{tabGeneral, tabGfx, tabCtl, tabSys}) { tv.setGravity(Gravity.CENTER); tv.setSingleLine(true); tv.setPadding(dp(4), dp(8), dp(4), dp(8)); LinearLayout.LayoutParams tl = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f); tl.rightMargin = dp(6); tabs.addView(tv, tl); }   // 4 abas dividem a largura (cabem em telas estreitas)
        tabGeneral.setOnClickListener(new OnClickListener() { public void onClick(View v) { showTab(0); } });
        tabGfx.setOnClickListener(new OnClickListener() { public void onClick(View v) { showTab(1); } });
        tabCtl.setOnClickListener(new OnClickListener() { public void onClick(View v) { showTab(2); } });
        tabSys.setOnClickListener(new OnClickListener() { public void onClick(View v) { showTab(3); } });
        page.addView(tabs, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));

        // ---------- lista
        content = new LinearLayout(c); content.setOrientation(LinearLayout.VERTICAL);
        scroll = new ScrollView(c); scroll.setFillViewport(false); scroll.addView(content, new ViewGroup.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        page.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1f));
        addView(page, new LayoutParams(-1, -1));
        gfx = new LinearLayout(c); gfx.setOrientation(LinearLayout.VERTICAL); ctl = new LinearLayout(c); ctl.setOrientation(LinearLayout.VERTICAL); sys = new LinearLayout(c); sys.setOrientation(LinearLayout.VERTICAL);

        buildSystem();
        fastBoot = addToggle(sys, GameSettings.FASTBOOT, "Boot r\u00e1pido",
            "Pula o logo e a vinheta de abertura da BIOS e entra direto no jogo. A BIOS continua sendo necess\u00e1ria. Vale ao iniciar ou reiniciar um jogo.",
            new Toggle.OnChange() { public void onChange(boolean on) { listener.onFastBoot(on); } });

        // ---------- estatisticas na tela (OSD no estilo do PCSX2)
        reg(GameSettings.OSD, addSection(content, "Estat\u00edsticas na tela",
            "Mostra n\u00fameros no canto superior direito durante o jogo, com a fonte Roboto e texto branco com sombra, no estilo do PCSX2. A medi\u00e7\u00e3o s\u00f3 roda enquanto alguma op\u00e7\u00e3o estiver ligada."));
        String[][] osd = {
            {"Mostrar FPS", "Quadros por segundo da emula\u00e7\u00e3o. O ideal \u00e9 ficar perto de 60."},
            {"Mostrar uso da CPU", "Parte do tempo gasta fora do desenho: processador do PS1, geometria (GTE), som e entrada/sa\u00edda. 100% = no limite do aparelho."},
            {"Mostrar uso da GPU", "Tempo da emula\u00e7\u00e3o gasto desenhando a imagem, montando o quadro ou esperando o desenho terminar. Sobe bastante com resolu\u00e7\u00e3o alta. Com threads de renderiza\u00e7\u00e3o, a parte feita em paralelo nos outros n\u00facleos n\u00e3o entra na conta."},
            {"Mostrar resolu\u00e7\u00e3o", "Resolu\u00e7\u00e3o do jogo e a resolu\u00e7\u00e3o interna desenhada (ex.: 320\u00d7240 \u00b7 960\u00d7720)."} };
        for (int i = 0; i < osd.length; i++) {
            final int bit = 1 << i;
            osdT[i] = addToggle(content, null, osd[i][0], osd[i][1], new Toggle.OnChange() { public void onChange(boolean on) { osdMask = on ? (osdMask | bit) : (osdMask & ~bit); listener.onOsd(osdMask); } });
        }

        buildGraphics();

        // ---------- aba Controles
        int ctlStart = ctl.getChildCount();
        addSection(ctl, "Posi\u00e7\u00e3o e tamanho dos bot\u00f5es",
            "Mova cada bot\u00e3o da tela para onde ficar mais confort\u00e1vel e aumente ou diminua o tamanho (40% a 250%). Na tela de edi\u00e7\u00e3o: arraste um bot\u00e3o para mov\u00ea-lo; use a pin\u00e7a (dois dedos) ou os bot\u00f5es \u2212 e + para o tamanho. Paisagem e retrato t\u00eam layouts separados. Vale para todos os jogos.");
        addAction(ctl, "Editar posi\u00e7\u00e3o e tamanho dos bot\u00f5es", false, new OnClickListener() { public void onClick(View v) { listener.onEditLayout(); } });
        addAction(ctl, "Restaurar posi\u00e7\u00e3o e tamanho padr\u00e3o", true, new OnClickListener() { public void onClick(View v) { listener.onResetLayout(); } });
        int ctlLayoutEnd = ctl.getChildCount();
        addSection(ctl, "Controle f\u00edsico (Bluetooth/USB)",
            "Quando um controle \u00e9 conectado, os bot\u00f5es da tela somem; ao tocar na tela eles voltam, e somem de novo assim que voc\u00ea aperta um bot\u00e3o do controle.");
        autoHide = addToggle(ctl, null, "Ocultar bot\u00f5es com controle conectado",
            "Esconde os bot\u00f5es da tela enquanto houver um gamepad conectado. Desligue para manter os bot\u00f5es sempre vis\u00edveis. O controle f\u00edsico funciona nos dois casos.",
            new Toggle.OnChange() { public void onChange(boolean on) { listener.onAutoHide(on); } });
        globalOnly = new View[ctlLayoutEnd - ctlStart + 3];   // layout dos botoes e controle fisico: ajustes do aparelho, nao do jogo
        for (int k = 0; k < globalOnly.length; k++) globalOnly[k] = ctl.getChildAt(ctlStart + k);
        addSection(ctl, "Anal\u00f3gicos",
            "O bot\u00e3o redondo entre Select e Start na tela do jogo alterna entre D-pad e anal\u00f3gicos (DualShock). Estas op\u00e7\u00f5es valem para o modo anal\u00f3gico.");
        noRs = addToggle(ctl, GameSettings.NO_RSTICK, "Desativar segundo anal\u00f3gico",
            "Remove o anal\u00f3gico direito: some da tela e o anal\u00f3gico direito do gamepad f\u00edsico tamb\u00e9m \u00e9 ignorado. \u00datil para jogos que s\u00f3 usam o anal\u00f3gico esquerdo e para liberar espa\u00e7o na tela.",
            new Toggle.OnChange() { public void onChange(boolean on) { listener.onNoRightStick(on); } });
        analogReal = addToggle(ctl, GameSettings.ANALOG_REAL, "Anal\u00f3gico real em jogos antigos (Dual Analog)",
            "O app emula um DualShock que come\u00e7a em modo digital, como o de verdade; jogos com suporte a analógico ligam o modo sozinhos. Jogos antigos que só olham o ID do controle (sem configurar nada) não veem o analógico. Ligue esta op\u00e7\u00e3o para o bot\u00e3o redondo da tela mudar o ID do controle de verdade nesses jogos. Em jogos só digitais, deixe desligada: o analógico vira a cruz e o jogo nunca fica sem reconhecer o controle.",
            new Toggle.OnChange() { public void onChange(boolean on) { listener.onAnalogReal(on); } });
        reg(GameSettings.DEADZONE, addSection(ctl, "Zona morta do controle f\u00edsico",
            "Quanto do curso do analógico do gamepad é ignorado perto do centro. Aumente se o personagem anda sozinho (analógico gasto); diminua para mais sensibilidade."));
        String[][] dz = { {"Pequena \u00b7 8%", "Mais sensível. Para analógicos novos e bem centrados."}, {"M\u00e9dia \u00b7 12%", "Recomendada."}, {"Grande \u00b7 20%", "Para analógicos com folga ou que andam sozinhos."} };
        for (int i = 0; i < dz.length; i++) {
            final int idx = i; Choice ch = new Choice(c, dz[i][0], dz[i][1]);
            ch.setOnClickListener(new OnClickListener() { public void onClick(View v) { setDeadzone(idx); listener.onDeadzone(idx); } });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT); lp.topMargin = dp(8); ctl.addView(ch, lp); dzChoices.add(ch);
        }
        showTab(0);
    }

    // ------------------------------------------------------------------ abas
    private void showTab(int t) {
        scroll.removeAllViews(); scroll.addView(t == 0 ? content : t == 1 ? gfx : t == 2 ? ctl : sys, new ViewGroup.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT)); scroll.scrollTo(0, 0);
        styleTab(tabGeneral, t == 0); styleTab(tabGfx, t == 1); styleTab(tabCtl, t == 2); styleTab(tabSys, t == 3);
    }
    private void styleTab(TextView tv, boolean on) { tv.setBackground(stroke(on ? 0xCCFFFFFF : 0x33FFFFFF, on ? 2 : 1, 18, on ? 0x22FFFFFF : 0x00000000)); tv.setAlpha(on ? 1f : 0.65f); }

    // ------------------------------------------------------------------ aba Sistema: velocidade da emulacao
    private void buildSystem() {
        Context c = getContext();
        reg(GameSettings.SPEED, addSection(sys, "Velocidade da emula\u00e7\u00e3o",
            "Limitador de quadros: 100% \u00e9 a velocidade original do PS1 (60 quadros por segundo). Abaixo disso o jogo roda em c\u00e2mera lenta; acima, em avan\u00e7o r\u00e1pido, de 1% at\u00e9 300%. A velocidade \u00e9 real: o jogo inteiro (movimento, m\u00fasica, v\u00eddeos) anda nesse ritmo, e o som acompanha esticado no tempo, sem mudar o tom (abaixo de ~20% o som \u00e9 silenciado). Vale na hora."));
        speedValue = text("100%", 34, true); speedValue.setGravity(Gravity.CENTER); speedValue.setPadding(0, dp(14), 0, 0); sys.addView(speedValue);
        speedHint = text("", 13, false); speedHint.setGravity(Gravity.CENTER); speedHint.setAlpha(0.75f); speedHint.setPadding(0, 0, 0, dp(8)); sys.addView(speedHint);
        LinearLayout row = new LinearLayout(c); row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER_VERTICAL); row.setBaselineAligned(false);
        TextView minus = new StepButton(c, "\u2212", -1), plus = new StepButton(c, "+", +1);
        speedSlider = new Slider(c, GameSettings.SPEED_MIN, GameSettings.SPEED_MAX, new Slider.OnValue() { public void onValue(int v) { userSpeed(v); } });
        row.addView(minus, new LinearLayout.LayoutParams(dp(44), dp(44)));
        LinearLayout.LayoutParams sl = new LinearLayout.LayoutParams(0, dp(44), 1f); sl.leftMargin = dp(8); sl.rightMargin = dp(8); row.addView(speedSlider, sl);
        row.addView(plus, new LinearLayout.LayoutParams(dp(44), dp(44)));
        sys.addView(row, new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT));
        LinearLayout chips = new LinearLayout(c); chips.setOrientation(LinearLayout.HORIZONTAL); chips.setBaselineAligned(false);
        for (int i = 0; i < SPEED_PRESETS.length; i++) {
            final int pv = SPEED_PRESETS[i]; TextView ch = text(pv + "%", 14, true); ch.setGravity(Gravity.CENTER); ch.setSingleLine(true); ch.setPadding(dp(2), dp(9), dp(2), dp(9)); ch.setClickable(true);
            ch.setOnClickListener(new OnClickListener() { public void onClick(View v) { userSpeed(pv); } });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f); if (i > 0) lp.leftMargin = dp(5); chips.addView(ch, lp); speedChips.add(ch); }
        LinearLayout.LayoutParams cp = new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT); cp.topMargin = dp(10); sys.addView(chips, cp);
        TextView note = text("Se o aparelho n\u00e3o aguentar a velocidade escolhida, o jogo roda o mais r\u00e1pido que conseguir. Velocidades altas pedem um processador forte; combine com uma resolu\u00e7\u00e3o menor (aba Gr\u00e1ficos) se ficar pesado.", 12.5f, false);
        note.setAlpha(0.65f); note.setGravity(Gravity.START); note.setPadding(dp(4), dp(12), dp(4), dp(8)); sys.addView(note);
        setSpeed(100);
    }
    /** o usuario mexeu na velocidade: atualiza a tela e avisa */
    private void userSpeed(int v) { v = Math.max(GameSettings.SPEED_MIN, Math.min(GameSettings.SPEED_MAX, v)); if (v == speed) return; setSpeed(v); listener.onSpeed(v); }
    /** mostra a velocidade (1..300 %) sem avisar o listener */
    public void setSpeed(int v) {
        speed = Math.max(GameSettings.SPEED_MIN, Math.min(GameSettings.SPEED_MAX, v)); speedValue.setText(speed + "%"); speedSlider.setValue(speed);
        int fps = (int) Math.round(60.0 * speed / 100.0); String f = "\u2248 " + fps + " quadros/s";
        speedHint.setText(speed == 100 ? "Velocidade original \u00b7 " + f : speed < 100 ? "C\u00e2mera lenta \u00b7 " + f : "Avan\u00e7o r\u00e1pido \u00b7 " + f);
        for (int i = 0; i < speedChips.size(); i++) { boolean on = SPEED_PRESETS[i] == speed; TextView t = speedChips.get(i); t.setBackground(stroke(on ? 0xCCFFFFFF : 0x40FFFFFF, on ? 2 : 1, 14, on ? 0x22FFFFFF : 0x00000000)); t.setAlpha(on ? 1f : 0.75f); }
    }

    /** botao redondo "-" / "+" que repete enquanto esta apertado (de 1 em 1, acelerando) */
    private class StepButton extends TextView {
        private final int step; private int reps; private final Runnable rep = new Runnable() { public void run() { reps++; userSpeed(speed + step * (reps > 25 ? 5 : 1)); postDelayed(this, reps > 25 ? 40 : 70); } };
        StepButton(Context c, String label, int step) {
            super(c); this.step = step; setText(label); setTextColor(0xFFFFFFFF); setTextSize(24); setGravity(Gravity.CENTER); setClickable(true); setBackground(stroke(0xB0FFFFFF, 2, 22, 0x00000000));
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN: reps = 0; userSpeed(speed + step); postDelayed(rep, 400); getParent().requestDisallowInterceptTouchEvent(true); setAlpha(0.6f); return true;
                case MotionEvent.ACTION_UP: case MotionEvent.ACTION_CANCEL: removeCallbacks(rep); setAlpha(1f); return true;
            }
            return true;
        }
    }

    /** controle deslizante desenhado com linhas finas (mesmo estilo das chaves); com um imã suave perto de 100% */
    static class Slider extends View {
        interface OnValue { void onValue(int v); }
        private final int min, max; private int value; private final OnValue cb; private final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG), fill = new Paint(Paint.ANTI_ALIAS_FLAG);
        Slider(Context c, int min, int max, OnValue cb) { super(c); this.min = min; this.max = max; this.cb = cb; value = min; line.setStyle(Paint.Style.STROKE); line.setStrokeCap(Paint.Cap.ROUND); fill.setStyle(Paint.Style.FILL); setClickable(true); }
        void setValue(int v) { value = Math.max(min, Math.min(max, v)); invalidate(); }
        private float x0() { return getHeight() / 2f; }
        private float x1() { return getWidth() - getHeight() / 2f; }
        @Override public boolean onTouchEvent(MotionEvent e) {
            int a = e.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN) getParent().requestDisallowInterceptTouchEvent(true);
            if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_MOVE) {
                float f = (e.getX() - x0()) / Math.max(1f, x1() - x0()); f = Math.max(0f, Math.min(1f, f));
                int v = min + Math.round(f * (max - min)); if (v >= 97 && v <= 103) v = 100;   // im\u00e3 em 100%
                value = v; invalidate(); if (cb != null) cb.onValue(v); return true;
            }
            return a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL || super.onTouchEvent(e);
        }
        @Override protected void onDraw(Canvas c) {
            float h = getHeight(), cy = h / 2f, a = x0(), b = x1(), sw = Math.max(2f, h * 0.06f); line.setStrokeWidth(sw);
            line.setColor(0x66FFFFFF); c.drawLine(a, cy, b, cy, line);                                     // trilho
            float p = (value - min) / (float) (max - min), x = a + p * (b - a);
            float m = a + (100 - min) / (float) (max - min) * (b - a); line.setColor(0x99FFFFFF); c.drawLine(m, cy - h * 0.22f, m, cy + h * 0.22f, line);   // marca dos 100%
            line.setColor(0xFFFFFFFF); line.setStrokeWidth(sw * 1.6f); c.drawLine(a, cy, x, cy, line);     // parte preenchida
            fill.setColor(0xFF0E0F13); c.drawCircle(x, cy, h * 0.30f, fill); line.setStrokeWidth(sw * 1.3f); c.drawCircle(x, cy, h * 0.30f, line);   // marcador
        }
    }

    // ------------------------------------------------------------------ aba Gr\u00e1ficos
    private void buildGraphics() {
        String[][] res = {
            {"240p \u00b7 Nativa", "Resolu\u00e7\u00e3o original do PS1 (320\u00d7240). A mais leve."},
            {"480p \u00b7 2\u00d7", "Bordas e linhas bem mais n\u00edtidas. Boa para a maioria dos aparelhos."},
            {"720p \u00b7 3\u00d7", "Imagem n\u00edtida em HD. Pede um processador mais forte."},
            {"1080p \u00b7 4,5\u00d7", "Full HD. Pesado."},
            {"1440p \u00b7 6\u00d7", "2K. Muito pesado."},
            {"4K \u00b7 9\u00d7", "2160p. Extremo: s\u00f3 em aparelhos de topo."} };
        TextView head = text("Resolu\u00e7\u00e3o interna", 17, true); head.setPadding(dp(4), dp(14), 0, dp(4)); gfx.addView(head); reg(GameSettings.RESOLUTION, head);
        TextView info = text("O jogo \u00e9 desenhado de verdade na resolu\u00e7\u00e3o escolhida (n\u00e3o \u00e9 s\u00f3 esticar a imagem): bordas, linhas e sprites ficam n\u00edtidos. As texturas continuam as originais do PS1 e os v\u00eddeos (FMV) saem no tamanho original. O custo no processador cresce com o quadrado da escala: se o jogo ficar lento, escolha uma menor. Vale na hora.", 13, false);
        info.setAlpha(0.7f); info.setGravity(Gravity.START); info.setPadding(dp(4), 0, dp(4), dp(6)); gfx.addView(info);
        for (int i = 0; i < res.length; i++) {
            final int idx = i; Choice ch = new Choice(getContext(), res[i][0], res[i][1]); resChoices.add(ch);
            ch.setOnClickListener(new OnClickListener() { public void onClick(View v) { setResolution(idx); listener.onResolution(idx); } });
            LinearLayout.LayoutParams rl = new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT); rl.topMargin = dp(8); gfx.addView(ch, rl);
        }
        setResolution(0);
        String[][] thr = {
            {"Autom\u00e1tico (recomendado)", "Usa os n\u00facleos livres do aparelho (at\u00e9 4 threads). Faz diferen\u00e7a acima de 240p."},
            {"Desligado", "Tudo na thread do emulador. Use se notar travamentos ou falhas de imagem."},
            {"2 threads", "Divide o desenho em alta resolu\u00e7\u00e3o entre 2 n\u00facleos."},
            {"3 threads", "Divide o desenho entre 3 n\u00facleos."},
            {"4 threads", "Divide o desenho entre 4 n\u00facleos. Melhor em aparelhos com 8 n\u00facleos."} };
        TextView thead = text("Threads de renderiza\u00e7\u00e3o", 17, true); thead.setPadding(dp(4), dp(22), 0, dp(4)); gfx.addView(thead); reg(GameSettings.THREADS, thead);
        TextView tinfo = text("Em resolu\u00e7\u00f5es acima de 240p o desenho \u00e9 dividido em faixas da tela e feito em paralelo. O resultado na tela \u00e9 o mesmo com qualquer op\u00e7\u00e3o; muda s\u00f3 a velocidade.", 13, false);
        tinfo.setAlpha(0.7f); tinfo.setGravity(Gravity.START); tinfo.setPadding(dp(4), 0, dp(4), dp(6)); gfx.addView(tinfo);
        for (int i = 0; i < thr.length; i++) {
            final int idx = i; Choice ch = new Choice(getContext(), thr[i][0], thr[i][1]); thrChoices.add(ch);
            ch.setOnClickListener(new OnClickListener() { public void onClick(View v) { setThreads(idx); listener.onThreads(idx); } });
            LinearLayout.LayoutParams rl = new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT); rl.topMargin = dp(8); gfx.addView(ch, rl);
        }
        setThreads(0);
        String[][] asp = {
            {"4:3 (original)", "A propor\u00e7\u00e3o da TV do PS1. Sem deforma\u00e7\u00e3o; sobram faixas pretas nas laterais em telas largas."},
            {"16:9 (widescreen)", "Estica a imagem na horizontal para a propor\u00e7\u00e3o de TV wide. Tudo fica mais largo. Para ganhar campo de vis\u00e3o extra nos jogos 3D, ligue \u201cRenderiza\u00e7\u00e3o widescreen\u201d logo abaixo."},
            {"Preencher a tela", "Ocupa a tela inteira, esticando a imagem. Sem faixas pretas, mas deforma conforme a propor\u00e7\u00e3o do aparelho."} };
        TextView ahead = text("Propor\u00e7\u00e3o da tela", 17, true); ahead.setPadding(dp(4), dp(22), 0, dp(4)); gfx.addView(ahead); reg(GameSettings.ASPECT, ahead);
        TextView ainfo = text("Muda s\u00f3 como a imagem \u00e9 mostrada; n\u00e3o afeta o desempenho. Vale na hora.", 13, false);
        ainfo.setAlpha(0.7f); ainfo.setGravity(Gravity.START); ainfo.setPadding(dp(4), 0, dp(4), dp(6)); gfx.addView(ainfo);
        for (int i = 0; i < asp.length; i++) {
            final int idx = i; Choice ch = new Choice(getContext(), asp[i][0], asp[i][1]); aspChoices.add(ch);
            ch.setOnClickListener(new OnClickListener() { public void onClick(View v) { setAspect(idx); listener.onAspect(idx); } });
            LinearLayout.LayoutParams rl = new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT); rl.topMargin = dp(8); gfx.addView(ch, rl);
        }
        setAspect(0);
        // Renderizacao widescreen (como no DuckStation): campo de visao maior nos jogos 3D
        wide = addToggle(gfx, GameSettings.WIDESCREEN, "Renderiza\u00e7\u00e3o widescreen",
            "Aumenta o campo de vis\u00e3o de 4:3 para a propor\u00e7\u00e3o de tela escolhida em jogos 3D. S\u00f3 tem efeito com \u201c16:9\u201d ou \u201cPreencher a tela\u201d. Menus 2D e v\u00eddeos continuam em 4:3. Alguns jogos cortam objetos nas bordas pela vista 4:3, ent\u00e3o eles podem aparecer tarde nas laterais; o HUD de alguns jogos pode ficar esticado.",
            new Toggle.OnChange() { public void onChange(boolean on) { listener.onWidescreen(on); } });
    }
    /** liga/desliga a renderizacao widescreen */
    public void setWidescreen(boolean on) { wide.setChecked(on); }
    /** marca a proporcao (0 = 4:3, 1 = 16:9, 2 = preencher) */
    public void setAspect(int idx) { for (int i = 0; i < aspChoices.size(); i++) aspChoices.get(i).setChecked(i == idx); }
    /** marca a opcao de threads (0 = automatico, 1 = desligado, 2..4 = 2..4 threads) */
    public void setThreads(int idx) { for (int i = 0; i < thrChoices.size(); i++) thrChoices.get(i).setChecked(i == idx); }
    /** marca a opcao de resolucao (0 = 240p ... 5 = 4K) */
    public void setResolution(int idx) { for (int i = 0; i < resChoices.size(); i++) resChoices.get(i).setChecked(i == idx); }

    /** linha de escolha unica: bolinha + titulo + descricao */
    private class Choice extends LinearLayout {
        private final Radio radio;
        Choice(Context c, String name, String desc) {
            super(c); setOrientation(HORIZONTAL); setBaselineAligned(false); setGravity(Gravity.CENTER_VERTICAL); setPadding(dp(14), dp(12), dp(14), dp(12)); setClickable(true);
            radio = new Radio(c); LinearLayout.LayoutParams rp = new LinearLayout.LayoutParams(dp(24), dp(24)); rp.rightMargin = dp(14); addView(radio, rp);
            LinearLayout col = new LinearLayout(c); col.setOrientation(VERTICAL);
            TextView t = text(name, 16, true); t.setGravity(Gravity.START); col.addView(t);
            TextView d = text(desc, 12.5f, false); d.setGravity(Gravity.START); d.setAlpha(0.7f); d.setPadding(0, dp(3), 0, 0); col.addView(d);
            addView(col, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)); setChecked(false);
        }
        void setChecked(boolean on) { radio.setChecked(on); setBackground(stroke(on ? 0xCCFFFFFF : 0x40FFFFFF, on ? 2 : 1, 12, on ? 0x14FFFFFF : 0x00000000)); }
    }
    static class Radio extends View {
        private boolean on; private final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG), fill = new Paint(Paint.ANTI_ALIAS_FLAG);
        Radio(Context c) { super(c); line.setStyle(Paint.Style.STROKE); line.setColor(0xDDFFFFFF); fill.setStyle(Paint.Style.FILL); fill.setColor(0xFFFFFFFF); }
        void setChecked(boolean v) { on = v; invalidate(); }
        @Override protected void onDraw(Canvas c) { float w = getWidth(), h = getHeight(), r = Math.min(w, h) / 2f; line.setStrokeWidth(Math.max(2f, r * 0.14f)); c.drawCircle(w / 2f, h / 2f, r - line.getStrokeWidth(), line); if (on) c.drawCircle(w / 2f, h / 2f, r * 0.5f, fill); }
    }

    public void setFastBoot(boolean on) { fastBoot.setChecked(on); }
    /** marca a chave "ocultar botoes com controle conectado" */
    public void setAutoHide(boolean on) { autoHide.setChecked(on); }
    /** marca a chave "desativar segundo analogico" */
    public void setNoRightStick(boolean on) { noRs.setChecked(on); }
    /** marca a chave "analogico real em jogos antigos" */
    public void setAnalogReal(boolean on) { analogReal.setChecked(on); }
    /** marca a zona morta (0 = pequena, 1 = media, 2 = grande) */
    public void setDeadzone(int idx) { for (int i = 0; i < dzChoices.size(); i++) dzChoices.get(i).setChecked(i == idx); }
    /** marca as chaves das estatisticas na tela (soma de StatsOverlay.FPS/CPU/GPU/RES) */
    public void setOsd(int mask) { osdMask = mask; for (int i = 0; i < osdT.length; i++) osdT[i].setChecked((mask & (1 << i)) != 0); }

    /** titulo de secao + texto de apoio na aba Geral */
    private TextView addSection(LinearLayout dest, String title, String info) {
        TextView h = text(title, 17, true); h.setGravity(Gravity.START); h.setPadding(dp(4), dp(22), 0, dp(4)); dest.addView(h);
        TextView t = text(info, 13, false); t.setAlpha(0.7f); t.setGravity(Gravity.START); t.setPadding(dp(4), 0, dp(4), dp(2)); dest.addView(t);
        return h;
    }
    // ------------------------------------------------------------------ modo "configuracoes de um jogo"
    /** registra o titulo de um ajuste para poder marcar quando ele e personalizado no jogo */
    private void reg(String key, TextView t) { t.setTag(t.getText().toString()); marks.put(key, t); }
    /** gameTitle != null: mostra as configuracoes DESTE jogo (faixa explicativa, sem o ajuste do aparelho); null: configuracoes globais */
    public void setScope(String gameTitle) {
        boolean g = gameTitle != null; barTitle.setText(g ? "Configura\u00e7\u00f5es do jogo" : "Configura\u00e7\u00f5es"); gameBox.setVisibility(g ? VISIBLE : GONE);
        if (g) gameInfo.setText(gameTitle + "\n\nO que voc\u00ea mudar aqui vale s\u00f3 para este jogo; o resto segue as configura\u00e7\u00f5es globais (engrenagem da biblioteca). O ponto \u25CF marca o que foi personalizado neste jogo.");
        for (View v : globalOnly) v.setVisibility(g ? GONE : VISIBLE);
        if (!g) setOverridden(java.util.Collections.<String>emptySet());
        showTab(0);
    }
    /** marca (\u25CF) os ajustes que o jogo personalizou; chaves de GameSettings */
    public void setOverridden(java.util.Set<String> keys) {
        for (java.util.Map.Entry<String, TextView> e : marks.entrySet()) { TextView t = e.getValue(); String base = (String) t.getTag(); t.setText(keys.contains(e.getKey()) ? base + "  \u25CF" : base); }
    }

    /** margens seguras em px (entalhe / barra de gestos) */
    public void setInsets(int l, int t, int r, int b) { il = l; it = t; ir = r; ib = b; applyPadding(getWidth()); }
    @Override protected void onMeasure(int ws, int hs) { int w = MeasureSpec.getSize(ws); if (MeasureSpec.getMode(ws) != MeasureSpec.UNSPECIFIED && w > 0) applyPadding(w); super.onMeasure(ws, hs); }
    /** em telas largas (paisagem/tablet) a lista fica centralizada com no maximo ~600 dp */
    private void applyPadding(int w) {
        int side = Math.max(dp(8), (w - il - ir - dp(600)) / 2);
        page.setPadding(il, it, ir, ib); content.setPadding(side + dp(12), dp(4), side + dp(12), dp(24)); gfx.setPadding(side + dp(12), dp(4), side + dp(12), dp(24)); ctl.setPadding(side + dp(12), dp(4), side + dp(12), dp(24)); sys.setPadding(side + dp(12), dp(4), side + dp(12), dp(24));
    }

    /** botao de acao largo e com contorno na aba Controles; confirm: pede um segundo toque (3 s) para evitar perder o layout sem querer */
    private TextView addAction(LinearLayout dest, final String label, final boolean confirm, final OnClickListener act) {
        final TextView b = text(label, 15, true); b.setGravity(Gravity.CENTER); b.setPadding(dp(16), dp(12), dp(16), dp(12)); b.setBackground(stroke(0xB0FFFFFF, 2, 18, 0x00000000)); b.setClickable(true);
        final Runnable back = new Runnable() { public void run() { b.setText(label); b.setAlpha(1f); } };
        b.setOnClickListener(new OnClickListener() { public void onClick(View v) {
            if (!confirm) { act.onClick(v); return; }
            if (b.getTag() == null) { b.setTag("armed"); b.setText("Toque de novo para confirmar"); b.removeCallbacks(back); b.postDelayed(new Runnable() { public void run() { b.setTag(null); back.run(); } }, 3000); }
            else { b.setTag(null); b.removeCallbacks(back); back.run(); act.onClick(v); } } });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT); lp.topMargin = dp(10); dest.addView(b, lp); return b;
    }
    /** adiciona uma linha com chave liga/desliga */
    private Toggle addToggle(LinearLayout dest, String key, String name, String desc, Toggle.OnChange cb) {
        LinearLayout row = new LinearLayout(getContext()); row.setBaselineAligned(false); row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(dp(14), dp(14), dp(14), dp(14)); row.setBackground(stroke(0x40FFFFFF, 1, 12, 0x00000000));
        LinearLayout col = new LinearLayout(getContext()); col.setOrientation(LinearLayout.VERTICAL);
        TextView t = text(name, 17, true); t.setGravity(Gravity.START); col.addView(t); if (key != null) reg(key, t);
        TextView d = text(desc, 13, false); d.setGravity(Gravity.START); d.setAlpha(0.7f); d.setPadding(0, dp(4), 0, 0); col.addView(d);
        row.addView(col, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        final Toggle tg = new Toggle(getContext(), cb); LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(dp(52), dp(30)); lp.leftMargin = dp(16); row.addView(tg, lp);
        row.setOnClickListener(new OnClickListener() { public void onClick(View v) { tg.toggle(); } });
        LinearLayout.LayoutParams rl = new LinearLayout.LayoutParams(-1, ViewGroup.LayoutParams.WRAP_CONTENT); rl.topMargin = dp(10); dest.addView(row, rl);
        return tg;
    }

    // ------------------------------------------------------------------ chave liga/desliga desenhada com linhas finas
    static class Toggle extends View {
        interface OnChange { void onChange(boolean on); }
        private boolean on; private final OnChange cb; private final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG), fill = new Paint(Paint.ANTI_ALIAS_FLAG); private final RectF rf = new RectF();
        Toggle(Context c, OnChange cb) { super(c); this.cb = cb; line.setStyle(Paint.Style.STROKE); line.setColor(0xCCFFFFFF); fill.setStyle(Paint.Style.FILL); setClickable(true);
            setOnClickListener(new OnClickListener() { public void onClick(View v) { toggle(); } }); }
        void toggle() { setChecked(!on); if (cb != null) cb.onChange(on); }
        void setChecked(boolean v) { on = v; invalidate(); }
        @Override protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), sw = Math.max(2f, h * 0.07f); line.setStrokeWidth(sw); float r = h / 2f - sw;
            rf.set(sw, sw, w - sw, h - sw); fill.setColor(on ? 0x66FFFFFF : 0x00000000); c.drawRoundRect(rf, h / 2f, h / 2f, fill); c.drawRoundRect(rf, h / 2f, h / 2f, line);
            fill.setColor(on ? 0xFFFFFFFF : 0x99FFFFFF); float cx = on ? w - sw - r - sw : sw + r + sw; c.drawCircle(cx, h / 2f, r - sw, fill);
        }
    }

    // ------------------------------------------------------------------ botao voltar (seta)
    static class BackButton extends View {
        private final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG); private final Path p = new Path();
        BackButton(Context c) { super(c); line.setStyle(Paint.Style.STROKE); line.setColor(0xFFFFFFFF); line.setStrokeCap(Paint.Cap.ROUND); line.setStrokeJoin(Paint.Join.ROUND); setClickable(true); }
        @Override protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), s = Math.min(w, h); line.setStrokeWidth(Math.max(2.5f, s * 0.07f)); line.setAlpha(0xCC);
            c.drawCircle(w / 2f, h / 2f, s / 2f - line.getStrokeWidth(), line);
            p.rewind(); p.moveTo(w / 2f + s * 0.07f, h / 2f - s * 0.18f); p.lineTo(w / 2f - s * 0.1f, h / 2f); p.lineTo(w / 2f + s * 0.07f, h / 2f + s * 0.18f); c.drawPath(p, line);
        }
    }

    // ------------------------------------------------------------------ utilidades
    private int dp(float v) { return (int) (v * getResources().getDisplayMetrics().density + .5f); }
    private TextView text(String s, float sp, boolean bold) { TextView t = new TextView(getContext()); t.setText(s); t.setTextColor(0xFFFFFFFF); t.setTextSize(sp); t.setFakeBoldText(bold); return t; }
    private GradientDrawable stroke(int color, int widthDp, int radiusDp, int fillC) { GradientDrawable g = new GradientDrawable(); g.setColor(fillC); g.setStroke(dp(widthDp), color); g.setCornerRadius(dp(radiusDp)); return g; }
}
