package com.fulldivegames.majorasmaskvr;
import android.app.Service;
import android.content.Intent;
import android.os.*;
import java.io.FileInputStream;
/** Exporter process-global state must never enter the OpenXR/game process. */
public final class FrameRomImportService extends Service {
 private boolean started;
 @Override public IBinder onBind(Intent intent){return null;}
 @Override public int onStartCommand(Intent intent,int flags,int id){
  if(started||intent==null)return START_NOT_STICKY;started=true;
  ResultReceiver result=intent.getParcelableExtra("result");String path=intent.getStringExtra("path");
  new Thread(()->{try{
   RomExtractor.run(this,new FileInputStream(path),text->send(result,0,text));send(result,1,"ROM imported");
  }catch(Throwable e){send(result,-1,e.getMessage()==null?e.getClass().getSimpleName():e.getMessage());}
  finally{stopSelf();}},"MMVR-Frame-import").start();
  return START_NOT_STICKY;
 }
 private void send(ResultReceiver target,int code,String text){if(target==null)return;Bundle data=new Bundle();data.putString("text",text);target.send(code,data);}
 @Override public void onDestroy(){super.onDestroy();android.os.Process.killProcess(android.os.Process.myPid());}
}
