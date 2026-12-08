package com.personal.ps1emu;

import android.content.ContentResolver;
import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Shader;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.LruCache;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Biblioteca de jogos: varre a pasta escolhida (SAF), descobre o serial de cada disco (SYSTEM.CNF, via nativo),
 * e busca/guarda a capa (repositorio xlenore/psx-covers, o mesmo usado pelo DuckStation; se nao houver, capa gerada).
 */
public class GameLibrary {
    /** Trava compartilhada com MainActivity: o leitor de CD nativo e unico; nunca ler serial e carregar disco ao mesmo tempo. */
    public static final Object LOCK = new Object();
    private static final String COVER_URL = "https://raw.githubusercontent.com/xlenore/psx-covers/main/covers/default/";
    private static final String LIBRETRO_URL = "https://thumbnails.libretro.com/Sony%20-%20PlayStation/Named_Boxarts/";
    private static final long MISS_TTL_MS = 3L * 24 * 3600 * 1000;   // nao insiste em capa inexistente por 3 dias

    public static final class Game {
        public final String id, fileName, title; public final Uri openUri; public final long size, modified;
        public volatile String serial; public volatile boolean resolved;
        /** .cue multi-faixa: o proprio .cue e um Uri por linha FILE (na ordem do .cue; null = arquivo nao encontrado na pasta). Null em jogos sem .cue. */
        public final Uri cueUri; public final Uri[] trackUris;
        Game(String id, String fileName, Uri openUri, long size, long modified) { this(id, fileName, openUri, size, modified, null, null); }
        Game(String id, String fileName, Uri openUri, long size, long modified, Uri cueUri, Uri[] trackUris) {
            this.id = id; this.fileName = fileName; this.openUri = openUri; this.size = size; this.modified = modified; this.title = prettyTitle(fileName);
            this.cueUri = cueUri; this.trackUris = trackUris;
        }
        String coverKey() { return serial != null ? serial : "n_" + fileName.replaceAll("[^A-Za-z0-9._-]", "_"); }
    }
    public interface Listener { void onChanged(); }

    private final Context ctx; private final Handler ui = new Handler(Looper.getMainLooper());
    private final ExecutorService probeEx = Executors.newSingleThreadExecutor(), netEx = Executors.newFixedThreadPool(3);
    private final SharedPreferences serials, misses; private final File coverDir;
    private final LruCache<String, Bitmap> mem;
    private final Set<String> pending = new HashSet<>();
    private volatile boolean cancelled; private volatile int generation;
    private Listener listener; private boolean notifyQueued;

    public GameLibrary(Context c) {
        ctx = c.getApplicationContext();
        serials = ctx.getSharedPreferences("serials", Context.MODE_PRIVATE); misses = ctx.getSharedPreferences("covermiss", Context.MODE_PRIVATE);
        coverDir = new File(ctx.getFilesDir(), "covers"); coverDir.mkdirs();
        // Se o app fechou (falha nativa) no meio da leitura do serial de um arquivo, esse arquivo e marcado como "sem serial" e nunca mais lido:
        // assim um arquivo de disco defeituoso nao derruba o app a cada abertura.
        String bad = serials.getString("__probing", null);
        if (bad != null) serials.edit().putString(bad, "").remove("__probing").commit();
        final int kb = (int) (Runtime.getRuntime().maxMemory() / 1024 / 8);
        mem = new LruCache<String, Bitmap>(kb) { @Override protected int sizeOf(String k, Bitmap b) { return b.getByteCount() / 1024; } };
    }
    public void setListener(Listener l) { listener = l; }

    // ------------------------------------------------------------------ varredura
    private static class Ent { String id, name, mime; long size, mod; }
    private static String ext(String n) { int i = n.lastIndexOf('.'); return i < 0 ? "" : n.substring(i + 1).toLowerCase(Locale.ROOT); }

    /** Lista os jogos da pasta (ate 3 niveis de subpastas). Retorna null se a pasta nao puder ser lida. */
    public List<Game> scan(Uri tree) {
        List<Game> out = new ArrayList<>();
        try { String root = DocumentsContract.getTreeDocumentId(tree); if (!walk(ctx.getContentResolver(), tree, root, 0, out)) return null; }
        catch (Exception e) { return null; }
        Collections.sort(out, new Comparator<Game>() { public int compare(Game a, Game b) { return a.title.compareToIgnoreCase(b.title); } });
        return out;
    }
    private boolean walk(ContentResolver cr, Uri tree, String dirId, int depth, List<Game> out) {
        Uri ch = DocumentsContract.buildChildDocumentsUriUsingTree(tree, dirId);
        List<Ent> files = new ArrayList<>(), dirs = new ArrayList<>(); Cursor c = null;
        try {
            c = cr.query(ch, new String[]{Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE, Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED}, null, null, null);
            if (c == null) return depth > 0;
            while (c.moveToNext()) { Ent e = new Ent(); e.id = c.getString(0); e.name = c.getString(1); e.mime = c.getString(2);
                e.size = c.isNull(3) ? 0 : c.getLong(3); e.mod = c.isNull(4) ? 0 : c.getLong(4);
                if (e.name == null) continue; if (Document.MIME_TYPE_DIR.equals(e.mime)) dirs.add(e); else files.add(e); }
        } catch (Exception ex) { return depth > 0; } finally { if (c != null) c.close(); }
        Map<String, Ent> byName = new HashMap<>(); for (Ent e : files) byName.put(e.name.toLowerCase(Locale.ROOT), e);
        Set<String> hidden = new HashSet<>();
        for (Ent e : files) if (ext(e.name).equals("cue")) {                       // .cue: mostra o .cue, esconde os .bin que ele cita
            List<String> bins = cueFiles(cr, DocumentsContract.buildDocumentUriUsingTree(tree, e.id));
            for (String b : bins) hidden.add(b.toLowerCase(Locale.ROOT));
            Ent data = bins.isEmpty() ? null : byName.get(bins.get(0).toLowerCase(Locale.ROOT));
            if (data != null) {
                Uri cueUri = DocumentsContract.buildDocumentUriUsingTree(tree, e.id);
                Uri[] tracks = new Uri[bins.size()];   // todas as faixas do .cue (musica em CD-DA); ausente = null (fica muda)
                for (int i = 0; i < tracks.length; i++) { Ent t = byName.get(bins.get(i).toLowerCase(Locale.ROOT)); tracks[i] = t == null ? null : DocumentsContract.buildDocumentUriUsingTree(tree, t.id); }
                out.add(new Game(e.id, e.name, DocumentsContract.buildDocumentUriUsingTree(tree, data.id), data.size, data.mod, cueUri, tracks));
            }
        }
        for (Ent e : files) { String x = ext(e.name);
            if ((x.equals("chd") || x.equals("iso") || x.equals("bin") || x.equals("img")) && !hidden.contains(e.name.toLowerCase(Locale.ROOT)) && !(x.equals("bin") && e.size == 524288))   // .bin de 512 KB = BIOS, nao e jogo
                out.add(new Game(e.id, e.name, DocumentsContract.buildDocumentUriUsingTree(tree, e.id), e.size, e.mod)); }
        if (depth < 3) for (Ent d : dirs) walk(cr, tree, d.id, depth + 1, out);
        return true;
    }
    private static final Pattern CUE_FILE = Pattern.compile("(?im)^\\s*FILE\\s+(?:\"([^\"]+)\"|(\\S+))");
    private static List<String> cueFiles(ContentResolver cr, Uri cue) {
        List<String> r = new ArrayList<>(); InputStream in = null;
        try { in = cr.openInputStream(cue); if (in == null) return r; byte[] b = new byte[16384]; int n = 0, k; while (n < b.length && (k = in.read(b, n, b.length - n)) > 0) n += k;
            Matcher m = CUE_FILE.matcher(new String(b, 0, n, "ISO-8859-1"));
            while (m.find()) { String f = m.group(1) != null ? m.group(1) : m.group(2); f = f.replace('\\', '/'); r.add(f.substring(f.lastIndexOf('/') + 1)); }
        } catch (Exception ignored) { } finally { try { if (in != null) in.close(); } catch (Exception ignored) { } }
        return r;
    }
    /** "Crash_Team_Racing_(USA).chd" -> "Crash Team Racing"; mantem "(Disc N)" */
    static String prettyTitle(String file) {
        String t = file; int i = t.lastIndexOf('.'); if (i > 0) t = t.substring(0, i);
        t = t.replace('_', ' ');
        Matcher m = Pattern.compile("\\s*[\\(\\[][^\\)\\]]*[\\)\\]]").matcher(t); StringBuffer sb = new StringBuffer();
        while (m.find()) { String g = m.group(); m.appendReplacement(sb, g.toLowerCase(Locale.ROOT).contains("disc") ? Matcher.quoteReplacement(g) : ""); }
        m.appendTail(sb); t = sb.toString().replaceAll("\\s+", " ").replaceAll("\\s+-\\s*$", "").trim();
        return t.isEmpty() ? file : t;
    }

    // ------------------------------------------------------------------ serial (em segundo plano)
    /** Descobre o serial de cada jogo (com cache em disco) e avisa a interface. Pare com stopProbing() antes de iniciar um jogo. */
    public void startProbing(final List<Game> games) {
        cancelled = false; final int gen = ++generation;
        try { probeEx.execute(new Runnable() { public void run() {
            ContentResolver cr = ctx.getContentResolver();
            for (Game g : games) {
                if (cancelled || gen != generation) return;
                if (g.resolved) continue;
                String key = g.id + "|" + g.size + "|" + g.modified; String s = serials.getString(key, null);
                if (s == null) {
                    ParcelFileDescriptor pfd = null; String found = null;
                    try { pfd = cr.openFileDescriptor(g.openUri, "r");
                        if (pfd != null) synchronized (LOCK) { if (cancelled || gen != generation) return; serials.edit().putString("__probing", key).commit(); found = Native.discSerial(pfd.getFd()); serials.edit().remove("__probing").commit(); }
                    } catch (Exception ignored) { } finally { try { if (pfd != null) pfd.close(); } catch (Exception ignored) { } }
                    s = found == null ? "" : found; serials.edit().putString(key, s).apply();
                }
                g.serial = s.isEmpty() ? null : s; g.resolved = true; changed();
            }
        } }); } catch (Throwable ignored) { }   // executor ja encerrado (app fechando)
    }
    /** Interrompe e ESPERA qualquer leitura de serial em andamento (necessario antes de carregar o disco do jogo). */
    public void stopProbing() { cancelled = true; synchronized (LOCK) { } }
    /** Encerra tudo (ao fechar o app): cancela e ESPERA a leitura em andamento e para as threads de capas. */
    public void shutdown() { cancelled = true; generation++; try { probeEx.shutdownNow(); netEx.shutdownNow(); } catch (Throwable ignored) { } synchronized (LOCK) { } }

    // ------------------------------------------------------------------ capas
    public Bitmap cached(Game g) { return mem.get(g.coverKey()); }
    /** Pede a capa (arquivo em cache, internet ou nada); avisa a interface quando chegar. So depois do serial resolvido. */
    public void request(final Game g) {
        if (!g.resolved) return; final String key = g.coverKey();
        synchronized (pending) { if (mem.get(key) != null || !pending.add(key)) return; }
        try { netEx.execute(new Runnable() { public void run() {
            Bitmap b = null; try { b = load(g, key); } catch (Throwable ignored) { }
            if (b != null) mem.put(key, b);
            synchronized (pending) { pending.remove(key); }
            if (b != null) changed();
        } }); } catch (Throwable ignored) { }
    }
    private Bitmap load(Game g, String key) {
        File f = new File(coverDir, key + ".jpg");
        if (!f.exists() || f.length() < 512) {
            long t = misses.getLong(key, 0);
            if (System.currentTimeMillis() - t < MISS_TTL_MS) return null;
            int r = 0;   // 0 = ainda nao tentou; -1 = sem conexao
            if (g.serial != null) r = download(COVER_URL + g.serial + ".jpg", f);
            if (!f.exists() && r != -1) { String nm = g.fileName; int i = nm.lastIndexOf('.'); if (i > 0) nm = nm.substring(0, i); nm = nm.replace('_', ' ').replaceAll("\\s+", " ").trim();
                try { r = download(LIBRETRO_URL + URLEncoder.encode(nm, "UTF-8").replace("+", "%20") + ".png", f); } catch (Exception ignored) { } }
            if (!f.exists()) { if (r != -1) misses.edit().putLong(key, System.currentTimeMillis()).apply(); return null; }   // sem internet (-1): tenta de novo depois
        }
        Bitmap b = decode(f, 420); if (b == null) f.delete(); return b;
    }
    /** @return codigo HTTP (200 ok, 404 inexistente) ou -1 se nao houve conexao */
    private static int download(String url, File dest) {
        HttpURLConnection c = null; File tmp = new File(dest.getPath() + ".tmp");
        try { c = (HttpURLConnection) new URL(url).openConnection(); c.setConnectTimeout(8000); c.setReadTimeout(15000); c.setInstanceFollowRedirects(true);
            int code = c.getResponseCode(); if (code != 200) return code;
            InputStream in = c.getInputStream(); OutputStream out = new FileOutputStream(tmp); byte[] b = new byte[16384]; int n; long total = 0;
            while ((n = in.read(b)) > 0) { out.write(b, 0, n); total += n; if (total > 8 * 1024 * 1024) break; }
            out.close(); in.close();
            BitmapFactory.Options o = new BitmapFactory.Options(); o.inJustDecodeBounds = true; BitmapFactory.decodeFile(tmp.getPath(), o);
            if (o.outWidth > 0 && total <= 8 * 1024 * 1024) { dest.delete(); tmp.renameTo(dest); return 200; }
            tmp.delete(); return 404;
        } catch (Exception e) { tmp.delete(); return -1; } finally { if (c != null) c.disconnect(); }
    }
    private static Bitmap decode(File f, int max) {
        BitmapFactory.Options o = new BitmapFactory.Options(); o.inJustDecodeBounds = true; BitmapFactory.decodeFile(f.getPath(), o);
        if (o.outWidth <= 0) return null; int s = 1; while (o.outWidth / (s * 2) >= max && o.outHeight / (s * 2) >= max) s *= 2;
        o = new BitmapFactory.Options(); o.inSampleSize = s; return BitmapFactory.decodeFile(f.getPath(), o);
    }
    private void changed() { synchronized (this) { if (notifyQueued) return; notifyQueued = true; }
        ui.postDelayed(new Runnable() { public void run() { synchronized (GameLibrary.this) { notifyQueued = false; } if (listener != null) listener.onChanged(); } }, 150); }

    // ------------------------------------------------------------------ capa gerada (sem arte disponivel)
    public static Bitmap placeholder(String title) {
        int S = 360; Bitmap bm = Bitmap.createBitmap(S, S, Bitmap.Config.ARGB_8888); Canvas c = new Canvas(bm);
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setShader(new LinearGradient(0, 0, 0, S, 0xFF343946, 0xFF15171D, Shader.TileMode.CLAMP)); c.drawRect(0, 0, S, S, p); p.setShader(null);
        p.setStyle(Paint.Style.STROKE); p.setColor(0x99FFFFFF); p.setStrokeWidth(3); c.drawRoundRect(new RectF(8, 8, S - 8, S - 8), 14, 14, p);
        float cx = S / 2f, cy = S * 0.40f;                                      // disco
        p.setStrokeWidth(3); p.setColor(0xB0FFFFFF); c.drawCircle(cx, cy, 98, p);
        p.setColor(0x60FFFFFF); c.drawCircle(cx, cy, 70, p); c.drawCircle(cx, cy, 30, p); p.setColor(0xB0FFFFFF); c.drawCircle(cx, cy, 14, p);
        p.setStrokeWidth(6); p.setColor(0x55FFFFFF); c.drawArc(new RectF(cx - 84, cy - 84, cx + 84, cy + 84), 200, 50, false, p); c.drawArc(new RectF(cx - 84, cy - 84, cx + 84, cy + 84), 20, 50, false, p);
        Paint tp = new Paint(Paint.ANTI_ALIAS_FLAG); tp.setColor(0xFFFFFFFF); tp.setTextSize(30); tp.setTextAlign(Paint.Align.CENTER); tp.setFakeBoldText(true);
        String[] words = title.split(" "); StringBuilder line = new StringBuilder(); float y = S * 0.76f; int lines = 0;
        for (int i = 0; i < words.length && lines < 3; i++) {
            String t = line.length() == 0 ? words[i] : line + " " + words[i];
            if (tp.measureText(t) > S - 40 && line.length() > 0) { c.drawText(line.toString(), cx, y, tp); y += 34; lines++; line.setLength(0); line.append(words[i]); } else { line.setLength(0); line.append(t); }
        }
        if (line.length() > 0 && lines < 3) c.drawText(line.toString(), cx, y, tp);
        return bm;
    }
}
