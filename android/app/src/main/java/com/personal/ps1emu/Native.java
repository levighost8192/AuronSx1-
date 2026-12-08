package com.personal.ps1emu;
import java.nio.ByteBuffer;
public final class Native {
    static { System.loadLibrary("ps1emu"); }
    public static native int initBios(int fd);
    public static native int loadDisc(int fd);
    /** tira o disco: depois de start(true) a BIOS inicia no menu (Memory Card / CD Player) */
    public static native void ejectDisc();
    /** .cue multi-faixa: texto do .cue + um descritor por linha FILE, na ordem (-1 = ausente: a faixa fica muda). O nucleo duplica os descritores. */
    public static native int loadCue(String cueText, int[] fds);
    /** serial do jogo (ex.: "SCUS-94426") lido do disco, ou null; nao altera o disco carregado */
    public static native String discSerial(int fd);
    /** velocidade da emulacao em % (1..300; 100 = original, 60 quadros/s). Vale na hora: muda o ritmo dos quadros e o som acompanha (esticado, mesmo tom). Se o aparelho nao alcanca o valor, roda o mais rapido que conseguir. */
    public static native void setSpeed(int percent);
    public static native void setMemcard(String path);
    /** troca o cartao de memoria (um por jogo): abre/cria o arquivo e o usa daqui em diante. Para a emulacao; vale a partir do proximo start(true) ou loadState. */
    public static native void switchMemcard(String path);
    /** instala o registro de falhas nativas (grava crash_native.txt em dir) */
    public static native void initCrash(String dir);
    /** boot rapido: pula a vinheta da BIOS e abre o jogo direto (vale a partir do proximo start(true)/reset) */
    public static native void setFastBoot(boolean on);
    public static native void start(boolean reset);
    public static native void reset();
    public static native void stop();
    public static native void setPad(int mask);
    /** 0 = controle digital puro, 1 = DualShock (padrao do app). O DualShock COMECA EM MODO DIGITAL (ID 0x41) como o hardware; o jogo liga o analogico pelo modo de configuracao. */
    public static native void setPadType(int type);
    /** "botao Analog": true = o usuario quer o modo analogico (vale se o jogo nao travou o botao; so age quando o valor muda) */
    public static native void setAnalogRequest(boolean on);
    /** true = em jogos que nunca falam com o DualShock o botao Analog tambem troca o ID para 0x73 (jogos antigos de Dual Analog) */
    public static native void setAnalogReal(boolean on);
    /** o que o jogo ve: 0 digital, 1 DualShock em modo digital, 2 DualShock em modo analogico */
    public static native int padMode();
    /** posicao dos analogicos, 0..255 (128 = centro; Y 255 = para baixo): esquerdo X,Y e direito X,Y */
    public static native void setSticks(int lx,int ly,int rx,int ry);
    public static native int frame(ByteBuffer buf, long lastSeq);   // -1 = buffer pequeno (use frameBytes())
    /** resolucao interna: s2 = 2*escala (2=240p nativa, 4=480p, 6=720p, 9=1080p, 12=1440p, 18=4K). Vale na hora (aplicado entre quadros). */
    /** Widescreen Rendering: fator do X projetado pelo GTE em 16.16 = (4/3)/proporcao de exibicao (65536 = desligado; 49152 = 16:9). Vale na hora; o nucleo limita a 0,5..1. */
    public static native void setWidescreen(int s16);
    /** true = o quadro atual e 3D (houve projecoes do GTE nos ultimos quadros) e nao e video 24 bpp: so nesse caso a proporcao larga vale na exibicao; menus 2D e FMV ficam em 4:3 */
    public static native boolean wideFrame();
    public static native void setResolution(int s2);
    /** escala realmente aplicada (s2); volta para 2 se faltou memoria para a escolhida */
    public static native int resolutionApplied();
    /** threads de renderizacao do espelho em alta resolucao: -1 = automatico, 0 = desligado, N = N threads. Vale entre quadros. */
    public static native void setRenderThreads(int n);
    /** liga/desliga a medicao das estatisticas na tela (desligada nao custa nada) */
    public static native void setStats(boolean on);
    /** estatisticas da ultima janela de ~0,5 s: [0]=fps, [1]=cpu %, [2]=gpu %, [3..4]=resolucao do jogo, [5..6]=tamanho do quadro desenhado, [7]=escala x2 (2 = nativa), [8]=threads. Precisa de 9 posicoes. */
    public static native void stats(double[] out);
    /** threads de renderizacao realmente ativas agora (0 = tudo na thread de emulacao) */
    public static native int renderThreads();
    /** tamanho em bytes do maior quadro na escala atual (para dimensionar o ByteBuffer) */
    public static native int frameBytes();
    /** maior dimensao de textura aceita pela GPU (GL_MAX_TEXTURE_SIZE): quadros maiores saem subamostrados */
    public static native void setMaxTexture(int dim);
    public static native long seq();
    public static native int audio(short[] buf, int frames);
    public static native String lastError();
    /** save state: grava o estado do console em path (arquivo unico com miniatura). gameId identifica o jogo (conferido ao carregar). 0 = ok, <0 = erro (lastError()). Com o jogo rodando, executa entre quadros. */
    public static native int saveState(String path, String gameId);
    /** carrega o estado de path; se falhar (jogo/BIOS diferente, arquivo corrompido) o console fica como estava. 0 = ok, <0 = erro (lastError()). */
    public static native int loadState(String path, String gameId);
    /** cabecalho do estado sem mexer no console: out[0]=data (segundos unix), [1]=quadros, [2]=largura e [3]=altura da miniatura. 0 = ok. */
    public static native int stateInfo(String path, long[] out);
    /** miniatura ARGB 8888 do estado (192x144); devolve a quantidade de pixels copiados ou <0 */
    public static native int stateThumb(String path, int[] out);
    /** serial do disco carregado agora (ex.: "SCUS-94154") ou null (sem disco / sem SYSTEM.CNF). Chamar com o jogo parado. */
    public static native String currentSerial();
}
