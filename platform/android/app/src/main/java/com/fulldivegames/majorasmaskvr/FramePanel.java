package com.fulldivegames.majorasmaskvr;
import android.graphics.*;
/** Software-only text, presented by the native OpenXR quad. UI-thread owned. */
final class FramePanel {
 private String title="Starting Majora's Mask VR";
 private String[] labels=new String[0]; private Runnable[] actions=new Runnable[0];
 private int selected,generation;
 void show(String heading,String[] entries,Runnable[] callbacks){
  if(entries.length!=callbacks.length)throw new IllegalArgumentException("Menu actions");
  title=heading;labels=entries;actions=callbacks;selected=0;draw();
 }
 void input(int direction,boolean select,int expected){
  if(expected!=generation||labels.length==0)return;
  if(direction!=0){selected=Math.max(0,Math.min(labels.length-1,selected+direction));draw();}
  else if(select)actions[selected].run();
 }
 private String fit(String text,Paint p,float width){
  if(p.measureText(text)<=width)return text;
  int end=text.length();while(end>0&&p.measureText(text.substring(0,end)+"…")>width)--end;
  return text.substring(0,end)+"…";
 }
 private void draw(){
  Bitmap image=Bitmap.createBitmap(1024,768,Bitmap.Config.ARGB_8888);
  Canvas c=new Canvas(image);c.drawColor(Color.rgb(12,18,30));
  Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);p.setTypeface(Typeface.create(Typeface.SANS_SERIF,Typeface.BOLD));
  p.setTextSize(29);p.setColor(Color.WHITE);c.drawText(fit(title,p,940),40,56,p);
  p.setTypeface(Typeface.create(Typeface.SANS_SERIF,Typeface.NORMAL));p.setTextSize(26);
  int first=selected/8*8;
  for(int i=first;i<labels.length&&i<first+8;++i){int y=100+(i-first)*70;
   if(i==selected){p.setColor(Color.rgb(45,78,125));c.drawRect(24,y-5,1000,y+53,p);}
   p.setColor(Color.WHITE);c.drawText(fit((i==selected?"> ":"  ")+labels[i],p,930),40,y+33,p);
  }
  p.setTextSize(22);p.setColor(Color.rgb(190,210,240));
  c.drawText("Thumbstick up/down • Trigger or A/X to choose",40,725,p);
  int[] pixels=new int[1024*768];image.getPixels(pixels,0,1024,0,0,1024,768);image.recycle();
  GameActivity.nativeFramePixels(pixels,++generation);
 }
}
