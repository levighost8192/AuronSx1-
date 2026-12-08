package android.view; import android.content.Context;
public class View { public Context ctx; public int inval; public java.util.ArrayList<Object[]> delayed=new java.util.ArrayList<Object[]>(); public long now;
 public View(Context c){ ctx=c; } public android.content.res.Resources getResources(){ return ctx.getResources(); } public void setBackgroundColor(int c){} public void invalidate(){ inval++; }
 public boolean postDelayed(Runnable r,long ms){ delayed.add(new Object[]{r, now+ms}); return true; } public boolean removeCallbacks(Runnable r){ for(int i=delayed.size()-1;i>=0;i--) if(delayed.get(i)[0]==r) delayed.remove(i); return true; }
 /** teste: avanca o relogio e executa o que venceu */ public void advance(long ms){ now+=ms; boolean any=true; while(any){ any=false; for(int i=0;i<delayed.size();i++){ Object[] d=delayed.get(i); if((Long)d[1]<=now){ delayed.remove(i); ((Runnable)d[0]).run(); any=true; break; } } } }
 protected void onDraw(android.graphics.Canvas c){} protected void onSizeChanged(int w,int h,int a,int b){} public boolean onTouchEvent(MotionEvent e){return true;} }
