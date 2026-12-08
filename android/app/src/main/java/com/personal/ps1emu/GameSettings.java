package com.personal.ps1emu;

import java.util.HashSet;
import java.util.Locale;
import java.util.Set;

/**
 * Configuracoes POR JOGO. Cada jogo guarda so as EXCECOES que o usuario mudou; tudo o que nao foi mudado segue as configuracoes globais
 * (mudar uma global depois continua valendo para os jogos que nao a personalizaram). Sem Android: o armazenamento e a leitura das globais
 * entram por interfaces, para testar a logica no PC.
 *
 * Chave do jogo: o SERIAL do disco (ex. SCUS-94426) quando se conhece; senao "n_" + nome do arquivo. Se as excecoes foram gravadas com a chave do arquivo
 * (jogo ainda nao identificado) e depois o serial aparece, elas sao movidas para a chave do serial (nada se perde).
 */
final class GameSettings {
    private GameSettings() {}

    static final String FASTBOOT = "fastboot", RESOLUTION = "resolution", THREADS = "rthreads", ASPECT = "aspect", WIDESCREEN = "widescreen",
        OSD = "osd", NO_RSTICK = "norstick", ANALOG_REAL = "analogreal", DEADZONE = "deadzone", SPEED = "speed";
    /** tudo o que pode ser personalizado por jogo (a opcao "ocultar botoes com controle" e do aparelho, nao do jogo) */
    static final String[] KEYS = {FASTBOOT, RESOLUTION, THREADS, ASPECT, WIDESCREEN, OSD, NO_RSTICK, ANALOG_REAL, DEADZONE, SPEED};
    /** quantidade de opcoes de cada ajuste de lista (iguais as de SettingsView) e mascara maxima do OSD */
    static final int RES_N = 6, THR_N = 5, ASP_N = 3, DZ_N = 3, OSD_ALL = 15;
    static final int DEF_DEADZONE = 1;
    /** velocidade da emulacao em %: 1..300, 100 = original */
    static final int SPEED_MIN = 1, SPEED_MAX = 300, SPEED_DEF = 100;
    static int clampSpeed(int v, int def) { return v < SPEED_MIN || v > SPEED_MAX ? def : v; }

    /** armazenamento das excecoes (valores inteiros; booleano = 0/1) */
    interface Store { boolean has(String k); int get(String k, int def); void put(String k, int v); void remove(String k); Set<String> keys(); }
    /** configuracoes globais (as do app) */
    interface Base { boolean getBool(String k, boolean def); int getInt(String k, int def); }

    /** valores efetivos de um jogo (ja validados) */
    static final class Snap {
        boolean fastboot, widescreen, noRightStick, analogReal; int resolution, threads, aspect, osd, deadzone = DEF_DEADZONE, speed = SPEED_DEF;
        Snap copy() { Snap s = new Snap(); s.fastboot = fastboot; s.widescreen = widescreen; s.noRightStick = noRightStick; s.analogReal = analogReal; s.resolution = resolution; s.threads = threads; s.aspect = aspect; s.osd = osd; s.deadzone = deadzone; s.speed = speed; return s; }
        @Override public boolean equals(Object o) { if (!(o instanceof Snap)) return false; Snap s = (Snap) o;
            return fastboot == s.fastboot && widescreen == s.widescreen && noRightStick == s.noRightStick && analogReal == s.analogReal && resolution == s.resolution && threads == s.threads && aspect == s.aspect && osd == s.osd && deadzone == s.deadzone && speed == s.speed; }
        @Override public int hashCode() { return resolution * 31 + threads * 7 + aspect * 3 + osd + deadzone; }
    }

    private static int clamp(int v, int n, int def) { return v < 0 || v >= n ? def : v; }

    /** configuracoes globais, validadas */
    static Snap global(Base b) {
        Snap s = new Snap();
        s.fastboot = b.getBool(FASTBOOT, false); s.widescreen = b.getBool(WIDESCREEN, false); s.noRightStick = b.getBool(NO_RSTICK, false); s.analogReal = b.getBool(ANALOG_REAL, false);
        s.resolution = clamp(b.getInt(RESOLUTION, 0), RES_N, 0); s.threads = clamp(b.getInt(THREADS, 0), THR_N, 0); s.aspect = clamp(b.getInt(ASPECT, 0), ASP_N, 0);
        s.osd = b.getInt(OSD, 0) & OSD_ALL; s.deadzone = clamp(b.getInt(DEADZONE, DEF_DEADZONE), DZ_N, DEF_DEADZONE);
        s.speed = clampSpeed(b.getInt(SPEED, SPEED_DEF), SPEED_DEF);
        return s;
    }

    /** globais + excecoes do jogo. gameKey == null (ou sem excecoes) = so as globais. */
    static Snap effective(Base b, Store st, String gameKey) {
        Snap s = global(b); if (gameKey == null) return s;
        if (has(st, gameKey, FASTBOOT)) s.fastboot = st.get(id(gameKey, FASTBOOT), 0) != 0;
        if (has(st, gameKey, WIDESCREEN)) s.widescreen = st.get(id(gameKey, WIDESCREEN), 0) != 0;
        if (has(st, gameKey, NO_RSTICK)) s.noRightStick = st.get(id(gameKey, NO_RSTICK), 0) != 0;
        if (has(st, gameKey, ANALOG_REAL)) s.analogReal = st.get(id(gameKey, ANALOG_REAL), 0) != 0;
        if (has(st, gameKey, RESOLUTION)) s.resolution = clamp(st.get(id(gameKey, RESOLUTION), 0), RES_N, s.resolution);
        if (has(st, gameKey, THREADS)) s.threads = clamp(st.get(id(gameKey, THREADS), 0), THR_N, s.threads);
        if (has(st, gameKey, ASPECT)) s.aspect = clamp(st.get(id(gameKey, ASPECT), 0), ASP_N, s.aspect);
        if (has(st, gameKey, OSD)) s.osd = st.get(id(gameKey, OSD), 0) & OSD_ALL;
        if (has(st, gameKey, DEADZONE)) s.deadzone = clamp(st.get(id(gameKey, DEADZONE), DEF_DEADZONE), DZ_N, s.deadzone);
        if (has(st, gameKey, SPEED)) s.speed = clampSpeed(st.get(id(gameKey, SPEED), SPEED_DEF), s.speed);
        return s;
    }

    private static String id(String gameKey, String k) { return gameKey + "|" + k; }
    static boolean has(Store st, String gameKey, String k) { return st.has(id(gameKey, k)); }
    /** o jogo tem alguma excecao? */
    static boolean hasAny(Store st, String gameKey) { for (String k : KEYS) if (has(st, gameKey, k)) return true; return false; }
    /** quais ajustes o jogo personalizou */
    static Set<String> overridden(Store st, String gameKey) { Set<String> o = new HashSet<String>(); if (gameKey != null) for (String k : KEYS) if (has(st, gameKey, k)) o.add(k); return o; }
    static void set(Store st, String gameKey, String k, int v) { if (gameKey != null) st.put(id(gameKey, k), v); }
    /** volta o jogo para as configuracoes globais (apaga todas as excecoes dele) */
    static void reset(Store st, String gameKey) { if (gameKey != null) for (String k : KEYS) st.remove(id(gameKey, k)); }

    /** chave por nome de arquivo (usada enquanto o serial do jogo nao e conhecido) */
    static String fileKey(String fileName) {
        StringBuilder b = new StringBuilder("n_"); String f = fileName == null ? "" : fileName;
        for (int i = 0; i < f.length(); i++) { char c = f.charAt(i); b.append(Character.isLetterOrDigit(c) || c == '.' || c == '-' || c == '_' ? c : '_'); }
        return b.toString().toLowerCase(Locale.ROOT);
    }

    /**
     * Chave do jogo: o serial (se ha) e, nesse caso, traz para ele as excecoes que tenham sido gravadas antes com a chave do arquivo ou com outro serial
     * conhecido (alt). Nao sobrescreve excecoes que o serial ja tem.
     */
    static String keyFor(Store st, String serial, String altSerial, String fileName) {
        String fk = fileKey(fileName);
        String ser = serial != null && !serial.trim().isEmpty() ? serial.trim() : null;
        String alt = altSerial != null && !altSerial.trim().isEmpty() ? altSerial.trim() : null;
        if (ser == null) ser = alt;
        if (ser == null) return fk;
        if (!hasAny(st, ser)) {
            for (String from : new String[]{alt, fk}) { if (from == null || from.equals(ser) || !hasAny(st, from)) continue; move(st, from, ser); break; }
        }
        return ser;
    }
    private static void move(Store st, String from, String to) { for (String k : KEYS) if (has(st, from, k)) { st.put(id(to, k), st.get(id(from, k), 0)); st.remove(id(from, k)); } }
}
