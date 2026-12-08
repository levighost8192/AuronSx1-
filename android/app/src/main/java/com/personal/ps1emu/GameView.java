package com.personal.ps1emu;
import android.content.Context;
import android.opengl.GLES20;
import android.opengl.GLSurfaceView;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/** Exibe o quadro do emulador (textura RGBA 1024x512, area util w x h) na proporcao escolhida: 4:3 (original), 16:9 (esticado) ou preenchendo a tela toda. Centralizada em paisagem, no topo em retrato. */
public class GameView extends GLSurfaceView implements GLSurfaceView.Renderer {
    private ByteBuffer fb = ByteBuffer.allocateDirect(1024*512*4).order(ByteOrder.nativeOrder());   // cresce conforme a resolucao interna (Native.frameBytes)
    private int tex, prog, aPos, aUv, uTex, vw=1, vh=1, fw=320, fh=240, texW=1024, texH=512; private long lastSeq=-1; private boolean texInit=false;
    private FloatBuffer quad; private volatile int topInset=0;   // px ocupados pelo entalhe/barra de status (so usado em retrato)
    public void setTopInset(int px){ topInset=Math.max(0,px); }
    public static final int ASPECT_4_3=0, ASPECT_16_9=1, ASPECT_FILL=2; private volatile int aspect=ASPECT_4_3;
    /** proporcao da imagem: ASPECT_4_3 (original do PS1), ASPECT_16_9 (imagem esticada na horizontal) ou ASPECT_FILL (ocupa a tela inteira, deformando se preciso). Vale no proximo quadro. */
    public void setAspect(int a){ aspect=a<0||a>2?0:a; }
    /** Widescreen Rendering: em jogos 3D, aumenta o campo de visao de 4:3 para a proporcao exibida (16:9 ou tela cheia). Com 4:3 nao muda nada. Menus 2D e videos continuam em 4:3. */
    private volatile boolean wide=false; private int lastWs=-1;
    public void setWidescreen(boolean on){ wide=on; }
    public GameView(Context c){ super(c); setEGLContextClientVersion(2); setRenderer(this); setRenderMode(RENDERMODE_CONTINUOUSLY); }
    private static int sh(int type,String src){ int s=GLES20.glCreateShader(type); GLES20.glShaderSource(s,src); GLES20.glCompileShader(s); return s; }
    @Override public void onSurfaceCreated(GL10 g, EGLConfig cfg){
        String vs="attribute vec2 aPos;attribute vec2 aUv;varying vec2 vUv;void main(){gl_Position=vec4(aPos,0.,1.);vUv=aUv;}";
        String fs="precision mediump float;varying vec2 vUv;uniform sampler2D uTex;void main(){gl_FragColor=vec4(texture2D(uTex,vUv).rgb,1.);}";
        prog=GLES20.glCreateProgram(); GLES20.glAttachShader(prog,sh(GLES20.GL_VERTEX_SHADER,vs)); GLES20.glAttachShader(prog,sh(GLES20.GL_FRAGMENT_SHADER,fs)); GLES20.glLinkProgram(prog);
        aPos=GLES20.glGetAttribLocation(prog,"aPos"); aUv=GLES20.glGetAttribLocation(prog,"aUv"); uTex=GLES20.glGetUniformLocation(prog,"uTex");
        int[] t=new int[1]; GLES20.glGenTextures(1,t,0); tex=t[0]; GLES20.glBindTexture(GLES20.GL_TEXTURE_2D,tex);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MIN_FILTER,GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MAG_FILTER,GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_WRAP_S,GLES20.GL_CLAMP_TO_EDGE);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_WRAP_T,GLES20.GL_CLAMP_TO_EDGE);
        int[] mx=new int[1]; GLES20.glGetIntegerv(GLES20.GL_MAX_TEXTURE_SIZE,mx,0); Native.setMaxTexture(Math.min(4096,Math.max(1024,mx[0])));   // quadros maiores saem subamostrados
        texW=1024; texH=512; GLES20.glTexImage2D(GLES20.GL_TEXTURE_2D,0,GLES20.GL_RGBA,texW,texH,0,GLES20.GL_RGBA,GLES20.GL_UNSIGNED_BYTE,null); texInit=true; lastSeq=-1;
        quad=ByteBuffer.allocateDirect(16*4).order(ByteOrder.nativeOrder()).asFloatBuffer();
    }
    @Override public void onSurfaceChanged(GL10 g,int w,int h){ vw=w; vh=h; GLES20.glViewport(0,0,w,h); }
    @Override public void onDrawFrame(GL10 g){
        int r=Native.frame(fb,lastSeq);
        if(r==-1){ fb=ByteBuffer.allocateDirect(Math.max(Native.frameBytes(),1024*512*4)).order(ByteOrder.nativeOrder()); r=Native.frame(fb,lastSeq); }   // resolucao subiu: buffer maior
        if(r>0){ lastSeq=Native.seq(); fw=r>>>16; fh=r&0xffff; fb.position(0);
            GLES20.glBindTexture(GLES20.GL_TEXTURE_2D,tex); GLES20.glPixelStorei(GLES20.GL_UNPACK_ALIGNMENT,4);
            // a textura acompanha o tamanho do quadro (cresce, e encolhe quando a resolucao volta a ser baixa)
            boolean grow=fw>texW||fh>texH, shrink=(long)texW*texH>2L*1024*512&&(long)fw*fh*4<(long)texW*texH;
            if(grow||shrink){ texW=Math.max(1024,fw); texH=Math.max(512,fh); GLES20.glTexImage2D(GLES20.GL_TEXTURE_2D,0,GLES20.GL_RGBA,texW,texH,0,GLES20.GL_RGBA,GLES20.GL_UNSIGNED_BYTE,null); }
            GLES20.glTexSubImage2D(GLES20.GL_TEXTURE_2D,0,0,0,fw,fh,GLES20.GL_RGBA,GLES20.GL_UNSIGNED_BYTE,fb); }
        GLES20.glClearColor(0,0,0,1); GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT);
        // proporcao escolhida (4:3, 16:9 ou tela cheia)
        int am=aspect; float va=(float)vw/vh;
        // Widescreen Rendering: fator do X do GTE = (4/3)/proporcao exibida (16:9 = 0,75; tela cheia = proporcao do aparelho; nunca amplia alem de 1)
        float tAR=am==ASPECT_16_9?16f/9f:am==ASPECT_FILL?va:4f/3f; boolean w=wide;
        int ws=w?Math.round(65536f*(4f/3f)/Math.max(tAR,0.1f)):65536; ws=Math.max(32768,Math.min(65536,ws));
        if(ws!=lastWs){ Native.setWidescreen(ws); lastWs=ws; }
        // com o recurso ligado, so o quadro 3D usa a proporcao larga; menus 2D e FMV ficam em 4:3 (a imagem 2D nao foi alargada pelo GTE)
        if(w&&ws<65536&&!Native.wideFrame()) am=ASPECT_4_3;
        float ta=am==ASPECT_16_9?16f/9f:4f/3f, sx=1, sy=1, cy=0;
        if(am!=ASPECT_FILL){ if(va>ta) sx=ta/va; else sy=va/ta;
            if(vh>vw) cy=1f-sy-2f*Math.min(topInset,vh/4)/vh; }   // retrato: imagem encostada no topo, o resto da tela fica para os controles
        float u=fw/(float)texW, v=fh/(float)texH;
        float[] q={-sx,cy-sy,0,v,  sx,cy-sy,u,v,  -sx,cy+sy,0,0,  sx,cy+sy,u,0};
        quad.position(0); quad.put(q); quad.position(0);
        GLES20.glUseProgram(prog); GLES20.glActiveTexture(GLES20.GL_TEXTURE0); GLES20.glBindTexture(GLES20.GL_TEXTURE_2D,tex); GLES20.glUniform1i(uTex,0);
        quad.position(0); GLES20.glVertexAttribPointer(aPos,2,GLES20.GL_FLOAT,false,16,quad); GLES20.glEnableVertexAttribArray(aPos);
        quad.position(2); GLES20.glVertexAttribPointer(aUv,2,GLES20.GL_FLOAT,false,16,quad); GLES20.glEnableVertexAttribArray(aUv);
        GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP,0,4);
    }
}
