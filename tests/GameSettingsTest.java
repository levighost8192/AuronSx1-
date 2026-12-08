package com.personal.ps1emu;
import java.util.*;
/** Teste da logica das configuracoes por jogo (sem Android).  sh tests/gamesettings_test.sh */
public class GameSettingsTest {
  static int bad=0, n=0;
  static void ck(String name, boolean ok){ n++; if(!ok){ bad++; System.out.println("FALHOU: "+name); } }
  static class MapStore implements GameSettings.Store { final Map<String,Integer> m=new HashMap<>();
    public boolean has(String k){ return m.containsKey(k); } public int get(String k,int d){ Integer v=m.get(k); return v==null?d:v; }
    public void put(String k,int v){ m.put(k,v); } public void remove(String k){ m.remove(k); } public Set<String> keys(){ return m.keySet(); } }
  static class MapBase implements GameSettings.Base { final Map<String,Object> m=new HashMap<>();
    public boolean getBool(String k,boolean d){ Object v=m.get(k); return v==null?d:(Boolean)v; } public int getInt(String k,int d){ Object v=m.get(k); return v==null?d:(Integer)v; } }
  public static void main(String[] a){
    MapStore st=new MapStore(); MapBase b=new MapBase();
    // 1) sem excecoes = globais (padroes)
    GameSettings.Snap g=GameSettings.global(b); GameSettings.Snap e=GameSettings.effective(b,st,"SCUS-94426");
    ck("padrao igual as globais", g.equals(e)); ck("padroes", !g.fastboot&&g.resolution==0&&g.threads==0&&g.aspect==0&&!g.widescreen&&g.osd==0&&!g.noRightStick&&!g.analogReal&&g.deadzone==1);
    ck("chave nula = globais", GameSettings.effective(b,st,null).equals(g));
    // 2) excecao so de um ajuste; o resto acompanha a global
    GameSettings.set(st,"SCUS-94426",GameSettings.RESOLUTION,3);
    b.m.put("aspect",1); b.m.put("widescreen",true);
    e=GameSettings.effective(b,st,"SCUS-94426");
    ck("override resolucao", e.resolution==3); ck("aspecto acompanha global", e.aspect==1&&e.widescreen);
    GameSettings.Snap o=GameSettings.effective(b,st,"SLUS-00001"); ck("outro jogo nao e afetado", o.resolution==0&&o.aspect==1);
    b.m.put("resolution",5); ck("mudar a global nao desfaz a excecao", GameSettings.effective(b,st,"SCUS-94426").resolution==3);
    ck("jogo sem excecao acompanha a global", GameSettings.effective(b,st,"SLUS-00001").resolution==5);
    // 3) excecao igual a global continua sendo excecao
    GameSettings.set(st,"SCUS-94426",GameSettings.ASPECT,1); b.m.put("aspect",2);
    ck("excecao igual a global persiste", GameSettings.effective(b,st,"SCUS-94426").aspect==1);
    ck("overridden", GameSettings.overridden(st,"SCUS-94426").equals(new HashSet<>(Arrays.asList("resolution","aspect"))));
    // 4) booleanos e mascara
    GameSettings.set(st,"SCUS-94426",GameSettings.FASTBOOT,1); GameSettings.set(st,"SCUS-94426",GameSettings.OSD,5); GameSettings.set(st,"SCUS-94426",GameSettings.NO_RSTICK,1); GameSettings.set(st,"SCUS-94426",GameSettings.ANALOG_REAL,1); GameSettings.set(st,"SCUS-94426",GameSettings.DEADZONE,2); GameSettings.set(st,"SCUS-94426",GameSettings.THREADS,4); GameSettings.set(st,"SCUS-94426",GameSettings.WIDESCREEN,0);
    e=GameSettings.effective(b,st,"SCUS-94426"); ck("fastboot/osd/norstick/analogreal/dz/threads", e.fastboot&&e.osd==5&&e.noRightStick&&e.analogReal&&e.deadzone==2&&e.threads==4); ck("widescreen desligado no jogo mesmo com a global ligada", !e.widescreen);
    GameSettings.set(st,"SCUS-94426",GameSettings.SPEED,250); ck("velocidade do jogo", GameSettings.effective(b,st,"SCUS-94426").speed==250);
    ck("10 ajustes personalizados", GameSettings.overridden(st,"SCUS-94426").size()==10);
    // 5) valores invalidos gravados: caem na global/padrao
    st.put("X|resolution",99); st.put("X|aspect",-4); st.put("X|deadzone",7); st.put("X|osd",255);
    e=GameSettings.effective(b,st,"X"); ck("invalidos usam a global", e.resolution==5&&e.aspect==2&&e.deadzone==1&&e.osd==15);
    b.m.put("resolution",77); b.m.put("rthreads",-1); ck("global invalida vira padrao", GameSettings.global(b).resolution==0&&GameSettings.global(b).threads==0);
    b.m.put("osd",255); ck("osd global limitado a mascara", GameSettings.global(b).osd==15); b.m.remove("osd");
    // velocidade: padrao 100, global, limites 1..300, invalidos
    ck("velocidade padrao 100", GameSettings.global(b).speed==100); b.m.put("speed",175); ck("velocidade global", GameSettings.global(b).speed==175&&GameSettings.effective(b,st,"Y").speed==175);
    b.m.put("speed",0); ck("global 0 invalida", GameSettings.global(b).speed==100); b.m.put("speed",301); ck("global 301 invalida", GameSettings.global(b).speed==100);
    b.m.put("speed",1); ck("global 1 valida", GameSettings.global(b).speed==1); b.m.put("speed",300); ck("global 300 valida", GameSettings.global(b).speed==300);
    st.put("Z|speed",9999); ck("excecao invalida cai na global", GameSettings.effective(b,st,"Z").speed==300); st.put("Z|speed",1); ck("excecao 1%", GameSettings.effective(b,st,"Z").speed==1); b.m.remove("speed");
    // 6) reset
    GameSettings.reset(st,"SCUS-94426"); ck("reset apaga as excecoes", !GameSettings.hasAny(st,"SCUS-94426")&&GameSettings.overridden(st,"SCUS-94426").isEmpty());
    ck("reset nao mexe em outros jogos", GameSettings.hasAny(st,"X"));
    GameSettings.reset(st,null); GameSettings.set(st,null,"resolution",1); ck("chave nula e ignorada", !st.has("null|resolution"));
    // 7) chave: serial x arquivo, migracao
    MapStore s2=new MapStore(); String fk=GameSettings.fileKey("Final Fantasy VII (Disc 1).chd"); ck("chave de arquivo segura", fk.equals("n_final_fantasy_vii__disc_1_.chd"));
    ck("sem serial usa o arquivo", GameSettings.keyFor(s2,null,null,"Final Fantasy VII (Disc 1).chd").equals(fk));
    ck("serial vazio usa o arquivo", GameSettings.keyFor(s2,"  ","","Final Fantasy VII (Disc 1).chd").equals(fk));
    GameSettings.set(s2,fk,"resolution",2); GameSettings.set(s2,fk,"aspect",1);
    String k=GameSettings.keyFor(s2,"SCUS-94163",null,"Final Fantasy VII (Disc 1).chd");
    ck("serial passa a ser a chave", k.equals("SCUS-94163")); ck("excecoes migradas", s2.get("SCUS-94163|resolution",-1)==2&&s2.get("SCUS-94163|aspect",-1)==1);
    ck("chave antiga limpa", !GameSettings.hasAny(s2,fk));
    GameSettings.set(s2,fk,"resolution",4); k=GameSettings.keyFor(s2,"SCUS-94163",null,"Final Fantasy VII (Disc 1).chd");
    ck("nao sobrescreve o que o serial ja tem", s2.get("SCUS-94163|resolution",-1)==2);
    // serial da biblioteca (alt) diferente do lido do disco
    MapStore s3=new MapStore(); GameSettings.set(s3,"SLES-00001","resolution",3);
    k=GameSettings.keyFor(s3,"SLES-00002","SLES-00001","x.bin"); ck("serial do disco manda; excecoes do alt migram", k.equals("SLES-00002")&&s3.get("SLES-00002|resolution",-1)==3);
    // 8) ordem inversa: configurou com serial conhecido, depois jogou: mesma chave
    MapStore s4=new MapStore(); String k1=GameSettings.keyFor(s4,"SCUS-1",null,"a.bin"); GameSettings.set(s4,k1,"resolution",2); String k2=GameSettings.keyFor(s4,"SCUS-1","SCUS-1","a.bin");
    ck("mesma chave antes e depois", k1.equals(k2)&&s4.get(k2+"|resolution",-1)==2);
    // 9) copia/igualdade do Snap
    GameSettings.Snap c=g.copy(); ck("copy igual", c.equals(g)); c.resolution=2; ck("copy independente", !c.equals(g));
    System.out.println(bad==0?"OK: "+n+" verificacoes, 0 falhas":"FALHAS: "+bad+" de "+n); System.exit(bad==0?0:1); } }
