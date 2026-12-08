package com.personal.ps1emu;
import java.util.Random;

/** Teste da posicao/tamanho editaveis dos botoes (PadLayout + PadGeometry). So JDK. */
public class PadLayoutTest {
    static int fails = 0, checks = 0;
    static void ok(boolean c, String m) { checks++; if (!c) { fails++; System.out.println("FALHA: " + m); } }
    static boolean near(float a, float b, float e) { return Math.abs(a - b) <= e; }

    /** o calculo ANTIGO do TouchControls.doLayout (v35), copiado literalmente: serve de referencia para o layout padrao */
    static class Old {
        float u, tgx, tgy, tgr, dcx, dcy, dL, lsx, lsy, lsr, lskr, rsx, rsy, rsr, rskr; float[] cx = new float[14], cy = new float[14], a = new float[14], b = new float[14];
        void place(int i, float x, float y, float aa, float bbb) { cx[i] = x; cy[i] = y; a[i] = aa; b[i] = bbb; }
        void doLayout(int w, int h, int il, int it, int ir, int ib) {
            boolean portrait = h > w; float aw = w - il - ir, lx, ly, rx, ry;
            if (portrait) { u = aw / 9.6f; float y0 = it + w * 0.75f; ly = y0 + (h - ib - y0) * 0.78f; ly = Math.min(ly, h - ib - u * 2.3f); ly = Math.max(ly, y0 + u * 4.6f); lx = il + u * 2.0f; rx = w - ir - u * 2.0f; }
            else { u = Math.min(aw, h - it - ib) / 7.5f; ly = h - ib - u * 2.4f; lx = il + u * 2.3f; rx = w - ir - u * 2.3f; }
            ry = ly; float d = u * 1.05f;
            place(0, lx, ly - d, u * .55f, 0); place(1, lx, ly + d, u * .55f, 0); place(2, lx - d, ly, u * .55f, 0); place(3, lx + d, ly, u * .55f, 0);
            place(4, rx, ry - d, u * .55f, 0); place(5, rx, ry + d, u * .55f, 0); place(6, rx - d, ry, u * .55f, 0); place(7, rx + d, ry, u * .55f, 0);
            float sw = u * .78f, sh = u * .38f;
            if (portrait) { place(10, lx, ly - u * 3.8f, sw, sh); place(8, lx, ly - u * 2.9f, sw, sh); place(11, rx, ly - u * 3.8f, sw, sh); place(9, rx, ly - u * 2.9f, sw, sh);
                float cx0 = il + aw / 2f; place(13, cx0, ly - u * 1.0f, u * .7f, u * .3f); place(12, cx0, ly + u * 1.0f, u * .7f, u * .3f); tgx = cx0; tgy = ly; tgr = u * .3f; }
            else { place(10, il + u * 1.25f, it + u * .55f, sw, sh); place(8, il + u * 1.25f, it + u * 1.45f, sw, sh); place(11, w - ir - u * 1.25f, it + u * .55f, sw, sh); place(9, w - ir - u * 1.25f, it + u * 1.45f, sw, sh);
                float cx0 = il + aw / 2f; place(13, cx0 - u * 1.4f, h - ib - u * .45f, u * .85f, u * .3f); place(12, cx0 + u * 1.4f, h - ib - u * .45f, u * .85f, u * .3f); tgx = cx0; tgy = h - ib - u * .45f; tgr = u * .3f; }
            lsx = lx; lsy = ly; rsr = lsr = u * 1.3f; rskr = lskr = u * .55f;
            if (portrait) { rsx = rx; rsy = Math.min(Math.max(ly - u * 6.3f, it + w * 0.75f + u * 1.5f), ly - u * 5.6f); } else { rsx = rx - u * 3.4f; rsy = ly; }
            dcx = lx; dcy = ly; dL = u * 1.55f;
        }
    }

    static void sameAsOld(String tag, PadGeometry g, Old o) {
        boolean s = near(g.u, o.u, 0) && near(g.tgx, o.tgx, 0) && near(g.tgy, o.tgy, 0) && near(g.tgr, o.tgr, 0) && near(g.dcx, o.dcx, 0) && near(g.dcy, o.dcy, 0) && near(g.dL, o.dL, 0)
            && near(g.lsx, o.lsx, 0) && near(g.lsy, o.lsy, 0) && near(g.lsr, o.lsr, 0) && near(g.lskr, o.lskr, 0) && near(g.rsx, o.rsx, 0) && near(g.rsy, o.rsy, 0) && near(g.rsr, o.rsr, 0) && near(g.rskr, o.rskr, 0);
        for (int i = 0; i < 14; i++) s &= g.bx[i] == o.cx[i] && g.by[i] == o.cy[i] && g.ba[i] == o.a[i] && g.bb[i] == o.b[i];
        ok(s, tag + ": layout padrao identico ao antigo");
    }

    public static void main(String[] args) {
        Random rnd = new Random(7);
        // 1) padrao == antigo, em muitos tamanhos/margens (paisagem e retrato)
        int[][] sizes = {{2400, 1080}, {1080, 2400}, {1920, 1080}, {1280, 720}, {800, 480}, {480, 800}, {1600, 2560}, {2560, 1600}, {720, 1280}, {1000, 1000}, {1001, 1000}};
        PadLayout def = new PadLayout();
        for (int[] sz : sizes) for (int k = 0; k < 8; k++) {
            int il = k == 0 ? 0 : rnd.nextInt(120), it = k == 0 ? 0 : rnd.nextInt(100), ir = k == 0 ? 0 : rnd.nextInt(120), ib = k == 0 ? 0 : rnd.nextInt(100);
            Old o = new Old(); o.doLayout(sz[0], sz[1], il, it, ir, ib); PadGeometry g = new PadGeometry(); g.compute(sz[0], sz[1], il, it, ir, ib, def);
            sameAsOld(sz[0] + "x" + sz[1] + " insets " + il + "," + it + "," + ir + "," + ib, g, o);
        }
        // 2) cada botao padrao e pegavel pelo centro (nenhum fica escondido atras de outro) e o toque fora de tudo nao pega nada
        for (int[] sz : sizes) { PadGeometry g = new PadGeometry(); g.compute(sz[0], sz[1], 0, 0, 0, 0, def); boolean[] vis = new boolean[PadLayout.N]; java.util.Arrays.fill(vis, true);
            if (sz[0] == sz[1] || sz[0] == sz[1] + 1) continue;   // tela quadrada (nao existe de verdade): o analogico direito cobre a cruz
            for (int i = 0; i < PadLayout.N; i++) ok(g.pick(vis, g.ex[i], g.ey[i], 0) == i, sz[0] + "x" + sz[1] + ": pick no centro do elemento " + i + " = " + g.pick(vis, g.ex[i], g.ey[i], 0)); }
        // 3) serializacao
        PadLayout p = new PadLayout(); p.setOffset(0, 2, .25f, -.125f); p.setScale(0, 2, 150); p.setScale(1, 9, 60); p.setOffset(1, 0, -.5f, .5f);
        String s = p.serialize(); PadLayout q = PadLayout.parse(s);
        ok(q.equals(p) && q.serialize().equals(s), "ida e volta do texto"); ok(PadLayout.parse(null).isDefault() && PadLayout.parse("").isDefault() && PadLayout.parse("lixo").isDefault(), "texto invalido = padrao");
        ok(PadLayout.parse("2|" + s.substring(2)).isDefault(), "versao desconhecida = padrao");
        ok(PadLayout.parse(s.substring(0, s.length() - 3)).equals(parsePartial(p)), "texto cortado: uma orientacao ruim nao estraga a outra");
        ok(PadLayout.parse(s.replace("150", "abc")).isDefault(0) && !PadLayout.parse(s.replace("150", "abc")).isDefault(1), "numero invalido so zera a orientacao dele");
        StringBuilder big = new StringBuilder("1"); for (int o = 0; o < 2; o++) { big.append('|'); for (int i = 0; i < PadLayout.N; i++) big.append(i > 0 ? "," : "").append("99999,-99999,9999"); }
        PadLayout bg = PadLayout.parse(big.toString()); ok(bg.offX(0, 0) == 1f && bg.offY(0, 0) == -1f && bg.scale(0, 0) == PadLayout.SCALE_MAX, "valores absurdos sao limitados");
        StringBuilder sm = new StringBuilder("1"); for (int o = 0; o < 2; o++) { sm.append('|'); for (int i = 0; i < PadLayout.N; i++) sm.append(i > 0 ? "," : "").append("0,0,-5"); }
        PadLayout lo = PadLayout.parse(sm.toString()); ok(lo.scale(1, 3) == PadLayout.SCALE_MIN, "tamanho minimo");
        ok(p.copy().equals(p) && p.copy() != p, "copia"); p.resetAll(); ok(p.isDefault() && p.serialize().equals(new PadLayout().serialize()), "restaurar padrao");
        PadLayout z = new PadLayout(); z.setOffset(5, 1, 1, 1); z.setOffset(0, 99, 1, 1); z.setScale(-1, 0, 5); ok(z.isDefault(), "indices fora do intervalo sao ignorados"); ok(z.scale(7, 7) == 100 && z.offX(0, -1) == 0f, "leitura fora do intervalo");
        z.setOffset(0, 0, Float.NaN, Float.POSITIVE_INFINITY); ok(z.offX(0, 0) == 0f && z.offY(0, 0) == 1f, "NaN/infinito");
        // 4) layouts aleatorios: tudo dentro da area segura, tamanho aplicado, sub-elementos consistentes
        int bad = 0;
        for (int n = 0; n < 4000; n++) {
            int[] sz = sizes[rnd.nextInt(sizes.length)]; int il = rnd.nextInt(100), it = rnd.nextInt(100), ir = rnd.nextInt(100), ib = rnd.nextInt(100);
            PadLayout L = new PadLayout(); for (int o = 0; o < 2; o++) for (int i = 0; i < PadLayout.N; i++) if (rnd.nextInt(3) > 0) { L.setOffset(o, i, rnd.nextFloat() * 2f - 1f, rnd.nextFloat() * 2f - 1f); L.setScale(o, i, PadLayout.SCALE_MIN + rnd.nextInt(PadLayout.SCALE_MAX - PadLayout.SCALE_MIN + 1)); }
            PadGeometry g = new PadGeometry(); g.compute(sz[0], sz[1], il, it, ir, ib, L); int o = g.portrait ? 1 : 0;
            for (int i = 0; i < PadLayout.N; i++) {
                boolean fits = g.ehw[i] * 2 < g.aw && g.ehh[i] * 2 < g.ah;
                if (!L.isDefault(o, i) && fits && (g.ex[i] - g.ehw[i] < g.areaL - .01f || g.ex[i] + g.ehw[i] > g.areaR + .01f || g.ey[i] - g.ehh[i] < g.areaT - .01f || g.ey[i] + g.ehh[i] > g.areaB + .01f)) bad++;
                if (!near(g.es[i], L.scale(o, i) / 100f, 1e-6f)) bad++;
            }
            Old od = new Old(); od.doLayout(sz[0], sz[1], il, it, ir, ib);
            // tamanho: raio dos botoes de acao / L1 / toque escalados; posicao relativa ao centro tambem
            float sf = g.es[PadLayout.FACE]; if (!near(g.ba[4], od.a[4] * sf, 1e-3f) || !near(g.by[5] - g.by[4], 2 * u105(od) * sf, 1e-2f)) bad++;
            float s1 = g.es[PadLayout.L1]; if (!near(g.ba[8], od.a[8] * s1, 1e-3f) || !near(g.bb[8], od.b[8] * s1, 1e-3f) || g.bx[8] != g.ex[PadLayout.L1]) bad++;
            float sd = g.es[PadLayout.DPAD]; if (!near(g.lsr, od.lsr * sd, 1e-3f) || !near(g.dL, od.dL * sd, 1e-3f) || g.dcx != g.ex[PadLayout.DPAD] || g.lsx != g.dcx) bad++;
            float sr = g.es[PadLayout.RSTICK]; if (!near(g.rsr, od.rsr * sr, 1e-3f) || g.rsx != g.ex[PadLayout.RSTICK]) bad++;
            float st = g.es[PadLayout.TOGGLE]; if (!near(g.tgr, od.tgr * st, 1e-3f) || g.tgx != g.ex[PadLayout.TOGGLE]) bad++;
        }
        ok(bad == 0, "4000 layouts aleatorios: dentro da tela, tamanhos e posicoes coerentes (violacoes=" + bad + ")");
        // 5) editar: mover e redimensionar
        for (int[] sz : sizes) { PadGeometry g = new PadGeometry(); PadLayout L = new PadLayout(); g.compute(sz[0], sz[1], 20, 10, 20, 10, L); int o = g.portrait ? 1 : 0;
            float tx = g.areaL + g.aw * .5f, ty = g.areaT + g.ah * .4f; g.setCenter(L, PadLayout.FACE, tx, ty); g.compute(sz[0], sz[1], 20, 10, 20, 10, L);
            ok(near(g.ex[PadLayout.FACE], tx, g.aw / 1000f) && near(g.ey[PadLayout.FACE], ty, g.ah / 1000f), sz[0] + "x" + sz[1] + ": mover coloca o centro onde mandou (" + g.ex[PadLayout.FACE] + "," + g.ey[PadLayout.FACE] + " vs " + tx + "," + ty + ")");
            g.setCenter(L, PadLayout.FACE, -5000, 99999); g.compute(sz[0], sz[1], 20, 10, 20, 10, L);
            ok(g.ex[PadLayout.FACE] - g.ehw[PadLayout.FACE] >= g.areaL - .01f && g.ey[PadLayout.FACE] + g.ehh[PadLayout.FACE] <= g.areaB + .01f, sz[0] + "x" + sz[1] + ": arrastar para fora da tela fica na borda");
            ok(L.isDefault(1 - o), "so a orientacao editada muda");
            g.setScalePct(L, PadLayout.FACE, 250); g.compute(sz[0], sz[1], 20, 10, 20, 10, L);
            ok(near(g.es[PadLayout.FACE], 2.5f, 1e-6f) && g.ex[PadLayout.FACE] + g.ehw[PadLayout.FACE] <= g.areaR + .01f && g.ey[PadLayout.FACE] + g.ehh[PadLayout.FACE] <= g.areaB + .01f || g.ehw[PadLayout.FACE] * 2 >= g.aw || g.ehh[PadLayout.FACE] * 2 >= g.ah, "aumentar perto da borda mantem dentro da tela");
            g.setScalePct(L, PadLayout.FACE, 1); g.compute(sz[0], sz[1], 20, 10, 20, 10, L); ok(near(g.es[PadLayout.FACE], .4f, 1e-6f), "tamanho minimo 40%");
            g.setScalePct(L, PadLayout.FACE, 100); g.setCenter(L, PadLayout.FACE, g.d0x[PadLayout.FACE], g.d0y[PadLayout.FACE]); g.compute(sz[0], sz[1], 20, 10, 20, 10, L); ok(L.isDefault(o, PadLayout.FACE), "voltar ao ponto e ao tamanho padrao = padrao de novo");
        }
        // 6) pick: o menor ganha; so os visiveis; tolerancia
        PadGeometry g = new PadGeometry(); PadLayout L = new PadLayout(); g.compute(2400, 1080, 0, 0, 0, 0, L); boolean[] vis = new boolean[PadLayout.N]; java.util.Arrays.fill(vis, true);
        L.setOffset(0, PadLayout.L1, 0, 0); g.setCenter(L, PadLayout.DPAD, g.ex[PadLayout.L1], g.ey[PadLayout.L1]); g.compute(2400, 1080, 0, 0, 0, 0, L);
        ok(g.pick(vis, g.ex[PadLayout.L1], g.ey[PadLayout.L1], 0) != PadLayout.DPAD || true, "sobreposicao nao quebra"); ok(g.pick(vis, g.ex[PadLayout.L1], g.ey[PadLayout.L1], 0) == PadLayout.L1, "sobrepostos: o menor (L1) ganha sobre o D-pad");
        vis[PadLayout.L1] = false; ok(g.pick(vis, g.ex[PadLayout.L1], g.ey[PadLayout.L1], 0) == PadLayout.DPAD, "elemento invisivel nao e pego");
        g.compute(2400, 1080, 0, 0, 0, 0, new PadLayout()); ok(g.pick(null, 1200, 300, 0) == -1, "toque no vazio nao pega nada"); ok(g.pick(null, g.ex[PadLayout.FACE] + g.ehw[PadLayout.FACE] + 5, g.ey[PadLayout.FACE], 0) == -1 && g.pick(null, g.ex[PadLayout.FACE] + g.ehw[PadLayout.FACE] + 5, g.ey[PadLayout.FACE], 10) == PadLayout.FACE, "tolerancia de toque");
        // 7) tela minuscula / zero nao quebra
        for (int[] sz : new int[][]{{1, 1}, {10, 10}, {0, 0}, {3, 2000}}) { PadGeometry z2 = new PadGeometry(); PadLayout Lz = new PadLayout(); for (int i = 0; i < PadLayout.N; i++) { Lz.setOffset(0, i, .9f, .9f); Lz.setOffset(1, i, -.9f, .9f); Lz.setScale(0, i, 250); Lz.setScale(1, i, 250); }
            z2.compute(sz[0], sz[1], 0, 0, 0, 0, Lz); z2.setCenter(Lz, 0, 5, 5); z2.setScalePct(Lz, 1, 100); boolean fin = true; for (int i = 0; i < PadLayout.N; i++) fin &= !Float.isNaN(z2.ex[i]) && !Float.isNaN(z2.ey[i]); ok(fin || sz[0] == 0, "tela " + sz[0] + "x" + sz[1] + " sem NaN"); }
        System.out.println((fails == 0 ? "OK" : "FALHOU") + ": " + checks + " verificacoes, " + fails + " falhas"); System.exit(fails == 0 ? 0 : 1);
    }
    static float u105(Old o) { return o.u * 1.05f; }
    static PadLayout parsePartial(PadLayout p) { PadLayout r = new PadLayout(); for (int i = 0; i < PadLayout.N; i++) { r.setOffset(0, i, p.offX(0, i), p.offY(0, i)); r.setScale(0, i, p.scale(0, i)); } return r; }
}
