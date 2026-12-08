package com.personal.ps1emu;

import android.content.Context;
import android.graphics.Bitmap;

import java.io.File;

/**
 * Armazenamento dos estados salvos (save states). Cada jogo tem a sua pasta e 10 slots:
 * <pre>
 *   Android/data/com.personal.ps1emu/files/savestates/&lt;Titulo&gt; [&lt;SERIAL&gt;]/slot_01.state ... slot_10.state
 * </pre>
 * (se o armazenamento externo do app nao estiver disponivel, usa a pasta interna do app). A pasta e achada pelo SERIAL do disco, entao renomear o
 * arquivo do jogo nao perde os saves. A BIOS sem disco (Memory Card) usa a pasta "BIOS".
 */
final class SaveStates {
    static final int SLOTS = 10;
    private SaveStates() {}

    /** informacoes de um slot */
    static final class Info {
        final boolean exists, valid; final long timeMs, frames; final File file;
        Info(File f, boolean exists, boolean valid, long timeMs, long frames) { this.file = f; this.exists = exists; this.valid = valid; this.timeMs = timeMs; this.frames = frames; }
    }

    /** pasta raiz de todos os estados */
    static File root(Context c) {
        File base = null;
        try { base = c.getExternalFilesDir(null); } catch (Throwable ignored) {}
        if (base == null || !(base.isDirectory() || base.mkdirs())) base = c.getFilesDir();
        File r = new File(base, "savestates"); r.mkdirs(); return r;
    }

    /** nome de pasta seguro (sem / \ : * ? " < > | etc.) */
    static String sanitize(String s) {
        if (s == null) s = "";
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < s.length(); i++) { char ch = s.charAt(i); b.append(Character.isLetterOrDigit(ch) || ch == ' ' || ch == '.' || ch == '-' || ch == '_' || ch == '(' || ch == ')' ? ch : '_'); }
        String t = b.toString().trim(); while (t.startsWith(".")) t = t.substring(1);
        if (t.length() > 60) t = t.substring(0, 60).trim();
        return t.isEmpty() ? "Jogo" : t;
    }

    /** identificador do jogo gravado dentro de cada estado e conferido ao carregar (o nucleo guarda ate 47 caracteres) */
    static String gameId(String serial, String title) {
        if (serial != null && !serial.trim().isEmpty()) return serial.trim();
        String t = sanitize(title); return t.length() > 47 ? t.substring(0, 47) : t;
    }

    /** pasta do jogo: reaproveita a que ja existe para o serial; senao "Titulo [SERIAL]" (ou so "Titulo" sem serial). Nao cria. */
    static File gameDir(Context c, String serial, String title) {
        File root = root(c);
        if (serial != null && !serial.trim().isEmpty()) {
            String tag = "[" + serial.trim() + "]"; File[] ds = root.listFiles();
            if (ds != null) for (File d : ds) if (d.isDirectory() && d.getName().endsWith(tag)) return d;
            return new File(root, sanitize(title) + " " + tag);
        }
        return new File(root, sanitize(title));
    }

    static File slotFile(File dir, int slot) { return new File(dir, String.format(java.util.Locale.US, "slot_%02d.state", slot)); }

    /** estado automatico do jogo ("continuar de onde parou"): gravado ao sair do jogo, oferecido ao abri-lo. Nao e um dos 10 slots. */
    static File resumeFile(File dir) { return new File(dir, "resume.state"); }

    /** cartao de memoria proprio do jogo (assim carregar um estado nunca desfaz os saves de outro jogo) */
    static File cardFile(File dir) { return new File(dir, "memcard1.mcr"); }

    /** copia atomica (arquivo temporario + rename); false se falhar */
    static boolean copy(File from, File to) {
        File tmp = new File(to.getPath() + ".tmp");
        try (java.io.FileInputStream in = new java.io.FileInputStream(from); java.io.FileOutputStream out = new java.io.FileOutputStream(tmp)) {
            byte[] b = new byte[16384]; int n; while ((n = in.read(b)) > 0) out.write(b, 0, n);
            out.getFD().sync();
        } catch (Throwable t) { tmp.delete(); return false; }
        if (!tmp.renameTo(to)) { tmp.delete(); return false; }
        return true;
    }

    /**
     * Escolhe o cartao do jogo. Na primeira vez o cartao do jogo nasce como copia do cartao compartilhado (para nao perder o que ja estava salvo);
     * depois cada jogo usa o seu. Se a pasta nao estiver gravavel, usa o cartao compartilhado.
     */
    static File prepareCard(File dir, File shared) {
        try {
            if (dir == null || !(dir.isDirectory() || dir.mkdirs())) return shared;
            File c = cardFile(dir);
            if (!c.isFile() || c.length() != 128 * 1024) { if (!(shared.isFile() && shared.length() == 128 * 1024 && copy(shared, c))) { if (c.exists() && c.length() != 128 * 1024) c.delete(); } }
            return dir.canWrite() ? c : shared;
        } catch (Throwable t) { return shared; }
    }

    static Info info(File dir, int slot) { return infoFile(slotFile(dir, slot)); }

    static Info infoFile(File f) {
        if (!f.isFile()) return new Info(f, false, false, 0, 0);
        long[] o = new long[4]; int r;
        try { r = Native.stateInfo(f.getAbsolutePath(), o); } catch (Throwable t) { r = -1; }
        if (r != 0) return new Info(f, true, false, f.lastModified(), 0);
        return new Info(f, true, true, o[0] * 1000L, o[1]);
    }

    /** miniatura do slot ou null */
    static Bitmap thumb(File f) {
        try {
            long[] o = new long[4]; if (Native.stateInfo(f.getAbsolutePath(), o) != 0) return null;
            int w = (int) o[2], h = (int) o[3]; if (w <= 0 || h <= 0 || w > 1024 || h > 1024) return null;
            int[] px = new int[w * h]; if (Native.stateThumb(f.getAbsolutePath(), px) != w * h) return null;
            return Bitmap.createBitmap(px, w, h, Bitmap.Config.ARGB_8888);
        } catch (Throwable t) { return null; }
    }

    static boolean delete(File f) { boolean ok = !f.exists() || f.delete(); new File(f.getPath() + ".tmp").delete(); return ok; }

    /** mensagem curta para um codigo de erro do nucleo (o motivo detalhado vem de Native.lastError()) */
    static String errorText(int code) {
        String d; try { d = Native.lastError(); } catch (Throwable t) { d = null; }
        if (d != null && !d.isEmpty()) return d.substring(0, 1).toUpperCase(java.util.Locale.ROOT) + d.substring(1);
        return "Erro " + code;
    }
}
