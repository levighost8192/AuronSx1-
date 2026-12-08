// Ponte JNI do emulador de PS1: thread de emulacao a ~59.94 fps, buffer de quadro RGBA, pad e audio.
#include <jni.h>
#include <android/log.h>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <cstdio>
#include <string>
#include <unistd.h>
#include <sys/resource.h>
#include <signal.h>
#include <unwind.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <cstdlib>
#include <vector>
#include "psx.h"
#define TAG "AuronSx1"
static std::thread g_thr; static std::atomic<bool> g_run{false}, g_reset{false};
static std::mutex g_mu; static std::vector<uint32_t> g_fbuf[2]={std::vector<uint32_t>(1024*512),std::vector<uint32_t>(1024*512)}; static std::atomic<uint32_t> g_cap{1024*512}; static int g_front=0; static int g_w=320, g_h=240; static std::atomic<uint64_t> g_seq{0};   // buffer duplo: a thread de emulacao escreve no de tras e so troca o indice sob o mutex
static std::atomic<uint16_t> g_pad{0xffff}; static std::atomic<int> g_pad_type{1}; static std::atomic<int> g_analog_req{0}, g_analog_real{0}, g_pad_mode{0}; static std::atomic<uint32_t> g_sticks{0x80808080u};   // sticks: lx | ly<<8 | rx<<16 | ry<<24
static std::atomic<uint64_t> g_beat{0}; static std::atomic<bool> g_done{true}, g_dead{false}; static char g_dumpdir[512]="";
/* ---- resolucao interna: o pedido vem da interface (qualquer thread) e e aplicado pela thread de emulacao entre quadros
   (ou direto, se a emulacao esta parada). Os buffers de quadro acompanham a capacidade da escala atual. ---- */
static std::atomic<int> g_res_req{-1}; static std::mutex g_res_mu;
/* velocidade de emulacao em % (1..300): so muda o ritmo dos quadros (o nucleo roda os mesmos ciclos por quadro) e o esticamento do som no SPU */
static std::atomic<int> g_speed{100};
static std::atomic<int> g_thr_req{-2};   // threads de renderizacao do espelho: -2 = nenhum pedido, -1 = automatico, 0 = desligado, N
/* ---- estatisticas na tela (so medidas quando ligadas): janela de ~0,5 s na thread de emulacao.
   fps = quadros/s; cpu = tempo do quadro fora do desenho (CPU MIPS, GTE, SPU, DMA...); gpu = tempo da thread de emulacao desenhando/esperando o desenho + conversao do quadro (com threads de renderizacao, o trabalho feito em paralelo nos outros nucleos nao entra).
   cpu e gpu em % do tempo real decorrido (o tempo dormindo, esperando o proximo quadro, nao conta). Valores x10 em inteiros atomicos. ---- */
static std::atomic<bool> g_stats_on{false};
static std::atomic<int> g_st_fps{0}, g_st_cpu{0}, g_st_gpu{0}, g_st_nw{320}, g_st_nh{240};
static void applyResLocked(){
    int tq=g_thr_req.exchange(-2); if(tq>=-1) psx_set_threads(tq);   // antes da escala: a escala cria o conjunto de threads com esta configuracao
    int req=g_res_req.exchange(-1); if(req<0) return;
    psx_set_scale(req);                                    // falta de memoria: o nucleo fica na escala nativa
    uint32_t cap=psx_frame_cap();
    std::lock_guard<std::mutex> l(g_mu);
    try{ for(int k=0;k<2;k++){ std::vector<uint32_t> nb(cap,0xff000000u); g_fbuf[k].swap(nb); } }
    catch(...){ psx_set_scale(2); cap=psx_frame_cap(); for(int k=0;k<2;k++){ std::vector<uint32_t> nb(cap,0xff000000u); g_fbuf[k].swap(nb); } }
    g_cap=cap; g_w=320; g_h=240; psx_frame_invalidate();
}
static void applyRes(){ std::lock_guard<std::mutex> rl(g_res_mu); applyResLocked(); }
/* ---- save state: o pedido pode vir de qualquer thread. Com a emulacao parada roda direto; com ela rodando, a thread de emulacao executa ENTRE quadros
   (o nucleo so tem estado consistente nesse ponto) e quem pediu espera o resultado. ---- */
static std::atomic<int> g_ss_op{0};            // 0 = nenhum, 1 = salvar, 2 = carregar
static std::mutex g_ss_mu, g_ss_call; static std::condition_variable g_ss_cv; static std::string g_ss_path, g_ss_gid; static int g_ss_res=0; static bool g_ss_fin=false;
static int stateRun(int op,const std::string&p,const std::string&g){ return op==1?psx_state_save(p.c_str(),g.c_str()):psx_state_load(p.c_str(),g.c_str()); }
static void doStateOp(){   // so entre quadros, na thread de emulacao
    int op=g_ss_op.exchange(0); if(!op) return;
    std::string p,g; { std::lock_guard<std::mutex> l(g_ss_mu); p=g_ss_path; g=g_ss_gid; }
    int r=stateRun(op,p,g);
    { std::lock_guard<std::mutex> l(g_ss_mu); g_ss_res=r; g_ss_fin=true; } g_ss_cv.notify_all();
}
static void loop(){
    g_done=false;
    setpriority(PRIO_PROCESS,(id_t)gettid(),-4);   // tenta prioridade maior (se o sistema negar, segue normal)
    using clk=std::chrono::steady_clock; auto next=clk::now(); int last_sp=g_speed.load(); // 60 Hz a 100% = CPUHZ/60 ciclos por quadro: mesmo relogio do SPU (735 amostras/quadro) e do CD-XA
    psx_prof_enable(0); bool st_prev=false; clk::time_point st_t0=clk::now(); long long st_frames=0, st_cpu_ns=0, st_gpu_ns=0;
    while(g_run){
        applyRes();
        if(g_ss_op.load()) doStateOp();
        if(g_reset.exchange(false)) psx_reset();
        const bool st=g_stats_on.load();
        if(st!=st_prev){ psx_prof_enable(st?1:0); st_prev=st; st_t0=clk::now(); st_frames=0; st_cpu_ns=st_gpu_ns=0; }
        auto t0=st?clk::now():clk::time_point();
        psx_set_pad(g_pad.load()); psx_set_pad_type(g_pad_type.load()); psx_set_analog_real(g_analog_real.load()); psx_set_analog_req(g_analog_req.load()); g_pad_mode=psx_pad_mode(); { uint32_t k=g_sticks.load(); psx_set_sticks(k&255,(k>>8)&255,(k>>16)&255,k>>24); }
        psx_run_frame();
        auto t1=st?clk::now():clk::time_point();
        int back=1-g_front; int w,h; int same=psx_frame_rgba_ex(g_fbuf[back].data(),(uint32_t)g_fbuf[back].size(),&w,&h);
        if(!same){ std::lock_guard<std::mutex> l(g_mu); g_front=back; g_w=w; g_h=h; g_seq++; }   // imagem igual a anterior (jogo a 30 fps, tela parada): nao converte nem reenvia a textura
        g_beat++;
        if(st){ auto t2=clk::now();
            long long run=std::chrono::duration_cast<std::chrono::nanoseconds>(t1-t0).count(), conv=std::chrono::duration_cast<std::chrono::nanoseconds>(t2-t1).count();
            long long gpu=(long long)psx_prof_take(); if(gpu>run)gpu=run;
            st_gpu_ns+=gpu+conv; st_cpu_ns+=run-gpu; st_frames++;
            long long el=std::chrono::duration_cast<std::chrono::nanoseconds>(t2-st_t0).count();
            if(el>=500000000LL){ g_st_fps=(int)(st_frames*1e10/el+.5); g_st_cpu=(int)(st_cpu_ns*1000.0/el+.5); g_st_gpu=(int)(st_gpu_ns*1000.0/el+.5);
                int dw=320,dh=240; psx_display_size(&dw,&dh); g_st_nw=dw; g_st_nh=dh;
                st_t0=t2; st_frames=0; st_cpu_ns=st_gpu_ns=0; } }
        int sp=g_speed.load(); if(sp!=last_sp){ last_sp=sp; next=clk::now(); }   // mudou a velocidade: recomeca o relogio (nao fica devendo/esperando o ritmo antigo)
        const auto frame=std::chrono::nanoseconds(1666666700LL/sp);                // intervalo entre quadros: 16,67 ms a 100%, 5,56 ms a 300%, 1,67 s a 1%
        next+=frame; auto now=clk::now();
        if(next>now){   // dorme em fatias de <=20 ms: a 1% o quadro dura 1,7 s e o stop/troca de velocidade nao pode esperar isso
            while(g_run&&g_speed.load()==last_sp){ auto n2=clk::now(); if(n2>=next) break; auto w=n2+std::chrono::milliseconds(20); std::this_thread::sleep_until(w<next?w:next); } }
        else if(now-next>frame*5) next=now;
    }
    g_done=true;
}
/* Para a thread de emulacao SEM travar a interface: pede aborto do quadro atual e espera no maximo ~3 s.
   Se a thread nao responder (travada dentro do nucleo), ela e abandonada e o app nao fica preso (g_dead impede reiniciar o jogo). */
static void stopThread(){
    g_run=false; psx_request_abort(1);
    if(g_thr.joinable()){
        for(int i=0;i<300&&!g_done;i++) usleep(10000);
        if(g_done) g_thr.join(); else { g_thr.detach(); g_dead=true; __android_log_print(ANDROID_LOG_ERROR,TAG,"thread de emulacao nao respondeu ao stop; abandonada"); return; }
    }
    psx_request_abort(0);
}
static int stateOp(int op,const char*path,const char*gid){
    std::lock_guard<std::mutex> serial(g_ss_call);   // um pedido por vez
    std::string p=path?path:"", g=gid?gid:"";
    if(!(g_run.load()&&!g_done.load())) return stateRun(op,p,g);   // emulacao parada: seguro rodar aqui
    { std::lock_guard<std::mutex> l(g_ss_mu); g_ss_path=p; g_ss_gid=g; g_ss_fin=false; g_ss_res=-100; }
    g_ss_op=op;
    std::unique_lock<std::mutex> lk(g_ss_mu);
    for(int i=0;i<250&&!g_ss_fin;i++){ g_ss_cv.wait_for(lk,std::chrono::milliseconds(20)); if(g_done.load()) break; }   // ate ~5 s
    if(g_ss_fin) return g_ss_res;
    lk.unlock();
    if(g_ss_op.exchange(0)==op){   // ninguem pegou o pedido
        if(g_done.load()) return stateRun(op,p,g);   // a thread parou nesse meio tempo: roda aqui
        return -101;                                 // thread de emulacao nao respondeu
    }
    lk.lock(); g_ss_cv.wait_for(lk,std::chrono::seconds(5),[]{ return g_ss_fin; });   // a thread ja pegou: termina logo
    return g_ss_fin?g_ss_res:-102;
}
/* Vigia: grava perf.txt (fps medido) a cada 5 s e, se nenhum quadro terminar por 4 s, grava hang.txt com o estado interno. */
static std::atomic<bool> g_wd_run{false}; static std::thread g_wd;
static void writeFile(const char*name,const char*txt){ if(!g_dumpdir[0])return; std::string p=std::string(g_dumpdir)+"/"+name; FILE*f=fopen(p.c_str(),"w"); if(f){ fputs(txt,f); fclose(f);} }
static void watchdog(){
    uint64_t last=g_beat.load(); int stuck=0, sec=0; uint64_t mark=last;
    while(g_wd_run){
        std::this_thread::sleep_for(std::chrono::seconds(1)); sec++;
        if(!g_run||g_done){ stuck=0; last=g_beat.load(); mark=last; sec=0; continue; }
        uint64_t b=g_beat.load();
        if(b==last){ if(++stuck==4){ char buf[2048]; psx_debug_state(buf,sizeof buf); __android_log_print(ANDROID_LOG_ERROR,TAG,"SEM QUADROS ha 4 s: %s",buf); writeFile("hang.txt",buf); } }
        else { stuck=0; last=b; }
        if(sec>=5){ char t[128]; snprintf(t,sizeof t,"emulacao: %.1f quadros/s (alvo 59.9)\n",(double)(b-mark)/sec); writeFile("perf.txt",t); mark=b; sec=0; }
    }
}

/* ---- registro de falhas nativas: grava crash_native.txt (sinal, estado do emulador, pilha) e encadeia no tratador do sistema (tombstone) ---- */
static char g_crashfile[640]=""; static struct sigaction g_old[32];
struct Bt{ void* f[24]; int n; };
static _Unwind_Reason_Code unw_cb(struct _Unwind_Context*c,void*a){ Bt*b=(Bt*)a; uintptr_t pc=_Unwind_GetIP(c); if(pc&&b->n<24) b->f[b->n++]=(void*)pc; return b->n>=24?_URC_END_OF_STACK:_URC_NO_REASON; }
static void crash_handler(int sig,siginfo_t*si,void*ctx){
    static volatile sig_atomic_t busy=0;
    if(!busy&&g_crashfile[0]){ busy=1;
        char buf[4096]; int n=0; const char*nm=sig==SIGSEGV?"SIGSEGV":sig==SIGABRT?"SIGABRT":sig==SIGBUS?"SIGBUS":sig==SIGFPE?"SIGFPE":"SIGILL";
        n+=snprintf(buf+n,sizeof buf-n,"CRASH NATIVO: sinal %d (%s) endereco %p\nthread: %s\n",sig,nm,si?si->si_addr:nullptr,gettid()==getpid()?"principal":"secundaria (emulacao/serial/capas)");
        char st[1600]; st[0]=0; psx_debug_state(st,sizeof st); n+=snprintf(buf+n,sizeof buf-n,"emulador: %s\n",st);
        Bt bt; bt.n=0; _Unwind_Backtrace(unw_cb,&bt);
        for(int i=0;i<bt.n&&n<(int)sizeof buf-220;i++){ Dl_info di;
            if(dladdr(bt.f[i],&di)&&di.dli_fname){ const char*fn=strrchr(di.dli_fname,'/'); n+=snprintf(buf+n,sizeof buf-n,"#%02d %s %s +0x%lx\n",i,fn?fn+1:di.dli_fname,di.dli_sname?di.dli_sname:"?",(unsigned long)((char*)bt.f[i]-(char*)(di.dli_saddr?di.dli_saddr:di.dli_fbase))); }
            else n+=snprintf(buf+n,sizeof buf-n,"#%02d %p\n",i,bt.f[i]); }
        int fd=open(g_crashfile,O_WRONLY|O_CREAT|O_TRUNC,0644); if(fd>=0){ ssize_t w=write(fd,buf,(size_t)n); (void)w; close(fd); } }
    if(sig>0&&sig<32){ struct sigaction&o=g_old[sig];   // passa para o tratador anterior (gera o tombstone e encerra o app)
        if((o.sa_flags&SA_SIGINFO)&&o.sa_sigaction){ o.sa_sigaction(sig,si,ctx); return; }
        if(o.sa_handler&&o.sa_handler!=SIG_DFL&&o.sa_handler!=SIG_IGN){ o.sa_handler(sig); return; } }
    signal(sig,SIG_DFL); raise(sig);
}
static void install_crash_handlers(const char*dir){
    snprintf(g_crashfile,sizeof g_crashfile,"%s/crash_native.txt",dir);
    static bool done=false; if(done) return; done=true;
    static stack_t ss; ss.ss_sp=malloc(65536); ss.ss_size=65536; ss.ss_flags=0; if(ss.ss_sp) sigaltstack(&ss,nullptr);   // pilha propria para tratar estouro de pilha
    struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_sigaction=crash_handler; sigemptyset(&sa.sa_mask); sa.sa_flags=SA_SIGINFO|SA_ONSTACK;
    const int sigs[]={SIGSEGV,SIGABRT,SIGBUS,SIGFPE,SIGILL}; for(int sg:sigs) sigaction(sg,&sa,&g_old[sg]);
}
extern "C" {
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_initCrash(JNIEnv*env,jclass,jstring dir){ const char*d=env->GetStringUTFChars(dir,nullptr); if(d){ install_crash_handlers(d); env->ReleaseStringUTFChars(dir,d); } }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_initBios(JNIEnv*,jclass,jint fd){ stopThread(); return psx_init_bios_fd(fd); }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_loadDisc(JNIEnv*,jclass,jint fd){ stopThread(); return psx_load_disc_fd(fd); }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_loadCue(JNIEnv*env,jclass,jstring text,jintArray fdarr){
  stopThread(); if(!text||!fdarr) return -1;
  const char*t=env->GetStringUTFChars(text,nullptr); if(!t) return -1;
  jsize n=env->GetArrayLength(fdarr); jint*f=env->GetIntArrayElements(fdarr,nullptr);
  int r=-1; if(f){ r=psx_load_cue_fds(t,(const int*)f,(int)n); env->ReleaseIntArrayElements(fdarr,f,JNI_ABORT); }
  env->ReleaseStringUTFChars(text,t); return r; }
JNIEXPORT jstring JNICALL Java_com_personal_ps1emu_Native_discSerial(JNIEnv*env,jclass,jint fd){ char id[40]; if(psx_disc_serial_fd(fd,id,sizeof id)!=0) return nullptr; return env->NewStringUTF(id); }
/* troca o arquivo do cartao de memoria (um por jogo) sem mexer na pasta de relatorios; chamar com a emulacao parada */
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_switchMemcard(JNIEnv*env,jclass,jstring p){ stopThread(); const char*s=env->GetStringUTFChars(p,nullptr); psx_set_memcard(s); env->ReleaseStringUTFChars(p,s); }
/* velocidade de emulacao, 1..300 (%); vale na hora */
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setSpeed(JNIEnv*,jclass,jint pct){ if(pct<1)pct=1; if(pct>300)pct=300; g_speed=pct; psx_set_speed(pct); }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setMemcard(JNIEnv*env,jclass,jstring p){ const char*s=env->GetStringUTFChars(p,nullptr); psx_set_memcard(s); { std::string d=s; size_t k=d.find_last_of('/'); snprintf(g_dumpdir,sizeof g_dumpdir,"%s",k==std::string::npos?".":d.substr(0,k).c_str()); } env->ReleaseStringUTFChars(p,s); }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setFastBoot(JNIEnv*,jclass,jboolean on){ psx_set_fastboot(on?1:0); }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_start(JNIEnv*,jclass,jboolean doReset){ stopThread(); if(g_dead) return; if(doReset) psx_reset(); g_run=true; g_done=false; g_thr=std::thread(loop); if(!g_wd_run){ g_wd_run=true; g_wd=std::thread(watchdog); g_wd.detach(); } }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_reset(JNIEnv*,jclass){ g_reset=true; }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_stop(JNIEnv*,jclass){ stopThread(); }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setPad(JNIEnv*,jclass,jint m){ g_pad=(uint16_t)m; }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setPadType(JNIEnv*,jclass,jint t){ g_pad_type=t?1:0; }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_ejectDisc(JNIEnv*,jclass){ stopThread(); psx_eject_disc(); }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setAnalogRequest(JNIEnv*,jclass,jboolean on){ g_analog_req=on?1:0; }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setAnalogReal(JNIEnv*,jclass,jboolean on){ g_analog_real=on?1:0; }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_padMode(JNIEnv*,jclass){ return g_pad_mode.load(); }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setSticks(JNIEnv*,jclass,jint lx,jint ly,jint rx,jint ry){
    auto c=[](jint v){ return (uint32_t)(v<0?0:v>255?255:v); }; g_sticks=c(lx)|(c(ly)<<8)|(c(rx)<<16)|(c(ry)<<24); }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_frame(JNIEnv*env,jclass,jobject buf,jlong last){
    if((uint64_t)last==g_seq.load()) return 0; void*d=env->GetDirectBufferAddress(buf); if(!d) return 0;
    std::lock_guard<std::mutex> l(g_mu); size_t need=(size_t)g_w*g_h*4; if(env->GetDirectBufferCapacity(buf)<(jlong)need) return -1;   // buffer Java pequeno: pede frameBytes() e tenta de novo
    memcpy(d,g_fbuf[g_front].data(),need); return (g_w<<16)|g_h; }
/** resolucao interna: s2 = 2*escala (2 = nativa/240p, 4 = 2x/480p, 6 = 720p, 9 = 1080p, 12 = 1440p, 18 = 4K) */
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setWidescreen(JNIEnv*,jclass,jint s16){ psx_set_widescreen((int)s16); }
JNIEXPORT jboolean JNICALL Java_com_personal_ps1emu_Native_wideFrame(JNIEnv*,jclass){ return psx_widescreen_3d()?JNI_TRUE:JNI_FALSE; }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setResolution(JNIEnv*,jclass,jint s2){ g_res_req=(int)s2; std::lock_guard<std::mutex> rl(g_res_mu); if(g_done) applyResLocked(); }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_resolutionApplied(JNIEnv*,jclass){ return psx_get_scale2(); }
/** threads de renderizacao do espelho (so com resolucao acima de 240p): -1 = automatico, 0 = desligado, N = N threads. Vale entre quadros. */
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setRenderThreads(JNIEnv*,jclass,jint n){ g_thr_req=(n<0?-1:(int)n); std::lock_guard<std::mutex> rl(g_res_mu); if(g_done) applyResLocked(); }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_renderThreads(JNIEnv*,jclass){ return psx_get_threads(); }
/** liga/desliga a medicao das estatisticas na tela (desligada nao custa nada) */
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setStats(JNIEnv*,jclass,jboolean on){ g_stats_on=on; }
/** out[0]=fps, [1]=cpu %, [2]=gpu %, [3..4]=resolucao do jogo (PS1), [5..6]=tamanho do quadro desenhado, [7]=escala interna (x2: 2=nativa), [8]=threads do desenho */
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_stats(JNIEnv*env,jclass,jdoubleArray out){
    if(!out||env->GetArrayLength(out)<9) return; int w,h; { std::lock_guard<std::mutex> l(g_mu); w=g_w; h=g_h; }
    jdouble v[9]={g_st_fps.load()/10.0,g_st_cpu.load()/10.0,g_st_gpu.load()/10.0,(double)g_st_nw.load(),(double)g_st_nh.load(),(double)w,(double)h,(double)psx_get_scale2(),(double)psx_get_threads()};
    env->SetDoubleArrayRegion(out,0,9,v); }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_frameBytes(JNIEnv*,jclass){ return (jint)(g_cap.load()*4u); }
JNIEXPORT void JNICALL Java_com_personal_ps1emu_Native_setMaxTexture(JNIEnv*,jclass,jint d){ psx_set_max_dim((int)d); }
JNIEXPORT jlong JNICALL Java_com_personal_ps1emu_Native_seq(JNIEnv*,jclass){ return (jlong)g_seq.load(); }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_audio(JNIEnv*env,jclass,jshortArray a,jint n){
    jshort*d=env->GetShortArrayElements(a,nullptr); int r=psx_audio_read(d,n); env->ReleaseShortArrayElements(a,d,0); return r; }
/** save state (ver psx.h). Com a emulacao rodando, executa entre quadros. Retorna 0 = ok, <0 = erro (lastError() tem o motivo em portugues). */
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_saveState(JNIEnv*env,jclass,jstring path,jstring gid){
    const char*p=path?env->GetStringUTFChars(path,nullptr):nullptr; const char*g=gid?env->GetStringUTFChars(gid,nullptr):nullptr; int r=-1;
    if(p) r=stateOp(1,p,g?g:"");
    if(p) env->ReleaseStringUTFChars(path,p); if(g) env->ReleaseStringUTFChars(gid,g); return r; }
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_loadState(JNIEnv*env,jclass,jstring path,jstring gid){
    const char*p=path?env->GetStringUTFChars(path,nullptr):nullptr; const char*g=gid?env->GetStringUTFChars(gid,nullptr):nullptr; int r=-1;
    if(p) r=stateOp(2,p,g?g:"");
    if(p) env->ReleaseStringUTFChars(path,p); if(g) env->ReleaseStringUTFChars(gid,g); return r; }
/** cabecalho de um arquivo de estado (sem mexer no console): out[0]=data (segundos unix), [1]=quadros, [2]=largura e [3]=altura da miniatura. Retorna 0 ou <0. */
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_stateInfo(JNIEnv*env,jclass,jstring path,jlongArray out){
    if(!path||!out||env->GetArrayLength(out)<4) return -1; const char*p=env->GetStringUTFChars(path,nullptr); if(!p) return -1;
    uint64_t info[4]={0,0,0,0}; char gid[64]; int r=psx_state_info(p,info,gid,sizeof gid); env->ReleaseStringUTFChars(path,p);
    if(r==0){ jlong v[4]={(jlong)info[0],(jlong)info[1],(jlong)info[2],(jlong)info[3]}; env->SetLongArrayRegion(out,0,4,v); } return r; }
/** miniatura (ARGB 8888, PSX_STATE_THUMB_W x PSX_STATE_THUMB_H) do estado; devolve a quantidade de pixels copiados ou <0 */
JNIEXPORT jint JNICALL Java_com_personal_ps1emu_Native_stateThumb(JNIEnv*env,jclass,jstring path,jintArray out){
    if(!path||!out) return -1; const char*p=env->GetStringUTFChars(path,nullptr); if(!p) return -1; jsize cap=env->GetArrayLength(out);
    std::vector<uint32_t> tmp((size_t)cap); int r=psx_state_thumb(p,tmp.data(),(int)cap); env->ReleaseStringUTFChars(path,p);
    if(r>0) env->SetIntArrayRegion(out,0,r,(const jint*)tmp.data()); return r; }
/** serial do disco carregado agora (ex.: "SCUS-94154") ou null. Chamar com a emulacao parada e a leitura de seriais da biblioteca parada. */
JNIEXPORT jstring JNICALL Java_com_personal_ps1emu_Native_currentSerial(JNIEnv*env,jclass){ char id[40]; if(psx_current_serial(id,sizeof id)!=0) return nullptr; return env->NewStringUTF(id); }
JNIEXPORT jstring JNICALL Java_com_personal_ps1emu_Native_lastError(JNIEnv*env,jclass){ return env->NewStringUTF(psx_last_error()); }
}
