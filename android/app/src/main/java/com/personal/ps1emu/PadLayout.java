package com.personal.ps1emu;

/**
 * Posicao e tamanho dos botoes na tela (editavel pelo usuario). Sem Android, para testar no PC (tests/PadLayoutTest.java).
 *
 * Sao 10 elementos; cada um tem um deslocamento (em relacao a posicao padrao, como fracao da largura/altura da area segura) e um tamanho em %.
 * Paisagem e retrato tem layouts separados (a tela e muito diferente nos dois). Tudo em inteiros (milesimos / %), para guardar como texto.
 * Valores invalidos ou texto estragado nunca quebram: viram o padrao.
 */
final class PadLayout {
    static final int DPAD = 0, FACE = 1, RSTICK = 2, L1 = 3, R1 = 4, L2 = 5, R2 = 6, SELECT = 7, START = 8, TOGGLE = 9, N = 10;
    /** nomes mostrados na tela de edicao */
    static final String[] NAMES = {"D-pad / analógico esquerdo", "Botões de ação", "Analógico direito", "L1", "R1", "L2", "R2", "Select", "Start", "Botão de modo"};
    static final int SCALE_MIN = 40, SCALE_MAX = 250, SCALE_DEF = 100, SCALE_STEP = 5;
    /** deslocamento maximo (milesimos da largura/altura) */
    static final int OFF_MAX = 1000;
    static final int LAND = 0, PORT = 1;

    private final int[][] ox = new int[2][N], oy = new int[2][N], sc = new int[2][N];

    PadLayout() { for (int o = 0; o < 2; o++) for (int i = 0; i < N; i++) sc[o][i] = SCALE_DEF; }

    PadLayout copy() { PadLayout c = new PadLayout(); for (int o = 0; o < 2; o++) for (int i = 0; i < N; i++) { c.ox[o][i] = ox[o][i]; c.oy[o][i] = oy[o][i]; c.sc[o][i] = sc[o][i]; } return c; }
    @Override public boolean equals(Object x) { if (!(x instanceof PadLayout)) return false; PadLayout p = (PadLayout) x;
        for (int o = 0; o < 2; o++) for (int i = 0; i < N; i++) if (ox[o][i] != p.ox[o][i] || oy[o][i] != p.oy[o][i] || sc[o][i] != p.sc[o][i]) return false; return true; }
    @Override public int hashCode() { return serialize().hashCode(); }

    private static int ok(int o, int i) { return (o == LAND || o == PORT) && i >= 0 && i < N ? 1 : 0; }
    float offX(int o, int i) { return ok(o, i) == 0 ? 0f : ox[o][i] / 1000f; }
    float offY(int o, int i) { return ok(o, i) == 0 ? 0f : oy[o][i] / 1000f; }
    int scale(int o, int i) { return ok(o, i) == 0 ? SCALE_DEF : sc[o][i]; }
    /** o elemento esta na posicao e no tamanho padrao? */
    boolean isDefault(int o, int i) { return ok(o, i) == 0 || (ox[o][i] == 0 && oy[o][i] == 0 && sc[o][i] == SCALE_DEF); }
    boolean isDefault(int o) { for (int i = 0; i < N; i++) if (!isDefault(o, i)) return false; return true; }
    boolean isDefault() { return isDefault(LAND) && isDefault(PORT); }

    static int clampScale(int pct) { return pct < SCALE_MIN ? SCALE_MIN : pct > SCALE_MAX ? SCALE_MAX : pct; }
    static int clampOff(float f) { if (f != f) return 0; int v = Math.round(f * 1000f); return v < -OFF_MAX ? -OFF_MAX : v > OFF_MAX ? OFF_MAX : v; }
    void setOffset(int o, int i, float fx, float fy) { if (ok(o, i) == 0) return; ox[o][i] = clampOff(fx); oy[o][i] = clampOff(fy); }
    void setScale(int o, int i, int pct) { if (ok(o, i) == 0) return; sc[o][i] = clampScale(pct); }
    void reset(int o, int i) { if (ok(o, i) == 0) return; ox[o][i] = 0; oy[o][i] = 0; sc[o][i] = SCALE_DEF; }
    void reset(int o) { for (int i = 0; i < N; i++) reset(o, i); }
    void resetAll() { reset(LAND); reset(PORT); }

    // ---- texto: "1|<paisagem>|<retrato>", cada um com N trincas ox,oy,sc separadas por virgula
    String serialize() {
        StringBuilder b = new StringBuilder("1");
        for (int o = 0; o < 2; o++) { b.append('|'); for (int i = 0; i < N; i++) { if (i > 0) b.append(','); b.append(ox[o][i]).append(',').append(oy[o][i]).append(',').append(sc[o][i]); } }
        return b.toString();
    }
    /** texto estragado/ausente/de outra versao: padrao. Cada orientacao e validada separadamente. */
    static PadLayout parse(String s) {
        PadLayout p = new PadLayout(); if (s == null) return p;
        String[] part = s.trim().split("\\|", -1); if (part.length != 3 || !part[0].equals("1")) return p;
        for (int o = 0; o < 2; o++) {
            String[] v = part[o + 1].split(",", -1); if (v.length != N * 3) continue;
            int[] a = new int[N], b = new int[N], c = new int[N]; boolean good = true;
            try { for (int i = 0; i < N; i++) { a[i] = Integer.parseInt(v[i * 3].trim()); b[i] = Integer.parseInt(v[i * 3 + 1].trim()); c[i] = Integer.parseInt(v[i * 3 + 2].trim()); } } catch (NumberFormatException e) { good = false; }
            if (!good) continue;
            for (int i = 0; i < N; i++) { p.ox[o][i] = Math.max(-OFF_MAX, Math.min(OFF_MAX, a[i])); p.oy[o][i] = Math.max(-OFF_MAX, Math.min(OFF_MAX, b[i])); p.sc[o][i] = clampScale(c[i]); }
        }
        return p;
    }
}
