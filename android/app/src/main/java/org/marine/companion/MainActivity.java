package org.marine.companion;
import android.app.Activity;
import android.os.Bundle;
import android.net.*;
import android.content.Context;
import android.graphics.*;
import android.view.*;
import org.json.JSONObject;
import java.net.*;
import java.io.*;
import java.util.Locale;
import java.util.concurrent.*;

public class MainActivity extends Activity {
 volatile JSONObject data=new JSONObject(); volatile long received=0; volatile boolean running=true;
 ScheduledExecutorService worker; Gauge gauge;
 @Override public void onCreate(Bundle b){super.onCreate(b);getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);getWindow().getDecorView().setSystemUiVisibility(5894);gauge=new Gauge(this);setContentView(gauge);worker=Executors.newSingleThreadScheduledExecutor();worker.scheduleWithFixedDelay(this::poll,0,200,TimeUnit.MILLISECONDS);}
 void poll(){HttpURLConnection c=null;try{
 ConnectivityManager cm=(ConnectivityManager)getSystemService(CONNECTIVITY_SERVICE);Network wifi=null;
 for(Network n:cm.getAllNetworks()){NetworkCapabilities cap=cm.getNetworkCapabilities(n);if(cap!=null&&cap.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)){wifi=n;break;}}
 if(wifi==null)return;
 c=(HttpURLConnection)wifi.openConnection(new URL("http://192.168.4.1/data.json"));c.setConnectTimeout(1000);c.setReadTimeout(1000);c.setUseCaches(false);
 try(InputStream in=c.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){byte[] buf=new byte[1024];int k;while((k=in.read(buf))!=-1){out.write(buf,0,k);if(out.size()>16384)throw new IOException("payload");}JSONObject j=new JSONObject(out.toString("UTF-8"));if("marine-instruments-1".equals(j.optString("protocol"))){data=j;received=android.os.SystemClock.elapsedRealtime();}}
 }catch(Exception ignored){}finally{if(c!=null)c.disconnect();}}
 @Override protected void onDestroy(){running=false;if(worker!=null)worker.shutdownNow();super.onDestroy();}
 class Gauge extends View {
 Paint p=new Paint(3); int page=0; float down; JSONObject frame; boolean fresh;
 String[] names={"APPARENT WIND","TRUE WIND","COMPASS","SPEED / DEPTH","ENVIRONMENT"};
 Gauge(Context c){super(c);}
 double val(String key){return fresh?frame.optDouble(key,Double.NaN):Double.NaN;}
 String fmt(double v,int decimals){return Double.isFinite(v)?String.format(Locale.US,"%."+decimals+"f",v):"--";}
 void txt(Canvas c,String s,float x,float y,float size,int color){p.setStyle(Paint.Style.FILL);p.setColor(color);p.setTypeface(Typeface.create("sans-serif",Typeface.BOLD));p.setTextAlign(Paint.Align.CENTER);p.setTextSize(size);c.drawText(s,x,y,p);}
 void line(Canvas c,float x,float y,float xx,float yy,int color,float width){p.setColor(color);p.setStrokeWidth(width);c.drawLine(x,y,xx,yy,p);}
 void ring(Canvas c,boolean wind,double angle){float x=240,y=245,r=201;p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(5);p.setColor(0xff8999a8);c.drawCircle(x,y,r,p);p.setStyle(Paint.Style.FILL);
 for(int i=0;i<360;i+=10){double a=Math.toRadians(i);float si=(float)Math.sin(a),co=(float)Math.cos(a);int col=wind?(i<180?0xff43c986:0xffe35a55):Color.WHITE;float inner=i%30==0?177:190;line(c,x+si*inner,y-co*inner,x+si*r,y-co*r,col, i%30==0?3:1);if(i%30==0){String s=wind?Integer.toString(i>180?360-i:i):Integer.toString(i);txt(c,s,x+si*155,y-co*155+7,20,Color.WHITE);}}
 if(Double.isFinite(angle)){double a=Math.toRadians(angle);float si=(float)Math.sin(a),co=(float)Math.cos(a);line(c,x+si*95,y-co*95,x+si*178,y-co*178,0xffffd530,8);}}
 @Override protected void onDraw(Canvas c){super.onDraw(c);c.drawColor(Color.BLACK);frame=data;fresh=received>0&&android.os.SystemClock.elapsedRealtime()-received<5000;float scale=Math.min(getWidth(),getHeight())/480f;c.save();c.translate((getWidth()-480*scale)/2,(getHeight()-480*scale)/2);c.scale(scale,scale);txt(c,names[page],240,29,23,Color.WHITE);
 if(page<2){String prefix=page==0?"a":"t";ring(c,true,val(prefix+"wa_deg"));txt(c,fmt(val(prefix+"ws_m_s")*1.94384449,1),240,260,82,Color.WHITE);txt(c,"KNOTS",240,291,22,Color.WHITE);}
 else if(page==2){double h=val("heading_deg");ring(c,false,h);txt(c,fmt(h,0)+"°",240,265,72,Color.WHITE);txt(c,"MAGNETIC",240,300,22,Color.WHITE);}
 else if(page==3){txt(c,"SOG / KNOTS",240,95,26,Color.WHITE);txt(c,fmt(val("sog_m_s")*1.94384449,1),240,185,90,Color.WHITE);txt(c,"DEPTH AT TRANSDUCER / M",240,275,23,Color.WHITE);txt(c,fmt(val("depth_transducer_m"),1),240,370,90,Color.WHITE);}
 else {txt(c,fmt(val("pressure_hpa"),1)+" hPa",240,135,52,Color.WHITE);txt(c,fmt(val("temperature_c"),1)+" °C",240,245,52,Color.WHITE);txt(c,fmt(val("humidity_pct"),0)+" % RH",240,355,52,Color.WHITE);}
 txt(c,fresh?"LIVE • SWIPE":"NO LIVE DATA • CONNECT TO MARINE WI-FI",240,473, fresh?16:17,fresh?0xff43c986:0xffffd530);c.restore();if(running)postInvalidateDelayed(200);}
 @Override public boolean onTouchEvent(android.view.MotionEvent e){if(e.getAction()==0){down=e.getX();return true;}if(e.getAction()==1){float dx=e.getX()-down;if(Math.abs(dx)>30){page=(page+(dx<0?1:4))%5;invalidate();}return true;}return true;}
 }
}
