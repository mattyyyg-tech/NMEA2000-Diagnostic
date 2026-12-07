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
 static final class Snapshot { final JSONObject data; final long received; Snapshot(JSONObject d,long t){data=d;received=t;} }
 volatile Snapshot snapshot=new Snapshot(new JSONObject(),0); long lastUptime=-1; volatile boolean running=true;
 ScheduledExecutorService worker; Gauge gauge;
 @Override public void onCreate(Bundle b){super.onCreate(b);getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);getWindow().getDecorView().setSystemUiVisibility(5894);gauge=new Gauge(this);setContentView(gauge);worker=Executors.newSingleThreadScheduledExecutor();worker.scheduleWithFixedDelay(this::poll,0,200,TimeUnit.MILLISECONDS);}
 void poll(){HttpURLConnection c=null;try{
 ConnectivityManager cm=(ConnectivityManager)getSystemService(CONNECTIVITY_SERVICE);Network wifi=null;
 for(Network n:cm.getAllNetworks()){NetworkCapabilities cap=cm.getNetworkCapabilities(n);if(cap!=null&&cap.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)){wifi=n;break;}}
 if(wifi==null)return;
 c=(HttpURLConnection)wifi.openConnection(new URL("http://192.168.4.1/data.json"));c.setConnectTimeout(1000);c.setReadTimeout(1000);c.setUseCaches(false);c.setInstanceFollowRedirects(false);
 try(InputStream in=c.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){byte[] buf=new byte[1024];int k;while((k=in.read(buf))!=-1){out.write(buf,0,k);if(out.size()>16384)throw new IOException("payload");}JSONObject j=new JSONObject(out.toString("UTF-8"));if("marine-instruments-1".equals(j.optString("protocol"))){long uptime=j.optLong("uptime_ms",-1);if(uptime>=0 && uptime!=lastUptime){lastUptime=uptime;snapshot=new Snapshot(j,android.os.SystemClock.elapsedRealtime());}}}
 }catch(Exception ignored){}finally{if(c!=null)c.disconnect();}}
 @Override protected void onDestroy(){running=false;if(worker!=null)worker.shutdownNow();super.onDestroy();}
 class Gauge extends View {
 Paint p=new Paint(3); int page=0; float down,downY; JSONObject frame; boolean fresh;
 String[] names={"APPARENT WIND","TRUE WIND","COMPASS","SPEED / DEPTH","ENVIRONMENT"};
 final double[] history=new double[600]; int historyIndex=0,historyCount=0,historyMinutes=3; long lastDepthSample=0; double keelOffset=Double.NaN;
 Gauge(Context c){super(c);historyMinutes=getPreferences(0).getInt("historyMinutes",3);keelOffset=Double.longBitsToDouble(getPreferences(0).getLong("keelOffset",Double.doubleToLongBits(Double.NaN)));}
 void historySettings(){String[] labels={"1 minute","2 minutes","3 minutes","10 minutes"};int[] mins={1,2,3,10};new android.app.AlertDialog.Builder(MainActivity.this).setTitle("Graph history").setItems(labels,(d,i)->{historyMinutes=mins[i];getPreferences(0).edit().putInt("historyMinutes",historyMinutes).apply();}).show();}
 void depthSettings(){android.widget.EditText e=new android.widget.EditText(MainActivity.this);e.setInputType(8194|4096);if(Double.isFinite(keelOffset))e.setText(Double.toString(keelOffset));new android.app.AlertDialog.Builder(MainActivity.this).setTitle("Transducer to keel offset (m)").setMessage("Negative if keel is below sensor. Clearance = raw depth + offset.").setView(e).setNeutralButton("History",(d,w)->historySettings()).setNegativeButton("Cancel",null).setPositiveButton("Save",(d,w)->{try{double v=Double.parseDouble(e.getText().toString());if(!Double.isFinite(v)||Math.abs(v)>10)throw new IllegalArgumentException();keelOffset=v;getPreferences(0).edit().putLong("keelOffset",Double.doubleToLongBits(v)).apply();historyCount=0;}catch(Exception ex){android.widget.Toast.makeText(MainActivity.this,"Enter an offset between -10 and 10 m",0).show();}}).show();}
 void sampleDepth(){long now=android.os.SystemClock.elapsedRealtime();if(now-lastDepthSample<1000)return;lastDepthSample=now;history[historyIndex]=val("depth_transducer_m");historyIndex=(historyIndex+1)%history.length;historyCount=Math.min(history.length,historyCount+1);}
 void depth(Canvas c){int cyan=0xff00cfe8,muted=0xffa1b5c9;p.setStyle(Paint.Style.FILL);p.setColor(0xff050d16);c.drawRect(0,0,480,480,p);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);p.setColor(cyan);c.drawRoundRect(1,1,479,479,8,8,p);p.setStyle(Paint.Style.FILL);
 double sog=val("sog_m_s")*1.94384449,raw=val("depth_transducer_m"),clearance=raw+keelOffset;
 centered(c,"SPEED OVER GROUND",240,25,24,Color.WHITE);centered(c,fmt(sog,1),240,91,72,Color.WHITE);centered(c,"GPS / kn",240,139,16,muted);
 p.setColor(0xff153448);c.drawRect(40,169,440,183,p);if(Double.isFinite(sog)){p.setColor(0xff00d7f0);c.drawRect(40,169,40+400*(float)Math.max(0,Math.min(1,sog/12)),183,p);}for(int i=0;i<=6;i++)centered(c,Integer.toString(i*2),40+i*400/6,154,16,muted);
 line(c,4,200,476,200,cyan,2);centered(c,"DEPTH BELOW KEEL",240,223,24,Color.WHITE);centered(c,fmt(clearance,1),240,282,72,Double.isFinite(clearance)&&clearance<=1?0xffff3838:Color.WHITE);centered(c,!Double.isFinite(keelOffset)?"SET KEEL OFFSET":!Double.isFinite(raw)?"NO DEPTH DATA":"m",240,327,16,muted);
 p.setColor(0xff071722);c.drawRect(60,339,470,455,p);int visible=Math.min(historyCount,historyMinutes*60);double max=5;for(int i=0;i<visible;i++){double v=history[(historyIndex-visible+i+600)%600]+keelOffset;if(Double.isFinite(v))max=Math.max(max,v<=5?5:Math.ceil(v/10)*10);}
 for(int i=0;i<4;i++){float y=339+i*116/3f;line(c,60,y,470,y,0xff285166,1);centered(c,fmt(max*i/3,1),29,Math.max(345,Math.min(455,y)),16,muted);}
 if(Double.isFinite(keelOffset)){for(int i=1;i<visible;i++){double a=history[(historyIndex-visible+i-1+600)%600]+keelOffset,b=history[(historyIndex-visible+i+600)%600]+keelOffset;if(Double.isFinite(a)&&Double.isFinite(b)){float x=470-(visible-i)*410f/(historyMinutes*60-1),xx=x+410f/(historyMinutes*60-1);line(c,x,339+116*(float)Math.max(0,Math.min(1,a/max)),xx,339+116*(float)Math.max(0,Math.min(1,b/max)),b<=1?0xffff3838:0xff00d7f0,2);}}}
 centered(c,fresh?historyMinutes+" min | Auto range":"NO LIVE DATA",240,470,16,fresh?muted:0xffffbb45);
 }
 double val(String key){return fresh?frame.optDouble(key,Double.NaN):Double.NaN;}
 String fmt(double v,int decimals){return Double.isFinite(v)?String.format(Locale.US,"%."+decimals+"f",v):"--";}
 void txt(Canvas c,String s,float x,float y,float size,int color){p.setStyle(Paint.Style.FILL);p.setColor(color);p.setTypeface(Typeface.create("sans-serif",Typeface.BOLD));p.setTextAlign(Paint.Align.CENTER);p.setTextSize(size);c.drawText(s,x,y,p);}
 void line(Canvas c,float x,float y,float xx,float yy,int color,float width){p.setColor(color);p.setStrokeWidth(width);c.drawLine(x,y,xx,yy,p);}
 void centered(Canvas c,String s,float x,float y,float size,int color){p.setTextSize(size);p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setColor(color);p.setStyle(Paint.Style.FILL);p.setTextAlign(Paint.Align.CENTER);c.drawText(s,x,y-(p.ascent()+p.descent())/2,p);}
 void wind(Canvas c,double angle,double speed){
 p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);p.setColor(0xff53616e);c.drawCircle(240,240,223,p);p.setStyle(Paint.Style.FILL);
 if(Double.isFinite(angle)){p.setColor(0xffff4a52);for(int r=0;r<7;r++)for(int j=0;j<16;j++){double a=Math.toRadians(-35+70.0*j/15);float rad=125+r*8;c.drawCircle(240+rad*(float)Math.sin(a),240-rad*(float)Math.cos(a),2,p);}}
 for(int j=0;j<72;j++){double a=Math.toRadians(j*5);float si=(float)Math.sin(a),co=(float)Math.cos(a),inner=j%6==0?200:j%2==0?207:213;line(c,240+si*inner,240-co*inner,240+si*221,240-co*221,Color.WHITE,j%6==0?3:1);}
 for(int j=0;j<12;j++){int a=j*30;double t=Math.toRadians(a);centered(c,Integer.toString(a>180?360-a:a),240+180*(float)Math.sin(t),240-180*(float)Math.cos(t),24,a>180?0xffff4a52:a>0&&a<180?0xff55e47d:Color.WHITE);}
 centered(c,page==0?"APPARENT":"TRUE",page==0?70:38,18,24,Color.WHITE);centered(c,"WIND",440,18,24,Color.WHITE);
 centered(c,fmt(speed*1.94384449,1),240,244,96,Color.WHITE);centered(c,"kn",240,307,24,Color.WHITE);
 double a=Math.IEEEremainder(angle,360);centered(c,Double.isFinite(a)?fmt(Math.abs(a),0)+"° "+(a<0?"PORT":a>0?"STBD":""):"--",240,335,24,Color.WHITE);
 centered(c,!fresh?"NO DATA":!Double.isFinite(speed)&&!Double.isFinite(angle)?"NO WIND DATA":!Double.isFinite(speed)?"NO WIND SPEED":!Double.isFinite(angle)?"NO WIND ANGLE":"",240,368,16,0xffffbb45);
 if(Double.isFinite(a)){double t=Math.toRadians(a);float si=(float)Math.sin(t),co=(float)Math.cos(t),x=240+212*si,y=240-212*co;Path arrow=new Path();arrow.moveTo(x-21*si,y+21*co);arrow.lineTo(x+20*si-15*co,y-20*co-15*si);arrow.lineTo(x+20*si+15*co,y-20*co+15*si);arrow.close();p.setColor(page==0?0xff42b4ff:0xff55e47d);p.setStyle(page==0?Paint.Style.FILL:Paint.Style.STROKE);p.setStrokeWidth(3);c.drawPath(arrow,p);p.setStyle(Paint.Style.FILL);}
 }
 float cx(double a,double r){return 240+(float)(r*Math.sin(Math.toRadians(a)));}
 float cy(double a,double r){return 208-(float)(r*Math.cos(Math.toRadians(a)));}
 void triangle(Canvas c,float x,float y,float x1,float y1,float x2,float y2,int color,boolean open){Path q=new Path();q.moveTo(x,y);q.lineTo(x1,y1);q.lineTo(x2,y2);q.close();p.setStyle(Paint.Style.FILL);p.setColor(open?0xff080a0c:color);c.drawPath(q,p);if(open){p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(4);p.setColor(color);c.drawPath(q,p);p.setStyle(Paint.Style.FILL);}}
 void compassArrow(Canvas c,double a,int r,int color,boolean open){if(Double.isFinite(a))triangle(c,cx(a,r-33),cy(a,r-33),cx(a-4.4,r),cy(a-4.4,r),cx(a+4.4,r),cy(a+4.4,r),color,open);}
 float hx(double a){return 240+(float)(a*3.82);}
 float hy(double a){return 443-(float)(.017*a*a);}
 void corner(Canvas c,String value,boolean left,int color){float x=left?4:476;for(int size:new int[]{72,48,36,32,28,24,16}){p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setTextSize(size);float w=p.measureText(value),h=p.descent()-p.ascent(),edge=left?x+w:x-w;float dx=Math.abs(edge-240),dy=Math.max(0,208-(20+h+20));if(dx*dx+dy*dy>207*207||size==16){centered(c,value,left?x+w/2:x-w/2,20+h/2,size,color);centered(c,"kn",left?14:466,20+h+10,16,color);break;}}}
 void compass(Canvas c){int bg=0xff080a0c,mut=0xffaab8c5,red=0xffff4a52,green=0xff55e47d,blue=0xff42b4ff;double h=val("heading_deg"),awa=val("awa_deg"),twa=val("twa_deg"),heel=val("heel_deg");String headingRef=frame.optString("heading_reference");boolean magnetic="magnetic".equals(headingRef),trueNorth="true".equals(headingRef);boolean ok=Double.isFinite(h)&&(magnetic||trueNorth)&&!frame.optBoolean("calibrating",false);double rot=ok?h:0;
 p.setStyle(Paint.Style.FILL);p.setColor(bg);c.drawRect(0,0,480,480,p);
 if(Double.isFinite(awa)){p.setColor(red);for(int r=131;r<=181;r+=8)for(int j=0;j<=14;j++){double a=awa-35+70.0*j/14;c.drawCircle(cx(a,r),cy(a,r),1.9f,p);}}
 p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);p.setColor(0xff53616e);c.drawCircle(240,208,203,p);p.setStyle(Paint.Style.FILL);
 for(int i=0;i<72;i++){double a=i*5-rot;int r=i%6==0?185:i%2==0?191:196;line(c,cx(a,r),cy(a,r),cx(a,202),cy(a,202),Color.WHITE,i%6==0?3:1.5f);}
 if(ok)triangle(c,240,1,229,19,251,19,Color.WHITE,false);
 compassArrow(c,awa,210,blue,false);compassArrow(c,twa,225,green,true);
 double wp=val("waypoint_bearing_deg");if(ok&&Double.isFinite(wp)&&headingRef.equals(frame.optString("waypoint_reference"))){double a=wp-h;p.setColor(bg);c.drawCircle(cx(a,194),cy(a,194),11,p);p.setColor(0xffffdf27);c.drawCircle(cx(a,194),cy(a,194),9,p);centered(c,String.format(Locale.US,"WP %03d° %s",Math.floorMod(Math.round(wp),360),magnetic?"M":"T"),240,110,16,0xffffdf27);}else if(Double.isFinite(wp))centered(c,"WP: REFERENCE UNAVAILABLE",240,110,16,0xffffdf27);
 String[] labels={"N","30","60","E","120","150","S","210","240","W","300","330"};for(int i=0;i<12;i++)centered(c,labels[i],cx(i*30-rot,164),cy(i*30-rot,164),i%3==0?48:24,i==0?red:Color.WHITE);
 centered(c,"APPARENT",48,12,16,blue);centered(c,"TRUE WIND",430,12,16,green);corner(c,fmt(val("aws_m_s")*1.94384449,1),true,blue);corner(c,fmt(val("tws_m_s")*1.94384449,1),false,green);
 centered(c,ok?String.format(Locale.US,"%03d°",Math.floorMod(Math.round(h),360)):"--",240,217,96,Color.WHITE);centered(c,ok?(magnetic?"MAGNETIC":"TRUE NORTH"):frame.optBoolean("calibrating",false)?"CALIBRATING":"HEADING UNAVAILABLE",240,270,16,mut);if(!ok)centered(c,fresh?"ARROWS REL TO BOW":"NO LIVE DATA",240,137,16,mut);
 centered(c,"HEEL",240,292,16,mut);centered(c,Double.isFinite(heel)?fmt(Math.abs(heel),1)+"°":"--",240,318,48,Color.WHITE);centered(c,Double.isFinite(heel)?heel<-.1?"PORT":heel>.1?"STARBOARD":"LEVEL":"IMU LOST",240,352,16,Double.isFinite(heel)?mut:red);
 for(int i=-45;i<45;i++)line(c,hx(i),hy(i),hx(i+1),hy(i+1),0xff53616e,14);for(int i=-45;i<45;i++)line(c,hx(i),hy(i),hx(i+1),hy(i+1),0xff17232c,9);
 for(int i=-45;i<=45;i+=5){line(c,hx(i),hy(i)+9,hx(i),hy(i)+(i%15==0?19:14),i<0?red:i>0?green:Color.WHITE,2);if(i%15==0)centered(c,Integer.toString(Math.abs(i)),hx(i),hy(i)+28,16,Color.WHITE);}
 if(Double.isFinite(heel)){double v=Math.max(-45,Math.min(45,heel));p.setColor(0xff53616e);c.drawCircle(hx(v),hy(v),12,p);p.setColor(Color.WHITE);c.drawCircle(hx(v),hy(v),10,p);}
 }
 void environmentReading(Canvas c,String key,String unit,int decimals,int y){double v=val(key);boolean available=Double.isFinite(v);txt(c,fmt(v,decimals)+" "+unit,240,y,52,available?Color.WHITE:0xffffbb45);if(!available)centered(c,"NO SENSOR DATA",240,y+25,16,0xffffbb45);}
 @Override protected void onDraw(Canvas c){super.onDraw(c);c.drawColor(Color.BLACK);Snapshot current=snapshot;frame=current.data;long received=current.received;fresh=received>0&&android.os.SystemClock.elapsedRealtime()-received<5000;float banner=fresh?0:Math.min(getHeight()/5f,Math.max(32f,32f*getResources().getDisplayMetrics().density));float scale=Math.min(getWidth(),getHeight()-banner)/480f;c.save();c.translate((getWidth()-480*scale)/2,banner+(getHeight()-banner-480*scale)/2);c.scale(scale,scale);sampleDepth();if(page==4)txt(c,names[page],240,29,23,Color.WHITE);
 if(page<2){String prefix=page==0?"a":"t";wind(c,val(prefix+"wa_deg"),val(prefix+"ws_m_s"));}
 else if(page==2){compass(c);}
 else if(page==3){depth(c);}
 else {environmentReading(c,"pressure_hpa","hPa",1,135);environmentReading(c,"temperature_c","°C",1,245);environmentReading(c,"humidity_pct","% RH",0,355);}
 if(page==4){boolean complete=fresh&&Double.isFinite(val("pressure_hpa"))&&Double.isFinite(val("temperature_c"))&&Double.isFinite(val("humidity_pct"));txt(c,complete?"LIVE • SWIPE":fresh?"SENSOR DATA UNAVAILABLE":"NO LIVE DATA • CONNECT TO MARINE WI-FI",240,473,16,complete?0xff43c986:0xffffd530);}c.restore();if(!fresh){p.setStyle(Paint.Style.FILL);p.setColor(0xff663000);c.drawRect(0,0,getWidth(),banner,p);centered(c,received==0?"WAITING FOR LIVE DATA":"LIVE DATA LOST",getWidth()/2f,banner/2f,Math.min(banner*.55f,getWidth()/24f),0xffffdf80);}if(running)postInvalidateDelayed(200);}
 @Override public boolean onTouchEvent(android.view.MotionEvent e){if(e.getAction()==0){down=e.getX();downY=e.getY();return true;}if(e.getAction()==1){float dx=e.getX()-down;if(page==3&&downY-e.getY()>50&&Math.abs(dx)<50){depthSettings();return true;}if(Math.abs(dx)>30){page=(page+(dx<0?1:4))%5;invalidate();}return true;}return true;}
 }
}
