package com.personal.ps1emu;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.SharedPreferences;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.hardware.input.InputManager;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.DisplayCutout;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;
import java.io.File;

/** AuronSx1 (emulador de PS1): ao abrir pede a BIOS e a pasta dos jogos; os jogos aparecem numa biblioteca em grade de capas. */
public class MainActivity extends Activity implements LibraryView.Host {
    private static final int REQ_BIOS=1, REQ_FOLDER=2;
    private ParcelFileDescriptor biosFd, discFd; private volatile boolean audioRun; private Thread audioThr;
    private boolean biosOk=false, running=false, gameLoaded=false; private SharedPreferences sp;
    // controle fisico: com gamepad conectado os botoes da tela somem; tocar na tela os traz de volta ("padReveal"); apertar um botao do gamepad os esconde de novo
    private final PadVisibility padVis=new PadVisibility(); private InputManager inputMgr; private InputManager.InputDeviceListener devListener;
    private LibraryView library; private TouchControls touch; private GameView gameView; private SettingsView settings; private SaveStateView slots; private File stateDir; private String stateId="", stateName=""; private boolean stateAuto=false;
    // configuracoes por jogo (ver GameSettings): cfgScope = jogo cuja tela de configuracoes esta aberta (null = globais); curKey = jogo que esta na tela; applied = o que ja foi aplicado ao nucleo/telas
    private GameSettings.Store cfgStore; private GameSettings.Base cfgBase; private String cfgScope, curKey; private GameSettings.Snap applied; private StatsOverlay stats; private boolean pausedByLifecycle=false, drawerPaused=false; private MenuButton fab; private MenuDrawer drawer; private int insL,insT,insR,insB; private String recovery="", pendingReport=null; private GameLibrary lib; private java.util.List<GameLibrary.Game> current;
    @Override protected void onCreate(Bundle s){
        super.onCreate(s); CrashLog.install(this);
        try{ Native.initCrash(getFilesDir().getAbsolutePath()); }catch(Throwable ignored){}
        try{ init(); }catch(Throwable t){ CrashLog.save(this,t); showFatal(t); } }
    /** Etapa atual da inicializacao, gravada no disco ANTES de cada passo arriscado: se o app cair, na abertura seguinte sabemos onde. */
    private void setStage(String st){ try{ sp.edit().putString("stage",st).commit(); }catch(Throwable ignored){} }
    /** Se a abertura anterior terminou em falha confirmada, desfaz o que provavelmente a causou, em vez de repetir a falha para sempre. */
    private void recoverFrom(String st){
        if(st==null||st.equals("ok")||pendingReport==null) return;   // sem relatorio de falha: foi so um fechamento normal/forcado
        // So descarta cartao/BIOS/pasta quando a falha foi NATIVA (arquivo de disco/BIOS/cartao corrompido). Uma excecao Java (ex.: erro de layout da tela)
        // acontece depois do passo ter terminado e nao tem relacao com o arquivo: apagar a escolha do usuario so o obrigaria a escolher de novo, sem resolver nada.
        if(!pendingReport.contains("CRASH NATIVO")){ recovery="O app fechou inesperadamente (erro de interface, nao do arquivo). Suas escolhas de BIOS e pasta foram mantidas."; return; }
        if(st.equals("memcard")){ File f=new File(getFilesDir(),"memcard1.mcr"), bad=new File(getFilesDir(),"memcard1.bad"); if(f.exists()){ bad.delete(); f.renameTo(bad); } recovery="O app fechou ao carregar o cartao de memoria. Foi criado um cartao novo (o antigo ficou salvo como memcard1.bad)."; }
        else if(st.equals("bios")){ sp.edit().remove("bios").commit(); recovery="O app fechou ao carregar a BIOS. Selecione a BIOS novamente."; }
        else if(st.equals("folder")){ sp.edit().remove("folder").commit(); recovery="O app fechou ao ler a pasta de jogos. Selecione a pasta novamente."; }
        else recovery="O app fechou ao abrir. Se repetir, envie o relatorio.";
    }
    private void showFatal(Throwable t){
        String txt="Erro ao iniciar o emulador:\n\n"+CrashLog.stack(t);
        LinearLayout l=new LinearLayout(this); l.setOrientation(LinearLayout.VERTICAL); l.setBackgroundColor(0xFF0E0F13); l.setPadding(32,64,32,32);
        final TextView tv=new TextView(this); tv.setTextColor(0xFFFFFFFF); tv.setTextSize(12); tv.setTypeface(android.graphics.Typeface.MONOSPACE); tv.setText(txt);
        android.widget.ScrollView sv=new android.widget.ScrollView(this); sv.addView(tv); l.addView(sv,new LinearLayout.LayoutParams(-1,0,1f));
        Button b=new Button(this); b.setText("Copiar relatorio"); b.setOnClickListener(new View.OnClickListener(){ public void onClick(View v){ copyText(tv.getText().toString()); } }); l.addView(b);
        setContentView(l); }
    private void copyText(String t){ try{ android.content.ClipboardManager cm=(android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE); cm.setPrimaryClip(android.content.ClipData.newPlainText("relatorio",t)); Toast.makeText(this,"Relatorio copiado",Toast.LENGTH_SHORT).show(); }catch(Throwable ignored){} }
    /** Mostra o relatorio da falha da ultima vez (com botao copiar). */
    private void showPreviousCrash(){
        if(pendingReport==null) return; final String rep=(recovery.isEmpty()?"":recovery+"\n\n")+pendingReport;
        TextView tv=new TextView(this); tv.setTextSize(11); tv.setTypeface(android.graphics.Typeface.MONOSPACE); tv.setText(rep); tv.setPadding(40,20,40,20); tv.setTextIsSelectable(true);
        android.widget.ScrollView sv=new android.widget.ScrollView(this); sv.addView(tv);
        new AlertDialog.Builder(this).setTitle("O app fechou inesperadamente").setView(sv)
            .setPositiveButton("Copiar relatorio",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface d,int w){ copyText(rep); hideBars(); } })
            .setNegativeButton("Fechar",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface d,int w){ hideBars(); } }).show(); }
    private void init(){
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if(Build.VERSION.SDK_INT>=28){ WindowManager.LayoutParams wl=getWindow().getAttributes(); wl.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES; getWindow().setAttributes(wl); }   // usa a tela toda (inclusive ao redor do entalhe); as margens seguras vem por setInsets
        hideBars();
        sp=getSharedPreferences("p",MODE_PRIVATE); padVis.setAutoHide(sp.getBoolean("autohide",true)); padVis.setConnected(anyGamepad()); pendingReport=CrashLog.takePending(this); recoverFrom(sp.getString("stage",null)); setStage("ui");
        final SharedPreferences gp=getSharedPreferences("gamecfg",MODE_PRIVATE);
        cfgStore=new GameSettings.Store(){
            public boolean has(String k){ return gp.contains(k); }
            public int get(String k,int d){ try{ return gp.getInt(k,d); }catch(Throwable t){ return d; } }
            public void put(String k,int v){ gp.edit().putInt(k,v).apply(); }
            public void remove(String k){ gp.edit().remove(k).apply(); }
            public java.util.Set<String> keys(){ return gp.getAll().keySet(); } };
        cfgBase=new GameSettings.Base(){
            public boolean getBool(String k,boolean d){ try{ return sp.getBoolean(k,d); }catch(Throwable t){ return d; } }
            public int getInt(String k,int d){ try{ return sp.getInt(k,d); }catch(Throwable t){ return d; } } };
        lib=new GameLibrary(this); Native.setFastBoot(sp.getBoolean("fastboot",false)); Native.setRenderThreads(SettingsView.THR_VAL[thrIndex()]); Native.setResolution(SettingsView.RES_S2[resIndex()]);
        FrameLayout root=new FrameLayout(this); gameView=new GameView(this); gameView.setAspect(aspIndex()); gameView.setWidescreen(sp.getBoolean("widescreen",false)); root.addView(gameView); touch=new TouchControls(this); touch.setOnModeChange(new TouchControls.OnModeChange(){ @Override public void onModeChange(boolean a){ sp.edit().putBoolean("analog",a).apply(); } }); Pad.setRightStickDisabled(sp.getBoolean("norstick",false)); Pad.setAnalogReal(sp.getBoolean("analogreal",false)); Pad.setDeadzone(SettingsView.DZ_VAL[dzIndex()]); touch.setAnalog(sp.getBoolean("analog",false));
        touch.setLayout(PadLayout.parse(sp.getString("padlayout",null)));   // posicao/tamanho dos botoes escolhidos pelo usuario (padrao se nunca editou ou se o texto estiver estragado)
        touch.setOnLayoutEvent(new TouchControls.OnLayoutEvent(){ @Override public void onLayoutChange(String t){ try{ sp.edit().putString("padlayout",t).apply(); }catch(Throwable ignored){} } @Override public void onEditDone(){ endLayoutEdit(); } });
        root.addView(touch);
        stats=new StatsOverlay(this); stats.setMask(sp.getInt("osd",0)); root.addView(stats); applied=GameSettings.global(cfgBase); Native.setSpeed(applied.speed);   // o que o codigo acima acabou de aplicar (a velocidade tambem)   // acima dos controles, nao captura toques
        library=new LibraryView(this,lib,this); root.addView(library);
        settings=new SettingsView(this,new SettingsView.Listener(){
            @Override public void onFastBoot(boolean on){ chg(GameSettings.FASTBOOT,on?1:0); }
            @Override public void onResolution(int idx){ if(idx<0||idx>=SettingsView.RES_S2.length)idx=0; chg(GameSettings.RESOLUTION,idx); }
            @Override public void onThreads(int idx){ if(idx<0||idx>=SettingsView.THR_VAL.length)idx=0; chg(GameSettings.THREADS,idx); }
            @Override public void onAspect(int idx){ if(idx<0||idx>2)idx=0; chg(GameSettings.ASPECT,idx); }
            @Override public void onWidescreen(boolean on){ chg(GameSettings.WIDESCREEN,on?1:0); }
            @Override public void onAutoHide(boolean on){ sp.edit().putBoolean("autohide",on).apply(); padVis.setAutoHide(on); padVis.setConnected(anyGamepad()); applyControls(); }   // ajuste do aparelho: sempre global
            @Override public void onAnalogReal(boolean on){ chg(GameSettings.ANALOG_REAL,on?1:0); }
            @Override public void onDeadzone(int idx){ if(idx<0||idx>=SettingsView.DZ_VAL.length)idx=1; chg(GameSettings.DEADZONE,idx); }
            @Override public void onNoRightStick(boolean off){ chg(GameSettings.NO_RSTICK,off?1:0); }
            @Override public void onOsd(int mask){ chg(GameSettings.OSD,mask&StatsOverlay.ALL); }
            @Override public void onSpeed(int pct){ chg(GameSettings.SPEED,GameSettings.clampSpeed(pct,GameSettings.SPEED_DEF)); }
            @Override public void onResetGame(){ resetGameSettings(); }
            @Override public void onEditLayout(){ startLayoutEdit(); }
            @Override public void onResetLayout(){ touch.setLayout(new PadLayout()); sp.edit().remove("padlayout").apply(); Toast.makeText(MainActivity.this,"Bot\u00f5es restaurados ao padr\u00e3o.",Toast.LENGTH_SHORT).show(); }
            @Override public void onClose(){ closeSettings(); } });
        settings.setVisibility(View.GONE); root.addView(settings);
        slots=new SaveStateView(this,new SaveStateView.Listener(){
            @Override public void onSave(int slot,boolean occupied){ if(occupied)confirmOverwrite(slot); else doSaveState(slot); }
            @Override public void onLoad(int slot){ doLoadState(slot); }
            @Override public void onDelete(int slot){ confirmDelete(slot); }
            @Override public void onClose(){ closeSlots(); } });
        slots.setVisibility(View.GONE); root.addView(slots);
        // botao hamburguer flutuante (so durante o jogo) e a gaveta do menu, acima de tudo
        fab=new MenuButton(this); fab.setOnClickListener(new View.OnClickListener(){ @Override public void onClick(View v){ openMenu(); } }); fab.setVisibility(View.GONE);
        root.addView(fab,new FrameLayout.LayoutParams(dp(40),dp(40),android.view.Gravity.TOP|android.view.Gravity.CENTER_HORIZONTAL));
        drawer=new MenuDrawer(this,new MenuDrawer.Listener(){
            @Override public void onLibrary(){ drawerPaused=false; openLibrary(); updateFab(); hideBars(); }
            @Override public void onBios(){ startBios(); }
            @Override public void onSaveState(){ openSlots(SaveStateView.SAVE); }   // o jogo continua pausado (drawerPaused) ate fechar a tela dos slots
            @Override public void onLoadState(){ openSlots(SaveStateView.LOAD); }
            @Override public void onRestart(){ restartGame(); }
            @Override public void onSettings(){ openCurrentSettings(); }   // no jogo: configuracoes DESTE jogo. O jogo continua pausado (drawerPaused) ate fechar as configuracoes
            @Override public void onExit(){ finish(); }
            @Override public void onDismiss(){ resumeFromDrawer(); } });
        root.addView(drawer,new FrameLayout.LayoutParams(-1,-1));
        root.setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener(){ @Override public WindowInsets onApplyWindowInsets(View v,WindowInsets in){
            // margens "estaveis" (barras do sistema, mesmo ocultas) + recorte da camera: o layout nao pula quando a barra aparece por um instante
            int l=in.getStableInsetLeft(), t=in.getStableInsetTop(), r=in.getStableInsetRight(), b=in.getStableInsetBottom();
            if(Build.VERSION.SDK_INT>=28){ DisplayCutout dc=in.getDisplayCutout(); if(dc!=null){ l=Math.max(l,dc.getSafeInsetLeft()); t=Math.max(t,dc.getSafeInsetTop()); r=Math.max(r,dc.getSafeInsetRight()); b=Math.max(b,dc.getSafeInsetBottom()); } }
            applyInsets(l,t,r,b); return in; } });
        setContentView(root); root.requestApplyInsets(); setLibraryVisible(true);
        setStage("memcard"); Native.setMemcard(new File(getFilesDir(),"memcard1.mcr").getAbsolutePath());
        String b=sp.getString("bios",null);
        if(b!=null&&openBios(Uri.parse(b))) afterBios(); else { library.showSetupBios(recovery); setStage("ok"); }
        root.post(new Runnable(){ public void run(){ showPreviousCrash(); } }); }
    private int dp(float v){ return (int)(v*getResources().getDisplayMetrics().density+.5f); }
    private void applyInsets(int l,int t,int r,int b){ insL=l; insT=t; insR=r; insB=b; drawer.setInsets(l,t,r,b); FrameLayout.LayoutParams fl=(FrameLayout.LayoutParams)fab.getLayoutParams(); fl.topMargin=t+dp(6); fab.setLayoutParams(fl); library.setInsets(l,t,r,b); settings.setInsets(l,t,r,b); slots.setInsets(l,t,r,b); touch.setInsets(l,t,r,b); gameView.setTopInset(t); stats.setInsets(l,t,r,b); }
    private void hideBars(){ getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN|View.SYSTEM_UI_FLAG_HIDE_NAVIGATION|View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY|View.SYSTEM_UI_FLAG_LAYOUT_STABLE|View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION); }
    /** engrenagem da biblioteca: configuracoes GLOBAIS (valem para todos os jogos que nao personalizaram o ajuste) */
    @Override public void openSettings(){ showSettings(null,null); }
    /** segurar um jogo na biblioteca: configuracoes so dele */
    @Override public void gameSettings(GameLibrary.Game g){
        if(settings.getVisibility()==View.VISIBLE) return;
        showSettings(GameSettings.keyFor(cfgStore,g.serial,null,g.fileName),g.title); }
    /** menu do jogo: configuracoes do jogo que esta na tela (BIOS sem disco: globais) */
    private void openCurrentSettings(){ if(gameLoaded&&!libraryVisible()&&curKey!=null) showSettings(curKey,stateName.isEmpty()?"Jogo":stateName); else showSettings(null,null); }
    private void showSettings(String scope,String title){
        cfgScope=scope; settings.setScope(scope==null?null:(title==null||title.isEmpty()?"Jogo":title)); fillSettings(GameSettings.effective(cfgBase,cfgStore,scope));
        if(scope!=null) settings.setOverridden(GameSettings.overridden(cfgStore,scope));
        settings.setAutoHide(padVis.autoHide()); settings.setVisibility(View.VISIBLE); updateFab(); }
    private void fillSettings(GameSettings.Snap v){ settings.setFastBoot(v.fastboot); settings.setResolution(v.resolution); settings.setThreads(v.threads); settings.setAspect(v.aspect); settings.setWidescreen(v.widescreen); settings.setOsd(v.osd); settings.setNoRightStick(v.noRightStick); settings.setAnalogReal(v.analogReal); settings.setDeadzone(v.deadzone); settings.setSpeed(v.speed); }
    /** grava a mudanca (global ou so do jogo da tela aberta) e aplica o que vale agora */
    private void chg(String key,int v){
        if(cfgScope!=null){ GameSettings.set(cfgStore,cfgScope,key,v); settings.setOverridden(GameSettings.overridden(cfgStore,cfgScope)); }
        else { SharedPreferences.Editor ed=sp.edit(); if(key.equals(GameSettings.FASTBOOT)||key.equals(GameSettings.WIDESCREEN)||key.equals(GameSettings.NO_RSTICK)||key.equals(GameSettings.ANALOG_REAL)) ed.putBoolean(key,v!=0); else ed.putInt(key,v); ed.apply(); }
        reapply(); }
    private void resetGameSettings(){
        if(cfgScope==null) return; GameSettings.reset(cfgStore,cfgScope);
        fillSettings(GameSettings.effective(cfgBase,cfgStore,cfgScope)); settings.setOverridden(GameSettings.overridden(cfgStore,cfgScope)); reapply();
        Toast.makeText(this,"Este jogo voltou a usar as configurações globais",Toast.LENGTH_SHORT).show(); }
    /** aplica ao nucleo e as telas o que vale para o que esta na tela agora (o jogo aberto, ou as globais): so o que mudou */
    private void reapply(){ applySnap(GameSettings.effective(cfgBase,cfgStore,gameLoaded?curKey:null)); }
    private void applySnap(GameSettings.Snap v){
        GameSettings.Snap a=applied;
        if(a==null||a.fastboot!=v.fastboot) Native.setFastBoot(v.fastboot);
        if(a==null||a.resolution!=v.resolution) Native.setResolution(SettingsView.RES_S2[v.resolution]);
        if(a==null||a.threads!=v.threads) Native.setRenderThreads(SettingsView.THR_VAL[v.threads]);
        if(a==null||a.aspect!=v.aspect) gameView.setAspect(v.aspect);
        if(a==null||a.widescreen!=v.widescreen) gameView.setWidescreen(v.widescreen);
        if(a==null||a.osd!=v.osd) stats.setMask(v.osd);
        if(a==null||a.noRightStick!=v.noRightStick) Pad.setRightStickDisabled(v.noRightStick);
        if(a==null||a.analogReal!=v.analogReal) Pad.setAnalogReal(v.analogReal);
        if(a==null||a.deadzone!=v.deadzone) Pad.setDeadzone(SettingsView.DZ_VAL[v.deadzone]);
        if(a==null||a.speed!=v.speed) Native.setSpeed(v.speed);
        applied=v.copy(); }
    private int aspIndex(){ int i=sp.getInt("aspect",0); return i<0||i>2?0:i; }
    private int thrIndex(){ int i=sp.getInt("rthreads",0); return i<0||i>=SettingsView.THR_VAL.length?0:i; }
    private int dzIndex(){ int i=sp.getInt("deadzone",1); return i<0||i>=SettingsView.DZ_VAL.length?1:i; }
    private int resIndex(){ int i=sp.getInt("resolution",0); return i<0||i>=SettingsView.RES_S2.length?0:i; }
    private void closeSettings(){ settings.setVisibility(View.GONE); cfgScope=null; resumeFromDrawer(); updateFab(); }
    // ---- save states: 10 slots por jogo, cada jogo na sua pasta (ver SaveStates) ----
    /** define a pasta de estados do jogo que acabou de abrir (e a cria) */
    private void setupStates(String serial,String title,boolean disc){
        stateId=SaveStates.gameId(serial,title); stateName=title==null?"":title; stateDir=SaveStates.gameDir(this,serial,title); stateAuto=disc;
        try{ stateDir.mkdirs(); }catch(Throwable ignored){}
        // cada jogo usa o seu cartao de memoria (na pasta dele); a BIOS sem disco usa o cartao compartilhado
        File shared=new File(getFilesDir(),"memcard1.mcr");
        File card=disc?SaveStates.prepareCard(stateDir,shared):shared;
        try{ Native.switchMemcard(card.getAbsolutePath()); }catch(Throwable ignored){} }
    // ---- continuar de onde parou: estado automatico (resume.state) gravado ao sair do jogo e oferecido ao abri-lo ----
    /** grava o estado automatico do jogo que esta na tela. Chamar com a emulacao PARADA. So vale para disco (nao para a BIOS sem disco). */
    private void autoSave(){
        if(!gameLoaded||!stateAuto||stateDir==null||libraryVisible()||running) return;
        try{ stateDir.mkdirs(); Native.saveState(SaveStates.resumeFile(stateDir).getAbsolutePath(),stateId); }catch(Throwable ignored){} }
    /** o jogo acabou de ser aberto: se ha estado automatico valido pergunta (Carregar estado / Inicio limpo / Apagar estado), senao inicia limpo */
    private void offerResume(final GameLibrary.Game g){
        final File rs=SaveStates.resumeFile(stateDir); final SaveStates.Info in=SaveStates.infoFile(rs);
        if(!in.exists||!in.valid){ if(in.exists) SaveStates.delete(rs); beginGame(false); return; }
        float d=getResources().getDisplayMetrics().density;
        LinearLayout box=new LinearLayout(this); box.setOrientation(LinearLayout.VERTICAL); box.setPadding((int)(20*d),(int)(8*d),(int)(20*d),0);
        TextView msg=new TextView(this); msg.setTextSize(15); msg.setTextColor(0xFFDDDDDD);
        String when=java.text.DateFormat.getDateTimeInstance(java.text.DateFormat.MEDIUM,java.text.DateFormat.SHORT).format(new java.util.Date(in.timeMs));
        msg.setText("Deseja carregar o salvamento automático criado em "+when+"?"); box.addView(msg);
        android.graphics.Bitmap bm=SaveStates.thumb(rs);
        if(bm!=null){ android.widget.ImageView iv=new android.widget.ImageView(this); iv.setImageBitmap(bm); iv.setAdjustViewBounds(true); iv.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams((int)(260*d),(int)(195*d)); lp.topMargin=(int)(12*d); lp.gravity=android.view.Gravity.CENTER_HORIZONTAL; box.addView(iv,lp); }
        final boolean[] chosen={false};
        AlertDialog dlg=new AlertDialog.Builder(this,android.R.style.Theme_DeviceDefault_Dialog_Alert).setTitle(g.title==null?"Continuar de onde parou":g.title).setView(box)
            .setPositiveButton("Carregar estado",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface x,int w){ chosen[0]=true; beginGame(true); } })
            .setNegativeButton("Início limpo",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface x,int w){ chosen[0]=true; beginGame(false); } })
            .setNeutralButton("Apagar estado",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface x,int w){ chosen[0]=true; SaveStates.delete(rs); Toast.makeText(MainActivity.this,"Estado automático apagado",Toast.LENGTH_SHORT).show(); beginGame(false); } })
            .create();
        dlg.setOnCancelListener(new DialogInterface.OnCancelListener(){ public void onCancel(DialogInterface x){ if(!chosen[0]) cancelOpen(); } });   // toque fora / Voltar: nao abre o jogo
        dlg.show(); }
    /** desistiu de abrir o jogo: volta para a biblioteca */
    private void cancelOpen(){ gameLoaded=false; curKey=null; reapply(); setLibraryVisible(true); if(current!=null){ library.setGames(current); lib.startProbing(current); } hideBars(); }
    /** inicia o jogo ja aberto: carregando o estado automatico (se falhar, avisa e faz inicio limpo) ou do zero */
    private void beginGame(boolean load){
        boolean ok=false;
        if(load&&stateDir!=null){ int r; try{ r=Native.loadState(SaveStates.resumeFile(stateDir).getAbsolutePath(),stateId); }catch(Throwable t){ r=-1; }
            ok=r==0; if(!ok) Toast.makeText(this,"Não foi possível carregar o estado: "+SaveStates.errorText(r)+". Iniciando do zero.",Toast.LENGTH_LONG).show(); }
        gameLoaded=true; setLibraryVisible(false); startGame(!ok); hideBars(); }
    private boolean slotsVisible(){ return slots!=null&&slots.getVisibility()==View.VISIBLE; }
    private void openSlots(int mode){
        if(!gameLoaded||libraryVisible()||stateDir==null){ Toast.makeText(this,"Abra um jogo primeiro.",Toast.LENGTH_SHORT).show(); drawerPaused=false; return; }
        slots.show(mode,stateDir,stateName); slots.setVisibility(View.VISIBLE); updateFab(); hideBars(); }
    private void closeSlots(){ slots.setVisibility(View.GONE); slots.release(); resumeFromDrawer(); updateFab(); }
    private AlertDialog.Builder dialog(String title,String msg){ return new AlertDialog.Builder(this,android.R.style.Theme_DeviceDefault_Dialog_Alert).setTitle(title).setMessage(msg); }
    private void confirmOverwrite(final int slot){ dialog("Sobrescrever o Slot "+slot+"?","O estado salvo neste slot será substituído.")
        .setPositiveButton("Sobrescrever",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface d,int w){ doSaveState(slot); hideBars(); } })
        .setNegativeButton("Cancelar",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface d,int w){ hideBars(); } }).show(); }
    private void confirmDelete(final int slot){ dialog("Apagar o Slot "+slot+"?","Este estado salvo será removido.")
        .setPositiveButton("Apagar",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface d,int w){ SaveStates.delete(SaveStates.slotFile(stateDir,slot)); slots.refresh(); hideBars(); } })
        .setNegativeButton("Cancelar",new DialogInterface.OnClickListener(){ public void onClick(DialogInterface d,int w){ hideBars(); } }).show(); }
    private void doSaveState(int slot){
        if(stateDir==null)return; try{ stateDir.mkdirs(); }catch(Throwable ignored){}
        int r; try{ r=Native.saveState(SaveStates.slotFile(stateDir,slot).getAbsolutePath(),stateId); }catch(Throwable t){ r=-1; }
        if(r==0){ Toast.makeText(this,"Estado salvo no Slot "+slot,Toast.LENGTH_SHORT).show(); closeSlots(); hideBars(); }
        else { Toast.makeText(this,"Não foi possível salvar: "+SaveStates.errorText(r),Toast.LENGTH_LONG).show(); slots.refresh(); } }
    private void doLoadState(int slot){
        if(stateDir==null)return;
        int r; try{ r=Native.loadState(SaveStates.slotFile(stateDir,slot).getAbsolutePath(),stateId); }catch(Throwable t){ r=-1; }
        if(r==0){ Toast.makeText(this,"Estado do Slot "+slot+" carregado",Toast.LENGTH_SHORT).show(); closeSlots(); hideBars(); }
        else Toast.makeText(this,"Não foi possível carregar: "+SaveStates.errorText(r),Toast.LENGTH_LONG).show(); }
    private boolean libraryVisible(){ return library.getVisibility()==View.VISIBLE||editHidLib; }
    // ---- editar posicao/tamanho dos botoes da tela (v37) ----
    private boolean editingLayout=false, editHidLib=false;
    /** esconde as configuracoes (e a biblioteca, se estiver na frente) e liga a edicao dos botoes; o jogo continua pausado; ao concluir volta para as configuracoes */
    private void startLayoutEdit(){
        if(editingLayout)return; editingLayout=true;
        if(library.getVisibility()==View.VISIBLE){ editHidLib=true; library.setVisibility(View.GONE); }   // libraryVisible() continua verdadeiro: o resto do app o trata como biblioteca aberta
        settings.setVisibility(View.GONE); Pad.setTouch(0); Pad.setHw(0);
        touch.setEditMode(true); applyControls(); updateFab(); hideBars(); }
    private void endLayoutEdit(){
        if(!editingLayout)return; editingLayout=false; touch.setEditMode(false);
        if(editHidLib){ editHidLib=false; library.setVisibility(View.VISIBLE); }
        settings.setVisibility(View.VISIBLE); applyControls(); updateFab(); hideBars(); }
    private void setLibraryVisible(boolean v){ library.setVisibility(v?View.VISIBLE:View.GONE); padVis.resetReveal(); applyControls(); if(stats!=null)stats.setActive(!v); if(v){ Pad.setTouch(0); Pad.setHw(0); } updateFab(); }
    // ---- seletores de arquivo/pasta ----
    @Override public void pickBios(){ Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT); i.addCategory(Intent.CATEGORY_OPENABLE); i.setType("*/*");
        i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION); startActivityForResult(i,REQ_BIOS); }
    @Override public void pickFolder(){ Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION|Intent.FLAG_GRANT_PREFIX_URI_PERMISSION); startActivityForResult(i,REQ_FOLDER); }
    @Override protected void onActivityResult(int rq,int rs,Intent d){ super.onActivityResult(rq,rs,d);
        if(rs!=RESULT_OK||d==null||d.getData()==null) return;            // cancelou: a tela atual continua
        Uri u=d.getData(); try{ getContentResolver().takePersistableUriPermission(u,Intent.FLAG_GRANT_READ_URI_PERMISSION); }catch(Exception ignored){}
        if(rq==REQ_BIOS){ lib.stopProbing(); Native.stop(); running=false;
            if(openBios(u)){ sp.edit().putString("bios",u.toString()).apply(); gameLoaded=false; setLibraryVisible(true); afterBios(); }
            else { setLibraryVisible(true); library.showSetupBios("BIOS invalida: "+Native.lastError()+"."); } }
        else if(rq==REQ_FOLDER){ lib.stopProbing(); Native.stop(); running=false; sp.edit().putString("folder",u.toString()).apply(); setLibraryVisible(true);
            if(biosOk) loadFolder(u); else library.showSetupBios(""); } }
    private boolean openBios(Uri u){ setStage("bios"); try{ if(biosFd!=null)biosFd.close(); biosFd=getContentResolver().openFileDescriptor(u,"r"); if(biosFd==null){ setStage("ok"); return false; }
            biosOk=Native.initBios(biosFd.getFd())==0; if(!biosOk) setStage("ok"); return biosOk; }catch(Exception e){ setStage("ok"); return false; } }
    /** abre o jogo: com .cue multi-faixa carrega todas as faixas (musica CD-DA); se falhar, cai no modo antigo (so a faixa de dados) */
    private boolean openDisc(GameLibrary.Game g){
        if(g.cueUri!=null&&g.trackUris!=null&&g.trackUris.length>0&&openCue(g)) return true;
        return openDisc(g.openUri); }
    private boolean openCue(GameLibrary.Game g){
        java.util.List<ParcelFileDescriptor> pf=new java.util.ArrayList<>();
        try{
            java.io.InputStream in=getContentResolver().openInputStream(g.cueUri); if(in==null) return false;
            byte[] b=new byte[65536]; int n=0,k; try{ while(n<b.length&&(k=in.read(b,n,b.length-n))>0) n+=k; } finally { in.close(); }
            String text=new String(b,0,n,"ISO-8859-1");
            int[] fds=new int[g.trackUris.length];
            for(int i=0;i<fds.length;i++){ fds[i]=-1; if(g.trackUris[i]==null) continue;
                try{ ParcelFileDescriptor d=getContentResolver().openFileDescriptor(g.trackUris[i],"r"); if(d!=null){ pf.add(d); fds[i]=d.getFd(); } }catch(Exception ignored){} }
            if(discFd!=null){ try{ discFd.close(); }catch(Exception ignored){} discFd=null; }
            synchronized(GameLibrary.LOCK){ return Native.loadCue(text,fds)==0; }
        }catch(Throwable t){ return false;
        }finally{ for(ParcelFileDescriptor d:pf){ try{ d.close(); }catch(Exception ignored){} } } }   // o nucleo ja duplicou os descritores
    private boolean openDisc(Uri u){ try{ if(discFd!=null)discFd.close(); discFd=getContentResolver().openFileDescriptor(u,"r"); if(discFd==null)return false;
            synchronized(GameLibrary.LOCK){ return Native.loadDisc(discFd.getFd())==0; } }catch(Exception e){ return false; } }
    // ---- biblioteca ----
    private void afterBios(){ String f=sp.getString("folder",null); if(f!=null) loadFolder(Uri.parse(f)); else { library.showSetupFolder(recovery); setStage("ok"); } }
    private void loadFolder(final Uri tree){ setStage("folder"); library.showLoading();
        new Thread(new Runnable(){ public void run(){ final java.util.List<GameLibrary.Game> g=lib.scan(tree);
            runOnUiThread(new Runnable(){ public void run(){
                if(isFinishing()||isDestroyed()) return;
                if(g==null){ sp.edit().remove("folder").apply(); current=null; library.showSetupFolder("Nao foi possivel ler a pasta. Selecione de novo."); }
                else { current=g; library.setGames(g); lib.startProbing(g); }
                setStage("ok"); } }); } },"scan").start(); }
    @Override public void rescan(){ String f=sp.getString("folder",null); if(f!=null) loadFolder(Uri.parse(f)); else library.showSetupFolder(""); }
    /** reabre a biblioteca (a partir do menu do jogo) sem reler a pasta */
    private void openLibrary(){ Native.stop(); running=false; autoSave(); setLibraryVisible(true);
        if(!biosOk) library.showSetupBios(""); else if(current!=null){ library.setGames(current); lib.startProbing(current); setStage("ok"); } else afterBios(); }
    @Override public void play(GameLibrary.Game g){
        lib.stopProbing(); Native.stop(); running=false;
        if(openDisc(g)){ String ser=null; synchronized(GameLibrary.LOCK){ try{ ser=Native.currentSerial(); }catch(Throwable ignored){} } if(ser==null)ser=g.serial;
            gameLoaded=false; setupStates(ser,g.title,true);
            curKey=GameSettings.keyFor(cfgStore,ser,g.serial,g.fileName); applySnap(GameSettings.effective(cfgBase,cfgStore,curKey));   // configuracoes deste jogo (ou as globais)
            offerResume(g); }
        else { gameLoaded=false; Toast.makeText(this,"Disco invalido: "+Native.lastError(),Toast.LENGTH_LONG).show(); lib.startProbing(current!=null?current:new java.util.ArrayList<GameLibrary.Game>()); } }
    private void startGame(boolean reset){ Native.start(reset); running=true; startAudio(); }
    private void startAudio(){ if(audioRun&&audioThr!=null&&audioThr.isAlive())return;
        try{
            final int rate=44100; final int min=AudioTrack.getMinBufferSize(rate,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT);
            // buffer de ~93 ms (4096 quadros): absorve pequenas variacoes de tempo da emulacao sem estalar
            final AudioTrack at=new AudioTrack(AudioManager.STREAM_MUSIC,rate,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT,Math.max(min,4096*4),AudioTrack.MODE_STREAM);
            audioRun=true; at.play();
            audioThr=new Thread(new Runnable(){ public void run(){ android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO);
                try{ short[] buf=new short[2*512]; while(audioRun){ int n=Native.audio(buf,512); if(n>0)at.write(buf,0,n*2); } }catch(Throwable ignored){}
                finally{ try{ at.stop(); }catch(Throwable ignored){} try{ at.release(); }catch(Throwable ignored){} } } },"audio"); audioThr.start();
        }catch(Throwable t){ audioRun=false; }   // sem audio e melhor do que fechar o app
    }
    // ---- menu lateral (hamburguer) ----
    /** o botao hamburguer so aparece com o jogo na tela: nao na biblioteca (la ele esta na barra), nem sobre as configuracoes ou a gaveta aberta */
    private void updateFab(){ if(fab==null||drawer==null||settings==null||library==null)return; boolean show=!libraryVisible()&&!editingLayout&&settings.getVisibility()!=View.VISIBLE&&!slotsVisible()&&!drawer.isOpen(); fab.setVisibility(show?View.VISIBLE:View.GONE); }
    /** abre a gaveta; com jogo rodando, pausa a emulacao enquanto o menu esta aberto (retoma ao fechar) */
    @Override public void openMenu(){
        if(drawer.isOpen())return;
        if(running&&!libraryVisible()){ try{ Native.stop(); }catch(Throwable ignored){} running=false; drawerPaused=true; }
        Pad.setTouch(0); Pad.setHw(0);
        drawer.show(gameLoaded&&!libraryVisible()); updateFab(); }
    /** retoma o jogo que a gaveta pausou (se nada mais esta na frente) */
    private void resumeFromDrawer(){
        updateFab();
        if(drawerPaused&&gameLoaded&&!libraryVisible()&&!editingLayout&&!drawer.isOpen()&&settings.getVisibility()!=View.VISIBLE&&!slotsVisible()){ drawerPaused=false; try{ Native.start(false); running=true; }catch(Throwable ignored){} }
        hideBars(); }
    private void restartGame(){ drawerPaused=false; if(!gameLoaded||libraryVisible()){ updateFab(); return; } Native.stop(); running=false; startGame(true); updateFab(); hideBars(); }
    /** "Iniciar BIOS": tira o disco, reinicia o console e entra direto na BIOS (menu com Memory Card / CD Player; o cartao e o memcard1.mcr do emulador) */
    private void startBios(){
        if(!biosOk){ openLibrary(); Toast.makeText(this,"Selecione a BIOS primeiro.",Toast.LENGTH_LONG).show(); updateFab(); return; }
        drawerPaused=false; lib.stopProbing(); Native.stop(); running=false; autoSave();   // guarda onde o jogo atual parou antes de tirar o disco
        synchronized(GameLibrary.LOCK){ Native.ejectDisc(); }
        if(discFd!=null){ try{ discFd.close(); }catch(Exception ignored){} discFd=null; }
        setupStates(null,"BIOS",false); curKey=null; gameLoaded=true; reapply(); setLibraryVisible(false); startGame(true); hideBars();
        Toast.makeText(this,"BIOS iniciada sem disco (Memory Card)",Toast.LENGTH_SHORT).show(); }
    /** Ao ir para segundo plano (Home, trocar de app, tela apagada) o jogo pausa; ao voltar, continua. */
    @Override protected void onPause(){ super.onPause(); unwatchPads();
        boolean was=running||drawerPaused;
        if(running){ try{ Native.stop(); }catch(Throwable ignored){} running=false; if(!isFinishing()) pausedByLifecycle=true; }
        if(was) autoSave(); }   // o processo pode ser encerrado em segundo plano: guarda onde o jogo parou
    @Override protected void onResume(){ super.onResume(); hideBars(); watchPads();
        if(pausedByLifecycle){ pausedByLifecycle=false; if(gameLoaded&&!libraryVisible()){ try{ Native.start(false); running=true; }catch(Throwable ignored){} } } }
    /** Encerramento limpo: para a leitura de seriais e capas, a emulacao e o audio (esperando as threads), fecha os arquivos e, se o app esta
     *  fechando de verdade, encerra o processo para que a proxima abertura comece do zero (sem threads/estado nativo de antes). */
    @Override protected void onDestroy(){
        try{ if(lib!=null)lib.shutdown(); }catch(Throwable ignored){}
        audioRun=false; try{ if(audioThr!=null)audioThr.join(800); }catch(Throwable ignored){}
        try{ Native.stop(); }catch(Throwable ignored){}
        try{ if(biosFd!=null)biosFd.close(); if(discFd!=null)discFd.close(); }catch(Throwable ignored){}
        boolean fin=isFinishing(); super.onDestroy();
        if(fin) android.os.Process.killProcess(android.os.Process.myPid()); }
    @Override public void onWindowFocusChanged(boolean f){ super.onWindowFocusChanged(f); if(f)hideBars(); }
    @Override public void onBackPressed(){
        if(editingLayout){ endLayoutEdit(); return; }   // voltar na edicao dos botoes = concluir (o layout ja foi guardado)
        if(settings.getVisibility()==View.VISIBLE){ closeSettings(); return; }   // fecha as configuracoes primeiro
        if(slotsVisible()){ closeSlots(); return; }   // a tela dos slots
        if(drawer.isOpen()){ drawer.dismiss(); return; }   // depois a gaveta do menu
        if(libraryVisible()){ if(gameLoaded){ lib.stopProbing(); reapply(); setLibraryVisible(false); Native.start(false); running=true; hideBars(); } else finish(); }   // da biblioteca: volta ao jogo (ou sai)
        else openMenu(); }
    // ---- gamepad fisico: deteccao e visibilidade dos botoes da tela ----
    /** gamepad/joystick real (nao o teclado virtual nem o teclado Bluetooth) */
    private static boolean isGamepad(InputDevice d){ if(d==null||d.isVirtual())return false; int s=d.getSources();
        return (s&InputDevice.SOURCE_GAMEPAD)==InputDevice.SOURCE_GAMEPAD||(s&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK; }
    private static boolean anyGamepad(){ try{ for(int id:InputDevice.getDeviceIds()) if(isGamepad(InputDevice.getDevice(id)))return true; }catch(Throwable ignored){} return false; }
    /** os botoes devem aparecer? sempre no jogo, exceto com gamepad conectado (e a opcao ligada) enquanto o usuario nao tocou na tela */
    private boolean controlsWanted(){ return editingLayout||padVis.wanted(libraryVisible()); }
    private void applyControls(){
        if(touch==null)return; final boolean show=controlsWanted();
        if(!show)touch.releaseAll();                        // nada fica "preso" quando os botoes somem
        touch.animate().cancel();
        if(show){ if(touch.getVisibility()!=View.VISIBLE){ touch.setAlpha(0f); touch.setVisibility(View.VISIBLE); touch.animate().alpha(1f).setDuration(150).start(); } else touch.setAlpha(1f); }
        else if(touch.getVisibility()==View.VISIBLE&&!libraryVisible()){ touch.animate().alpha(0f).setDuration(200).withEndAction(new Runnable(){ public void run(){ if(!controlsWanted()){ touch.setVisibility(View.GONE); touch.setAlpha(1f); } } }).start(); }
        else { touch.setVisibility(View.GONE); touch.setAlpha(1f); } }
    /** o usuario usou o gamepad: esconde os botoes de novo (se estavam visiveis por um toque) */
    private void padActivity(){ if(padVis.padActivity())applyControls(); }
    private void padsChanged(boolean notify){
        boolean now=anyGamepad(); if(!padVis.setConnected(now))return; if(!now)Pad.clearHw();
        applyControls();
        if(notify&&padVis.autoHide()&&!libraryVisible()) Toast.makeText(this,now?"Controle conectado: bot\u00f5es da tela ocultos. Toque na tela para mostr\u00e1-los.":"Controle desconectado: bot\u00f5es da tela de volta.",Toast.LENGTH_SHORT).show(); }
    private void watchPads(){ try{ if(touch==null)return; padsChanged(false);
            if(inputMgr==null)inputMgr=(InputManager)getSystemService(INPUT_SERVICE);
            if(devListener==null)devListener=new InputManager.InputDeviceListener(){
                @Override public void onInputDeviceAdded(int id){ padsChanged(true); }
                @Override public void onInputDeviceRemoved(int id){ padsChanged(true); }
                @Override public void onInputDeviceChanged(int id){ padsChanged(true); } };
            inputMgr.registerInputDeviceListener(devListener,null); }catch(Throwable ignored){} }
    private void unwatchPads(){ try{ if(inputMgr!=null&&devListener!=null)inputMgr.unregisterInputDeviceListener(devListener); }catch(Throwable ignored){} }
    /** com gamepad conectado, o primeiro toque so traz os botoes de volta (nao aperta nada); o gesto inteiro e consumido */
    @Override public boolean dispatchTouchEvent(MotionEvent e){
        if(library==null||settings==null||touch==null)return super.dispatchTouchEvent(e);
        int a=e.getActionMasked();
        if(a==MotionEvent.ACTION_DOWN&&padVis.touchDown(!editingLayout&&!libraryVisible()&&settings.getVisibility()!=View.VISIBLE&&!slotsVisible()))applyControls();
        boolean r=padVis.swallowing()?true:super.dispatchTouchEvent(e);
        if(a==MotionEvent.ACTION_UP||a==MotionEvent.ACTION_CANCEL)padVis.touchEnd();
        return r; }
    // ---- gamepad fisico ----
    private static int map(int kc){ switch(kc){
        case KeyEvent.KEYCODE_BUTTON_A: return Pad.CROSS; case KeyEvent.KEYCODE_BUTTON_B: return Pad.CIRCLE;
        case KeyEvent.KEYCODE_BUTTON_X: return Pad.SQUARE; case KeyEvent.KEYCODE_BUTTON_Y: return Pad.TRIANGLE;
        case KeyEvent.KEYCODE_BUTTON_L1: return Pad.L1; case KeyEvent.KEYCODE_BUTTON_R1: return Pad.R1;
        case KeyEvent.KEYCODE_BUTTON_L2: return Pad.L2; case KeyEvent.KEYCODE_BUTTON_R2: return Pad.R2;
        case KeyEvent.KEYCODE_BUTTON_THUMBL: return Pad.L3; case KeyEvent.KEYCODE_BUTTON_THUMBR: return Pad.R3;
        case KeyEvent.KEYCODE_BUTTON_START: return Pad.START; case KeyEvent.KEYCODE_BUTTON_SELECT: return Pad.SELECT;
        case KeyEvent.KEYCODE_DPAD_UP: return Pad.UP; case KeyEvent.KEYCODE_DPAD_DOWN: return Pad.DOWN;
        case KeyEvent.KEYCODE_DPAD_LEFT: return Pad.LEFT; case KeyEvent.KEYCODE_DPAD_RIGHT: return Pad.RIGHT; } return 0; }
    @Override public boolean dispatchKeyEvent(KeyEvent e){ if(libraryVisible())return super.dispatchKeyEvent(e); int b=map(e.getKeyCode());
        if(e.getAction()==KeyEvent.ACTION_DOWN&&e.getRepeatCount()==0&&e.getKeyCode()!=KeyEvent.KEYCODE_BACK&&isGamepad(e.getDevice()))padActivity();
        if(b!=0&&(e.getSource()&(InputDevice.SOURCE_GAMEPAD|InputDevice.SOURCE_DPAD|InputDevice.SOURCE_JOYSTICK|InputDevice.SOURCE_KEYBOARD))!=0){
            if(e.getAction()==KeyEvent.ACTION_DOWN)Pad.hwBit(b,true); else if(e.getAction()==KeyEvent.ACTION_UP)Pad.hwBit(b,false); return true; }
        return super.dispatchKeyEvent(e); }
    @Override public boolean dispatchGenericMotionEvent(MotionEvent e){
        if(libraryVisible())return super.dispatchGenericMotionEvent(e);
        if((e.getSource()&InputDevice.SOURCE_JOYSTICK)!=0&&e.getAction()==MotionEvent.ACTION_MOVE){
            int m=0;
            if(isGamepad(e.getDevice())&&(Math.abs(e.getAxisValue(MotionEvent.AXIS_X))>.6f||Math.abs(e.getAxisValue(MotionEvent.AXIS_Y))>.6f||Math.abs(e.getAxisValue(MotionEvent.AXIS_Z))>.6f||Math.abs(e.getAxisValue(MotionEvent.AXIS_RZ))>.6f
                ||e.getAxisValue(MotionEvent.AXIS_LTRIGGER)>.5f||e.getAxisValue(MotionEvent.AXIS_RTRIGGER)>.5f||e.getAxisValue(MotionEvent.AXIS_HAT_X)!=0f||e.getAxisValue(MotionEvent.AXIS_HAT_Y)!=0f))padActivity();
            InputDevice dev=e.getDevice();
            // gatilhos: LTRIGGER/RTRIGGER, ou BRAKE/GAS em controles que usam esses nomes
            float lt=Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER),e.getAxisValue(MotionEvent.AXIS_BRAKE)), rt=Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER),e.getAxisValue(MotionEvent.AXIS_GAS));
            if(lt>.4f)m|=Pad.L2; if(rt>.4f)m|=Pad.R2;
            // cruz do controle (hat) sempre vale; o analogico esquerdo/direito sao SEMPRE enviados como analogicos: se o jogo ve um controle digital,
            // o nucleo transforma o esquerdo em cruz (8 direcoes, zona morta com histerese)
            float hx=e.getAxisValue(MotionEvent.AXIS_HAT_X), hy=e.getAxisValue(MotionEvent.AXIS_HAT_Y);
            if(hx<-.5f)m|=Pad.LEFT; if(hx>.5f)m|=Pad.RIGHT; if(hy<-.5f)m|=Pad.UP; if(hy>.5f)m|=Pad.DOWN;
            // analogico direito: Z/RZ (Xbox, DualShock, maioria); RX/RY so quando o controle nao tem Z (alguns genericos). No DualShock 4 RX/RY sao os gatilhos.
            boolean zrz=hasAxis(dev,MotionEvent.AXIS_Z)||!hasAxis(dev,MotionEvent.AXIS_RX);
            float rx=e.getAxisValue(zrz?MotionEvent.AXIS_Z:MotionEvent.AXIS_RX), ry=e.getAxisValue(zrz?MotionEvent.AXIS_RZ:MotionEvent.AXIS_RY);
            Pad.setHwSticks(e.getAxisValue(MotionEvent.AXIS_X),e.getAxisValue(MotionEvent.AXIS_Y),rx,ry);
            Pad.setHw(m); return true; }
        return super.dispatchGenericMotionEvent(e); }
    private static boolean hasAxis(InputDevice d,int axis){ return d!=null&&d.getMotionRange(axis,InputDevice.SOURCE_JOYSTICK)!=null; }
}
