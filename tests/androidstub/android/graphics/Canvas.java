package android.graphics; public class Canvas { public int calls; public java.util.ArrayList<String> texts=new java.util.ArrayList<String>();
 public void drawRoundRect(RectF r,float a,float b,Paint p){calls++;} public void drawCircle(float x,float y,float r,Paint p){calls++;} public void drawPath(Path p,Paint q){calls++;} public void drawLine(float a,float b,float c,float d,Paint p){calls++;} public void drawRect(RectF r,Paint p){calls++;}
 public void drawText(String s,float x,float y,Paint p){calls++; texts.add(s);} }
