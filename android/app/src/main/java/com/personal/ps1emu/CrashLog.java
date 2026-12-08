package com.personal.ps1emu;

import android.content.Context;
import android.os.Build;

import java.io.File;
import java.io.FileOutputStream;
import java.io.FileInputStream;
import java.io.ByteArrayOutputStream;
import java.io.PrintWriter;
import java.io.StringWriter;

/**
 * Registro de falhas: grava a pilha de qualquer excecao nao tratada (Java) e le o relatorio de falha nativa (crash_native.txt,
 * gravado pelo tratador de sinais do codigo C++). Na abertura seguinte o app mostra o relatorio, que pode ser copiado e enviado.
 */
final class CrashLog {
    private CrashLog() {}
    private static File jfile(Context c) { return new File(c.getFilesDir(), "crash_java.txt"); }
    private static File nfile(Context c) { return new File(c.getFilesDir(), "crash_native.txt"); }

    /** Captura excecoes nao tratadas de qualquer thread. */
    static void install(final Context ctx) {
        final Context app = ctx.getApplicationContext(); final Thread.UncaughtExceptionHandler prev = Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler(new Thread.UncaughtExceptionHandler() {
            @Override public void uncaughtException(Thread t, Throwable e) {
                try { write(jfile(app), "CRASH JAVA na thread \"" + t.getName() + "\"\n" + stack(e)); } catch (Throwable ignored) { }
                if (prev != null) prev.uncaughtException(t, e);
            } });
    }
    /** Grava uma excecao capturada (ex.: erro na inicializacao). */
    static void save(Context ctx, Throwable e) { try { write(jfile(ctx.getApplicationContext()), "ERRO JAVA\n" + stack(e)); } catch (Throwable ignored) { } }

    /** Le e APAGA os relatorios pendentes; devolve null se o app nao fechou por falha na ultima vez. */
    static String takePending(Context ctx) {
        StringBuilder sb = new StringBuilder(); File[] fs = {jfile(ctx), nfile(ctx)};
        for (File f : fs) { try { if (f.exists()) { String t = read(f); if (t.length() > 0) sb.append(t).append('\n'); f.delete(); } } catch (Throwable ignored) { } }
        if (sb.length() == 0) return null;
        String head = "Aparelho: " + Build.MANUFACTURER + " " + Build.MODEL + " | Android " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ") | "
                + (Build.SUPPORTED_ABIS != null && Build.SUPPORTED_ABIS.length > 0 ? Build.SUPPORTED_ABIS[0] : "?") + "\n\n";
        String all = head + sb; return all.length() > 6000 ? all.substring(0, 6000) : all;
    }
    static String stack(Throwable e) { StringWriter sw = new StringWriter(); e.printStackTrace(new PrintWriter(sw)); return sw.toString(); }
    private static void write(File f, String txt) throws Exception { FileOutputStream o = new FileOutputStream(f); try { o.write(txt.getBytes("UTF-8")); o.getFD().sync(); } finally { o.close(); } }
    private static String read(File f) throws Exception {
        FileInputStream in = new FileInputStream(f); try { ByteArrayOutputStream b = new ByteArrayOutputStream(); byte[] buf = new byte[4096]; int n; while ((n = in.read(buf)) > 0) b.write(buf, 0, n); return b.toString("UTF-8"); } finally { in.close(); }
    }
}
