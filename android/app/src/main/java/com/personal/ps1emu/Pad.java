package com.personal.ps1emu;
/** Estado do controle PS1 (bit = 0 quando pressionado) e dos analogicos do DualShock.
 *  O app emula SEMPRE um DualShock (o tipo nunca muda durante o jogo). O botao redondo da tela e o "botao Analog" do controle:
 *  {@link #setAnalog} so avisa o nucleo que o usuario quer o modo analogico (o jogo decide o que ve) e escolhe o que a tela mostra (cruz ou analogicos).
 *  Os analogicos do gamepad fisico sao sempre enviados; se o jogo ve um controle digital, o nucleo transforma o analogico esquerdo em cruz. */
public final class Pad {
    public static final int SELECT=1<<0, L3=1<<1, R3=1<<2, START=1<<3, UP=1<<4, RIGHT=1<<5, DOWN=1<<6, LEFT=1<<7,
        L2=1<<8, R2=1<<9, L1=1<<10, R1=1<<11, TRIANGLE=1<<12, CIRCLE=1<<13, CROSS=1<<14, SQUARE=1<<15;
    private static int touch=0, hwKeys=0, hwAxes=0;         // bits "pressionado": toque, teclas do gamepad, eixos/gatilhos/hat do gamepad
    private static boolean analog=false;                    // false = a tela mostra a cruz; true = a tela mostra os analogicos (e o Analog do DualShock esta pedido)
    private static final float[] ts=new float[4], hs=new float[4];   // analogicos -1..1: {esq X, esq Y, dir X, dir Y}; Y positivo = para baixo
    private static float hwDead=0.12f;                      // zona morta radial do gamepad fisico (fracao do curso)
    private static final float HW_SAT=0.95f;                // acima disso o analogico fisico ja conta como curso total
    public static synchronized void setTouch(int pressed){ touch=pressed; push(); }
    /** botoes derivados dos eixos do gamepad fisico (hat, gatilhos) */
    public static synchronized void setHw(int pressed){ hwAxes=pressed; push(); }
    /** solta tudo que veio do gamepad fisico (usado quando o controle desconecta com botao/analogico pressionado) */
    public static synchronized void clearHw(){ hwKeys=0; hwAxes=0; java.util.Arrays.fill(hs,0f); push(); }
    public static synchronized void hwBit(int bit,boolean down){ hwKeys=down?(hwKeys|bit):(hwKeys&~bit); push(); }
    /** "botao Analog" / alterna a tela entre cruz (false) e analogicos (true). NAO troca o tipo do controle que o jogo ve. */
    public static synchronized void setAnalog(boolean on){ analog=on; if(!on)java.util.Arrays.fill(ts,0f); Native.setAnalogRequest(on); push(); }
    public static synchronized boolean isAnalog(){ return analog; }
    /** jogos antigos de Dual Analog (que so olham o ID do controle): o botao Analog muda o ID de verdade mesmo sem o jogo falar com o DualShock */
    public static synchronized void setAnalogReal(boolean on){ Native.setAnalogReal(on); }
    /** zona morta radial do gamepad fisico (0.05..0.4) */
    public static synchronized void setDeadzone(float dz){ hwDead=Math.max(0.05f,Math.min(0.4f,dz)); }
    private static boolean noRight=false;               // opcao "desativar segundo analogico": o analogico direito (toque e gamepad) fica sempre parado
    public static synchronized void setRightStickDisabled(boolean off){ noRight=off; if(off){ ts[2]=ts[3]=hs[2]=hs[3]=0f; } push(); }
    public static synchronized boolean isRightStickDisabled(){ return noRight; }
    /** analogicos da tela, ja com a zona morta aplicada pelo TouchControls */
    public static synchronized void setTouchSticks(float lx,float ly,float rx,float ry){ ts[0]=lx; ts[1]=ly; ts[2]=noRight?0f:rx; ts[3]=noRight?0f:ry; push(); }
    /** analogicos CRUS do gamepad fisico (-1..1); a zona morta radial e aplicada aqui */
    public static synchronized void setHwSticks(float lx,float ly,float rx,float ry){
        float[] o=new float[2];
        PadMath.radial(lx,ly,hwDead,HW_SAT,o); hs[0]=o[0]; hs[1]=o[1];
        if(noRight){ hs[2]=hs[3]=0f; } else { PadMath.radial(rx,ry,hwDead,HW_SAT,o); hs[2]=o[0]; hs[3]=o[1]; }
        push(); }
    /** de cada analogico vale o vetor (toque ou gamepad) que estiver mais inclinado, nao eixo por eixo */
    private static int axis(int i,boolean y){
        int a=y?i*2+1:i*2; int b=y?i*2:i*2+1; float t=ts[a],h=hs[a];
        float lt=ts[i*2]*ts[i*2]+ts[i*2+1]*ts[i*2+1], lh=hs[i*2]*hs[i*2]+hs[i*2+1]*hs[i*2+1];
        return PadMath.toByte(lt>=lh?t:h); }
    private static void push(){
        int pressed=touch|hwKeys|hwAxes;   // L3/R3 so aparecem para o jogo quando o controle esta em modo analogico (o nucleo esconde no modo digital)
        Native.setPad(~pressed&0xffff);
        Native.setSticks(axis(0,false),axis(0,true),axis(1,false),axis(1,true)); }
}
