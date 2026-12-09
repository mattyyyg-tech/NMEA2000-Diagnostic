package org.marine.companion;
import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.net.Uri;
import org.json.JSONObject;
import java.net.*;
import java.io.*;
import java.security.MessageDigest;
import java.util.*;
final class AppUpdater {
 private static final String BASE="https://github.com/mattyyyg-tech/NMEA2000-Diagnostic/releases/download/android-latest/";
 static String version(Activity a){try{return a.getPackageManager().getPackageInfo(a.getPackageName(),0).versionName;}catch(Exception e){return "unknown";}}
 static long code(PackageInfo p){return android.os.Build.VERSION.SDK_INT>=28?p.getLongVersionCode():p.versionCode;}
 static void notice(Activity a,String title,String msg){a.runOnUiThread(()->{if(!a.isFinishing()&&!a.isDestroyed())new AlertDialog.Builder(a).setTitle(title).setMessage(msg).setPositiveButton("OK",null).show();});}
 static HttpURLConnection connect(String url)throws Exception{HttpURLConnection c=(HttpURLConnection)new URL(url).openConnection();c.setConnectTimeout(12000);c.setReadTimeout(20000);c.setUseCaches(false);if(c.getResponseCode()!=200){int status=c.getResponseCode();c.disconnect();throw new IOException("Release server HTTP "+status);}if(!"https".equals(c.getURL().getProtocol())){c.disconnect();throw new IOException("Insecure redirect");}return c;}
 static JSONObject manifest()throws Exception{HttpURLConnection c=connect(BASE+"android-update.json");try(InputStream in=c.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){byte[] buf=new byte[4096];int n;while((n=in.read(buf))!=-1){out.write(buf,0,n);if(out.size()>65536)throw new IOException("Invalid update metadata");}return new JSONObject(out.toString("UTF-8"));}finally{c.disconnect();}}
 static void check(Activity a){new Thread(()->{try{JSONObject j=manifest();long installed=code(a.getPackageManager().getPackageInfo(a.getPackageName(),0)),next=j.getLong("versionCode");String v=j.getString("versionName"),notes=j.optString("notes",""),name=j.getString("apk"),hash=j.getString("sha256");
 if(!v.matches("[0-9]+\\.[0-9]+")||!name.equals("Marine-Instruments-v"+v.substring(v.lastIndexOf('.')+1)+".apk")||!hash.matches("[a-fA-F0-9]{64}"))throw new IOException("Invalid update metadata");
 if(next<=installed){notice(a,"Software update","You have the latest available version.");return;}
 a.runOnUiThread(()->{if(!a.isFinishing()&&!a.isDestroyed())new AlertDialog.Builder(a).setTitle("Version "+v+" available").setMessage(notes+"\n\nUpdate only when safely berthed or ashore.").setNegativeButton("Cancel",null).setPositiveButton("Download and install",(d,w)->{
 if(!a.getPackageManager().canRequestPackageInstalls()){new AlertDialog.Builder(a).setTitle("Android installation permission").setMessage("Allow installation from Marine Instruments in Android settings, then check for updates again.").setNegativeButton("Cancel",null).setPositiveButton("Open settings",(dd,ww)->a.startActivity(new Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,Uri.parse("package:"+a.getPackageName())))).show();return;}
 if(a instanceof MainActivity){MainActivity ma=(MainActivity)a;if(ma.gauge.position(ma.gauge.anchorLat,ma.gauge.anchorLon)){notice(a,"Update blocked","Disarm anchor watch first; update only when safe.");return;}}
 download(a,name,hash,next);
 }).show();});
 }catch(Exception e){notice(a,"Update unavailable","Connect to the internet and try again. A verified, permanently signed release may not have been published yet. "+e.getMessage());}},"update-check").start();}
 private static void download(Activity a,String name,String hash,long next){new Thread(()->{File tmp=new File(a.getCacheDir(),"update-"+java.util.UUID.randomUUID()+".part"),dest=new File(a.getCacheDir(),"verified-update.apk");try{
 HttpURLConnection c=connect(BASE+name);MessageDigest md=MessageDigest.getInstance("SHA-256");long total=0;try(InputStream in=c.getInputStream();FileOutputStream out=new FileOutputStream(tmp)){byte[] buf=new byte[8192];int n;while((n=in.read(buf))!=-1){total+=n;if(total>64L*1024*1024)throw new IOException("APK too large");out.write(buf,0,n);md.update(buf,0,n);}}finally{c.disconnect();}
 StringBuilder actual=new StringBuilder();for(byte b:md.digest())actual.append(String.format(Locale.US,"%02x",b&255));if(!actual.toString().equalsIgnoreCase(hash))throw new IOException("Checksum mismatch");
 PackageManager pm=a.getPackageManager();PackageInfo current=pm.getPackageInfo(a.getPackageName(),PackageManager.GET_SIGNATURES),incoming=pm.getPackageArchiveInfo(tmp.getAbsolutePath(),PackageManager.GET_SIGNATURES);
 if(incoming==null||!a.getPackageName().equals(incoming.packageName)||code(incoming)!=next||next<=code(current)||current.signatures==null||incoming.signatures==null||!new HashSet<>(Arrays.asList(current.signatures)).equals(new HashSet<>(Arrays.asList(incoming.signatures))))throw new IOException("APK version, package or signing certificate mismatch; existing app and data remain unchanged");
 if(!tmp.renameTo(dest))throw new IOException("Could not store update");
 a.runOnUiThread(()->{if(a.isFinishing()||a.isDestroyed())return;if(a instanceof MainActivity){MainActivity ma=(MainActivity)a;if(ma.gauge.position(ma.gauge.anchorLat,ma.gauge.anchorLon)){notice(a,"Update blocked","Anchor watch is active.");return;}}try{Intent i=new Intent(Intent.ACTION_VIEW);i.setDataAndType(Uri.parse("content://org.marine.companion.update/update.apk"),"application/vnd.android.package-archive");i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);a.startActivity(i);}catch(Exception e){notice(a,"Installation unavailable",e.getMessage());}});
 }catch(Exception e){notice(a,"Update not installed",e.getMessage());}finally{tmp.delete();}},"update-download").start();}
}
