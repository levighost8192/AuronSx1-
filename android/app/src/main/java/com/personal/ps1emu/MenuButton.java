package com.personal.ps1emu;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.View;

/** Botao "hamburguer" (tres barras brancas sobre fundo escuro arredondado) que abre o {@link MenuDrawer}. */
public class MenuButton extends View {
    private final Paint bg = new Paint(Paint.ANTI_ALIAS_FLAG), bar = new Paint(Paint.ANTI_ALIAS_FLAG); private final RectF r = new RectF();
    public MenuButton(Context c) {
        super(c); bg.setColor(0x99181212); bar.setColor(0xFFF2EAE7); setClickable(true); setAlpha(0.72f); setContentDescription("Menu");
    }
    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight(), s = Math.min(w, h), cx = w / 2f, cy = h / 2f;
        r.set(cx - s / 2f, cy - s / 2f, cx + s / 2f, cy + s / 2f); c.drawRoundRect(r, s * 0.28f, s * 0.28f, bg);
        float bw = s * 0.46f, bh = Math.max(2f, s * 0.07f), gap = s * 0.16f;
        for (int i = -1; i <= 1; i++) { float y = cy + i * gap; r.set(cx - bw / 2f, y - bh / 2f, cx + bw / 2f, y + bh / 2f); c.drawRoundRect(r, bh / 2f, bh / 2f, bar); }
    }
}
