package com.personal.ps1emu;

/**
 * Contas dos controles (cruz por setores, zona morta radial dos analogicos). Sem dependencia do Android para poder ser testada no PC
 * (tests/PadMathTest.java). Os bits sao os mesmos de {@link Pad}.
 */
public final class PadMath {
    private PadMath() {}
    public static final int UP = 1 << 4, RIGHT = 1 << 5, DOWN = 1 << 6, LEFT = 1 << 7, DIRS = UP | RIGHT | DOWN | LEFT;

    /**
     * Cruz de 8 direcoes a partir de um vetor (dx, dy; Y positivo = para baixo), ja dividido pelo "alcance" da cruz.
     * - zona morta central: liga a partir de {@code enter}, desliga abaixo de {@code exit} (histerese: o dedo parado perto do limite nao pisca);
     * - o eixo dominante sempre vale; o outro so entra quando passa de 50% do dominante (e so sai abaixo de 34%): empurrar quase reto para um
     *   lado nao vira diagonal, e a diagonal fica larga o bastante para ser facil de acertar. Cada direcao tem 8 setores (aprox. 53 graus para
     *   os cardeais e 37 graus para as diagonais).
     * @param prev direcoes ligadas na leitura anterior (para a histerese); 0 se nao havia nada
     */
    public static int dpad8(float dx, float dy, int prev, float enter, float exit) {
        float m = (float) Math.sqrt(dx * dx + dy * dy);
        if (m < (prev != 0 ? exit : enter)) return 0;
        float ax = Math.abs(dx), ay = Math.abs(dy);
        boolean hx = (prev & (LEFT | RIGHT)) != 0, hy = (prev & (UP | DOWN)) != 0;
        boolean xin = ax >= ay || ax >= ay * (hx ? 0.34f : 0.50f), yin = ay >= ax || ay >= ax * (hy ? 0.34f : 0.50f);
        int r = 0;
        if (xin) r |= dx < 0 ? LEFT : RIGHT;
        if (yin) r |= dy < 0 ? UP : DOWN;
        return r;
    }

    /**
     * Zona morta RADIAL com reescala: abaixo de {@code dz} (fracao do curso) vale 0; de {@code dz} ate {@code sat} o valor sobe suavemente de 0 a 1
     * (sem "degrau" na borda da zona morta, que fazia o personagem arrancar); acima de {@code sat} fica em 1 (pequenos analogicos que nao chegam a
     * 100% ainda alcancam o curso total). Mantem a direcao do vetor (a zona morta e circular, nao em cruz). Entrada e saida em -1..1.
     * @return {x, y} reescalados
     */
    public static void radial(float x, float y, float dz, float sat, float[] out) {
        float m = (float) Math.sqrt(x * x + y * y);
        if (m <= dz || m == 0f) { out[0] = 0f; out[1] = 0f; return; }
        float s = Math.min(1f, (m - dz) / (sat - dz)) / m;
        out[0] = x * s; out[1] = y * s;
    }

    /** analogico (-1..1; Y para baixo) -> byte do PS1 (0..255, 128 = centro, 0 = esquerda/cima, 255 = direita/baixo) */
    public static int toByte(float v) {
        v = Math.max(-1f, Math.min(1f, v));
        return Math.max(0, Math.min(255, Math.round(v >= 0 ? 128f + v * 127f : 128f + v * 128f)));
    }
}
