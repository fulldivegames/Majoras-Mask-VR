package com.fulldivegames.majorasmaskvr;

import android.Manifest;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.*;
import java.io.*;
import java.nio.file.*;
import java.util.*;
import org.json.JSONObject;

/** ROM-independent setup. All menus and callbacks are owned by the Activity UI thread. */
final class FrameStartup {
 private final GameActivity activity;
 private final FramePanel panel=new FramePanel();
 private final Handler ui=new Handler(Looper.getMainLooper());
 private File root;
 private boolean busy,closed,gameStarted;
 private int attempt;
 FrameStartup(GameActivity activity){this.activity=activity;}
 void start(){
  busy=true;show("Preparing Majora's Mask VR…",new String[0],new Runnable[0]);
  new Thread(()->{try{
   File selected=activity.getExternalFilesDir(null);
   if(selected==null||(!selected.isDirectory()&&!selected.mkdirs()))throw new IOException("App storage unavailable; restore storage and relaunch.");
   File probe=File.createTempFile("frame-storage-",".tmp",selected);if(!probe.delete())throw new IOException("App storage is not writable");
   JSONObject bundled=new JSONObject(SetupActivity.read(activity.getAssets().open("bundled-assets.json")));
   for(String name:new String[]{"2ship.o2r","gamecontrollerdb.txt","version.json"}){
    File target=new File(selected,name);
    if(!target.isFile()||!SetupActivity.sha(target).equals(bundled.getString(name))){
     File stage=new File(selected,name+".pending");SetupActivity.copy(activity.getAssets().open(name),stage,256L*1024*1024);
     if(!SetupActivity.sha(stage).equals(bundled.getString(name)))throw new IOException("Bundled resource verification failed: "+name);
     Files.move(stage.toPath(),target.toPath(),StandardCopyOption.REPLACE_EXISTING,StandardCopyOption.ATOMIC_MOVE);
    }
   }
   new File(selected,"mods").mkdirs();new File(selected,"saves").mkdirs();
   try{SharedStorage.sync(activity);}catch(Exception e){android.util.Log.w("MMVR-Frame","Keeping cached packs",e);}
   ui.post(()->{if(closed)return;root=selected;busy=false;checkExisting();});
  }catch(Exception e){ui.post(()->fail(e));}},"MMVR-Frame-prepare").start();
 }
 private void show(String text,String[] labels,Runnable[] actions){if(!closed&&!gameStarted)panel.show(text,labels,actions);}
 private void fail(Throwable e){busy=false;android.util.Log.e("MMVR-Frame","Setup",e);show("Setup: "+message(e),new String[]{"Try again","Close game"},new Runnable[]{this::start,activity::finish});}
 private static String message(Throwable e){return e.getMessage()==null?e.getClass().getSimpleName():e.getMessage();}
 private void checkExisting(){
  if(root==null)return;
  File archive=new File(root,"mm.o2r");
  if(archive.isFile())try{ArchivePolicy.verify(archive,new File(root,"2ship.o2r"));ready();return;}catch(Exception e){android.util.Log.w("MMVR-Frame","Existing archive rejected",e);}
  home();
 }
 private void ready(){
  if(closed||busy)return;
  try{ArchivePolicy.verify(new File(root,"mm.o2r"),new File(root,"2ship.o2r"));
   show("Game files verified. Starting VR…",new String[0],new Runnable[0]);GameActivity.nativeFrameReady(root.getCanonicalPath());
  }catch(Exception e){fail(e);}
 }
 private void home(){
  if(closed||busy||root==null)return;
  show("Choose your legally dumped MM ROM or mm.o2r",new String[]{"Browse Downloads","Browse shared storage","Browse app files","Grant access to Downloads","Close game"},new Runnable[]{
   ()->browse(android.os.Environment.getExternalStoragePublicDirectory(android.os.Environment.DIRECTORY_DOWNLOADS)),
   ()->browse(android.os.Environment.getExternalStorageDirectory()),()->browse(root),
   ()->activity.requestPermissions(new String[]{Manifest.permission.READ_EXTERNAL_STORAGE},904),activity::finish});
 }
 void permissionResult(){home();}
 void input(int direction,boolean select,int generation){if(!closed&&!gameStarted)panel.input(direction,select,generation);}
 private void browse(File boundary){
  try{File canonical=boundary.getCanonicalFile();directory(canonical,canonical);}catch(Exception e){browserError(e);}
 }
 private boolean allowed(File boundary,File file)throws IOException{
  return file.getCanonicalFile().toPath().startsWith(boundary.getCanonicalFile().toPath());
 }
 private void directory(File boundary,File folder){
  if(busy||closed)return;
  try{
   if(!allowed(boundary,folder))throw new IOException("Folder is outside selected location");
   File[] files=folder.listFiles();if(files==null)throw new IOException("Cannot read folder. Select Grant access to Downloads, or copy a ROM into app files.");
   Arrays.sort(files,Comparator.comparing((File f)->!f.isDirectory()).thenComparing(File::getName,String.CASE_INSENSITIVE_ORDER));
   List<String> labels=new ArrayList<>();List<Runnable> actions=new ArrayList<>();
   labels.add("[Back to locations]");actions.add(this::home);
   if(!folder.equals(boundary)){labels.add("[.. Parent folder]");actions.add(()->directory(boundary,folder.getParentFile()));}
   for(File candidate:files){
    if(!allowed(boundary,candidate))continue;
    if(candidate.isDirectory()){labels.add("["+candidate.getName()+"]");actions.add(()->directory(boundary,candidate));}
    else if(supported(candidate.getName())){labels.add(candidate.getName());actions.add(()->importFile(candidate));}
   }
   if(labels.size()<=2){labels.add("Refresh folder");actions.add(()->directory(boundary,folder));}
   show(folder.getPath(),labels.toArray(new String[0]),actions.toArray(new Runnable[0]));
  }catch(Exception e){browserError(e);}
 }
 private static boolean supported(String name){String n=name.toLowerCase(Locale.ROOT);return n.endsWith(".z64")||n.endsWith(".n64")||n.endsWith(".v64")||n.equals("mm.o2r");}
 private void browserError(Exception e){show(message(e),new String[]{"Back to locations"},new Runnable[]{this::home});}
 private void importFile(File source){
  if(busy||closed)return;busy=true;final int serial=++attempt;
  if(source.getName().equalsIgnoreCase("mm.o2r")){
   show("Verifying and importing archive…",new String[0],new Runnable[0]);
   new Thread(()->{File stage=new File(root,"mm.o2r.frame-pending");try{
    SetupActivity.copy(new FileInputStream(source),stage,2L*1024*1024*1024);ArchivePolicy.verify(stage,new File(root,"2ship.o2r"));
    Files.move(stage.toPath(),new File(root,"mm.o2r").toPath(),StandardCopyOption.REPLACE_EXISTING,StandardCopyOption.ATOMIC_MOVE);
    ui.post(()->complete(serial,null));
   }catch(Exception e){stage.delete();ui.post(()->complete(serial,e));}},"MMVR-Frame-archive").start();return;
  }
  ResultReceiver result=new ResultReceiver(ui){@Override protected void onReceiveResult(int code,Bundle data){
   if(closed||serial!=attempt)return;
   String text=data==null?"Import status unavailable":data.getString("text","");
   if(code==0)show(text,new String[]{"Cancel import"},new Runnable[]{()->cancelImport()});
   else complete(serial,code==1?null:new IOException(text));
  }};
  show("Validating and extracting your ROM…",new String[]{"Cancel import"},new Runnable[]{()->cancelImport()});
  try{activity.startService(new Intent(activity,FrameRomImportService.class).putExtra("path",source.getCanonicalPath()).putExtra("result",result));}
  catch(Exception e){complete(serial,e);}
 }
 private void complete(int serial,Throwable error){if(closed||serial!=attempt)return;busy=false;if(error!=null){show("Import: "+message(error),new String[]{"Choose another file"},new Runnable[]{this::home});}else ready();}
 private void cancelImport(){++attempt;activity.stopService(new Intent(activity,FrameRomImportService.class));busy=false;home();}
 void starting(){gameStarted=true;}
 void close(){closed=true;++attempt;if(busy)activity.stopService(new Intent(activity,FrameRomImportService.class));}
}
