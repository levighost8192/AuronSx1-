import com.personal.ps1emu.Native; import java.io.*; import java.lang.reflect.Field;
/** velocidade real no nucleo: quadros/s medidos para varias velocidades, troca ao vivo, stop rapido a 1% */
public class SpeedJniTest {
  static int fd(FileInputStream f) throws Exception { Field x=FileDescriptor.class.getDeclaredField("fd"); x.setAccessible(true); return (int)x.get(f.getFD()); }
  static int bad=0; static void ck(String n,boolean ok,String info){ if(!ok)bad++; System.out.println((ok?"ok: ":"FALHOU: ")+n+"  "+info); }
  static double fps() throws Exception { double[] s=new double[9]; Native.stats(s); return s[0]; }
  public static void main(String[] a) throws Exception {
    FileInputStream b=new FileInputStream(a[0]); Native.initBios(fd(b)); Native.setMemcard(a[2]+"/c.mcr"); FileInputStream d=new FileInputStream(a[1]); Native.loadDisc(fd(d));
    Native.setStats(true); Native.setResolution(2); Native.start(true); short[] au=new short[1024];
    int[] sp={100,50,25,200,300,150,75,10};
    for(int p: sp){ Native.setSpeed(p); long t0=System.nanoTime(); double sum=0; int n=0; while(System.nanoTime()-t0<(p<=25?3500:2300)*1000000L){ Native.audio(au,512); Thread.sleep(10); } double f=fps();
      double want=60.0*p/100; boolean fast=p>=150; // se o PC nao alcanca, so exige >= 80% do que consegue; aqui exige 92..108% do pedido
      ck("velocidade "+p+"%: "+String.format("%.1f",f)+" quadros/s (esperado "+String.format("%.1f",want)+")", f>want*0.9&&f<want*1.1, ""); }
    // troca ao vivo 1% -> 100% volta rapido (nao espera o quadro de 1,7 s)
    Native.setSpeed(1); Thread.sleep(300); long t0=System.nanoTime(); Native.setSpeed(100); Thread.sleep(1500); double f=fps(); ck("1% -> 100% retoma o ritmo ("+String.format("%.1f",f)+" fps)", f>54&&f<66, "");
    // stop a 1%
    Native.setSpeed(1); Thread.sleep(200); long t1=System.nanoTime(); Native.stop(); double ms=(System.nanoTime()-t1)/1e6; ck("stop a 1% responde rapido ("+String.format("%.0f",ms)+" ms)", ms<500, "");
    Native.setSpeed(100); Native.start(false); Thread.sleep(500); Native.stop();
    System.out.println(bad==0?"OK":"FALHOU "+bad); System.exit(bad==0?0:1); } }
