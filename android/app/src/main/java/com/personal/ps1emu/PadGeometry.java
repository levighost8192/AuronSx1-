package com.personal.ps1emu;

/**
 * Geometria dos botoes na tela: calcula onde fica cada botao a partir do tamanho da tela, das margens seguras e do PadLayout (editado pelo usuario).
 * Sem Android, para testar no PC (tests/PadLayoutTest.java compara o resultado padrao, numero a numero, com o calculo antigo do TouchControls).
 *
 * Com o layout padrao o resultado e EXATAMENTE o de antes. Elementos mexidos pelo usuario sao mantidos dentro da area segura da tela.
 */
final class PadGeometry {
    // indices dos botoes (iguais aos de TouchControls): 0-3 direcoes | 4-7 simbolos | 8-11 ombros (L1,R1,L2,R2) | 12-13 start/select
    static final int NB = 14;
    float u; boolean portrait;
    final float[] bx = new float[NB], by = new float[NB], ba = new float[NB], bb = new float[NB];      // centro e raio (ou meia-largura/meia-altura)
    float lsx, lsy, lsr, lskr, rsx, rsy, rsr, rskr;                                                       // analogicos: centro, raio do circulo e da bolinha
    float tgx, tgy, tgr;                                                                                    // botao redondo
    float dcx, dcy, dL, crossA;                                                                             // cruz: centro, alcance do toque, meia-espessura do braco
    float sd = 1f, sf = 1f;                                                                                 // escala do D-pad e dos botoes de acao (para o desenho)
    /** por elemento (PadLayout.*): centro final, escala (1 = 100%), meia-largura/meia-altura da caixa, centro padrao */
    final float[] ex = new float[PadLayout.N], ey = new float[PadLayout.N], es = new float[PadLayout.N], ehw = new float[PadLayout.N], ehh = new float[PadLayout.N];
    final float[] d0x = new float[PadLayout.N], d0y = new float[PadLayout.N];
    float areaL, areaT, areaR, areaB, aw, ah;                                                                // area segura

    /** menor centro/maior centro de uma caixa de meia-largura half dentro de [lo,hi]; se nao cabe, centraliza */
    static float clampCenter(float c, float half, float lo, float hi) {
        if (half * 2f >= hi - lo) return (lo + hi) / 2f;
        return c < lo + half ? lo + half : c > hi - half ? hi - half : c;
    }

    void compute(int w, int h, int il, int it, int ir, int ib, PadLayout lay) {
        portrait = h > w; int o = portrait ? PadLayout.PORT : PadLayout.LAND;
        aw = w - il - ir; ah = h - it - ib; areaL = il; areaT = it; areaR = w - ir; areaB = h - ib;
        float lx, ly, rx, ry;
        if (portrait) {
            u = aw / 9.6f;
            float y0 = it + w * 0.75f;                                  // base da imagem
            ly = y0 + (h - ib - y0) * 0.78f; ly = Math.min(ly, h - ib - u * 2.3f); ly = Math.max(ly, y0 + u * 4.6f);
            lx = il + u * 2.0f; rx = w - ir - u * 2.0f;
        } else {
            u = Math.min(aw, h - it - ib) / 7.5f;
            ly = h - ib - u * 2.4f; lx = il + u * 2.3f; rx = w - ir - u * 2.3f;
        }
        ry = ly;
        float sw = u * .78f, sh = u * .38f;
        // ---- 1) posicao padrao (centro) e tamanho padrao (meia-caixa) de cada elemento: o que o TouchControls sempre calculou
        float[] hwd = new float[PadLayout.N], hhd = new float[PadLayout.N];
        d0x[PadLayout.DPAD] = lx; d0y[PadLayout.DPAD] = ly; hwd[PadLayout.DPAD] = hhd[PadLayout.DPAD] = u * 1.55f;
        d0x[PadLayout.FACE] = rx; d0y[PadLayout.FACE] = ry; hwd[PadLayout.FACE] = hhd[PadLayout.FACE] = u * 1.6f;
        float rcx, rcy;
        if (portrait) { rcx = rx; rcy = Math.min(Math.max(ly - u * 6.3f, it + w * 0.75f + u * 1.5f), ly - u * 5.6f); }   // retrato: na faixa livre acima dos botoes
        else { rcx = rx - u * 3.4f; rcy = ly; }                                      // paisagem: logo a esquerda dos simbolos
        d0x[PadLayout.RSTICK] = rcx; d0y[PadLayout.RSTICK] = rcy; hwd[PadLayout.RSTICK] = hhd[PadLayout.RSTICK] = u * 1.3f;
        float cx = il + aw / 2f;
        if (portrait) {                                                  // L2/R2 e L1/R1 logo acima do D-pad e dos simbolos
            d0x[PadLayout.L2] = lx; d0y[PadLayout.L2] = ly - u * 3.8f; d0x[PadLayout.L1] = lx; d0y[PadLayout.L1] = ly - u * 2.9f;
            d0x[PadLayout.R2] = rx; d0y[PadLayout.R2] = ly - u * 3.8f; d0x[PadLayout.R1] = rx; d0y[PadLayout.R1] = ly - u * 2.9f;
            d0x[PadLayout.SELECT] = cx; d0y[PadLayout.SELECT] = ly - u * 1.0f; d0x[PadLayout.START] = cx; d0y[PadLayout.START] = ly + u * 1.0f;
            d0x[PadLayout.TOGGLE] = cx; d0y[PadLayout.TOGGLE] = ly;
            hwd[PadLayout.SELECT] = hwd[PadLayout.START] = u * .7f;
        } else {
            d0x[PadLayout.L2] = il + u * 1.25f; d0y[PadLayout.L2] = it + u * .55f; d0x[PadLayout.L1] = il + u * 1.25f; d0y[PadLayout.L1] = it + u * 1.45f;
            d0x[PadLayout.R2] = w - ir - u * 1.25f; d0y[PadLayout.R2] = it + u * .55f; d0x[PadLayout.R1] = w - ir - u * 1.25f; d0y[PadLayout.R1] = it + u * 1.45f;
            d0x[PadLayout.SELECT] = cx - u * 1.4f; d0y[PadLayout.SELECT] = h - ib - u * .45f; d0x[PadLayout.START] = cx + u * 1.4f; d0y[PadLayout.START] = h - ib - u * .45f;
            d0x[PadLayout.TOGGLE] = cx; d0y[PadLayout.TOGGLE] = h - ib - u * .45f;
            hwd[PadLayout.SELECT] = hwd[PadLayout.START] = u * .85f;
        }
        for (int i = PadLayout.L1; i <= PadLayout.L2 + 1; i++) { hwd[i] = sw; hhd[i] = sh; }   // L1,R1,L2,R2
        hhd[PadLayout.SELECT] = hhd[PadLayout.START] = u * .3f;
        hwd[PadLayout.TOGGLE] = hhd[PadLayout.TOGGLE] = u * .3f;
        // ---- 2) aplica o layout do usuario: deslocamento + tamanho; so mexe (e limita a tela) no que foi personalizado
        for (int i = 0; i < PadLayout.N; i++) {
            float s = lay.scale(o, i) / 100f; es[i] = s; ehw[i] = hwd[i] * s; ehh[i] = hhd[i] * s;
            if (lay.isDefault(o, i)) { ex[i] = d0x[i]; ey[i] = d0y[i]; }
            else { ex[i] = clampCenter(d0x[i] + lay.offX(o, i) * aw, ehw[i], areaL, areaR); ey[i] = clampCenter(d0y[i] + lay.offY(o, i) * ah, ehh[i], areaT, areaB); }
        }
        // ---- 3) sub-elementos a partir do centro e da escala finais
        sd = es[PadLayout.DPAD]; sf = es[PadLayout.FACE];
        float d = u * 1.05f * sd, r = u * .55f * sd; float ax = ex[PadLayout.DPAD], ay = ey[PadLayout.DPAD];
        put(0, ax, ay - d, r, 0); put(1, ax, ay + d, r, 0); put(2, ax - d, ay, r, 0); put(3, ax + d, ay, r, 0);
        d = u * 1.05f * sf; r = u * .55f * sf; ax = ex[PadLayout.FACE]; ay = ey[PadLayout.FACE];
        put(4, ax, ay - d, r, 0); put(5, ax, ay + d, r, 0); put(6, ax - d, ay, r, 0); put(7, ax + d, ay, r, 0);
        int[] sh2 = {PadLayout.L1, PadLayout.R1, PadLayout.L2, PadLayout.R2, PadLayout.START, PadLayout.SELECT};
        for (int k = 0; k < sh2.length; k++) { int e = sh2[k]; put(8 + k, ex[e], ey[e], ehw[e], ehh[e]); }
        tgx = ex[PadLayout.TOGGLE]; tgy = ey[PadLayout.TOGGLE]; tgr = u * .3f * es[PadLayout.TOGGLE];
        lsx = ex[PadLayout.DPAD]; lsy = ey[PadLayout.DPAD]; lsr = u * 1.3f * sd; lskr = u * .55f * sd;
        rsx = ex[PadLayout.RSTICK]; rsy = ey[PadLayout.RSTICK]; rsr = u * 1.3f * es[PadLayout.RSTICK]; rskr = u * .55f * es[PadLayout.RSTICK];
        dcx = lsx; dcy = lsy; dL = u * 1.55f * sd; crossA = u * .42f * sd;
    }
    private void put(int i, float x, float y, float a, float b) { bx[i] = x; by[i] = y; ba[i] = a; bb[i] = b; }

    // ------------------------------------------------------------------ edicao
    /** elemento sob o ponto (menor caixa entre as que contem o ponto, com folga tol em px); -1 se nenhum. vis[i] = o elemento esta na tela. */
    int pick(boolean[] vis, float x, float y, float tol) {
        int best = -1; float bestA = Float.MAX_VALUE;
        for (int i = 0; i < PadLayout.N; i++) {
            if (vis != null && !vis[i]) continue;
            if (Math.abs(x - ex[i]) > ehw[i] + tol || Math.abs(y - ey[i]) > ehh[i] + tol) continue;
            float a = (ehw[i] + tol) * (ehh[i] + tol); if (a < bestA) { bestA = a; best = i; }
        }
        return best;
    }
    /** coloca o centro do elemento i em (cx,cy) (limitado a area segura) e grava como deslocamento no layout */
    void setCenter(PadLayout lay, int i, float cx, float cy) {
        int o = portrait ? PadLayout.PORT : PadLayout.LAND; if (aw <= 0 || ah <= 0) return;
        float x = clampCenter(cx, ehw[i], areaL, areaR), y = clampCenter(cy, ehh[i], areaT, areaB);
        lay.setOffset(o, i, (x - d0x[i]) / aw, (y - d0y[i]) / ah);
    }
    /** muda o tamanho do elemento i (em %), mantendo o centro, e o recoloca dentro da tela se o novo tamanho estourar */
    void setScalePct(PadLayout lay, int i, int pct) {
        int o = portrait ? PadLayout.PORT : PadLayout.LAND; if (aw <= 0 || ah <= 0) return;
        int p = PadLayout.clampScale(pct); float k = p / 100f / es[i];
        float hw = ehw[i] * k, hh = ehh[i] * k, cx = ex[i], cy = ey[i];
        lay.setScale(o, i, p);
        lay.setOffset(o, i, (clampCenter(cx, hw, areaL, areaR) - d0x[i]) / aw, (clampCenter(cy, hh, areaT, areaB) - d0y[i]) / ah);
    }
}
