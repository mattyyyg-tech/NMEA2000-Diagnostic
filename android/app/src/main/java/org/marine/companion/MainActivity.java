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
 volatile DatagramSocket aisSocket, instrumentSocket; Thread aisThread, instrumentThread;
 volatile long lastUdp=0;
 volatile String activeTransport="None";
 volatile long freshUpdates=0, duplicateUpdates=0, httpFailures=0;
 volatile long firstFresh=0;
 final java.util.ArrayDeque<Long> recentFresh=new java.util.ArrayDeque<>();
 synchronized String connectionDiagnosticsText(){
  Snapshot current=snapshot; long now=android.os.SystemClock.elapsedRealtime();
  String age=current.received==0?"Never":String.format(Locale.US,"%.1f s",(now-current.received)/1000.0);
  while(!recentFresh.isEmpty()&&now-recentFresh.peekFirst()>=5000)recentFresh.removeFirst();
  String rate=firstFresh==0||now-firstFresh<5000?"--":String.format(Locale.US,"%.1f Hz (last 5 s)",recentFresh.size()/5.0);
  return "Last fresh transport: "+activeTransport+"\nLast fresh update: "+age+"\nFresh updates: "+freshUpdates+"\nUpdate rate: "+rate+"\nDuplicate timestamps: "+duplicateUpdates+"\nHTTP failures: "+httpFailures+"\nGateway: 192.168.4.1 • UDP 10113 / HTTP 80";
 }
 void connectionDiagnostics(){
  android.app.AlertDialog dialog=new android.app.AlertDialog.Builder(this).setTitle("Live connection diagnostics").setMessage(connectionDiagnosticsText()).setPositiveButton("Close",null).create();
  android.os.Handler handler=new android.os.Handler(android.os.Looper.getMainLooper());
  Runnable refresh=new Runnable(){public void run(){if(!running||!dialog.isShowing())return;dialog.setMessage(connectionDiagnosticsText());handler.postDelayed(this,1000);}};
  dialog.setOnDismissListener(d->handler.removeCallbacks(refresh));
  dialog.show();handler.postDelayed(refresh,1000);
 }
 synchronized void acceptInstrument(JSONObject j, boolean udp){
  if(!"marine-instruments-1".equals(j.optString("protocol")))return;
  long uptime=j.optLong("uptime_ms",-1), now=android.os.SystemClock.elapsedRealtime();
  if(uptime<0)return;
  if(!udp && lastUdp!=0 && now-lastUdp<1500)return;
  if(uptime!=lastUptime){if(udp)lastUdp=now;lastUptime=uptime;activeTransport=udp?"UDP":"HTTP";if(firstFresh==0)firstFresh=now;freshUpdates++;while(!recentFresh.isEmpty()&&now-recentFresh.peekFirst()>=5000)recentFresh.removeFirst();recentFresh.addLast(now);snapshot=new Snapshot(j,now);}else{duplicateUpdates++;}
 }
 void receiveInstrument(){
  while(running){try(DatagramSocket socket=new DatagramSocket(null)){
   instrumentSocket=socket;socket.setReuseAddress(true);socket.bind(new InetSocketAddress(10113));socket.setSoTimeout(1000);
   byte[] bytes=new byte[16385];DatagramPacket packet=new DatagramPacket(bytes,bytes.length);
   while(running){try{packet.setLength(bytes.length);socket.receive(packet);}catch(SocketTimeoutException timeout){continue;}
    if(!"192.168.4.1".equals(packet.getAddress().getHostAddress())||packet.getLength()>16384)continue;
    try{acceptInstrument(new JSONObject(new String(bytes,0,packet.getLength(),java.nio.charset.StandardCharsets.UTF_8)),true);}catch(org.json.JSONException malformed){/* Ignore invalid datagrams. */}
   }
  }catch(Exception e){if(running)try{Thread.sleep(1000);}catch(InterruptedException stop){return;}}finally{instrumentSocket=null;}}
 }
 final java.util.concurrent.ConcurrentHashMap<Long,Snapshot> aisPositions=new java.util.concurrent.ConcurrentHashMap<>();
 volatile long aisPacketTime=0;
 void receiveAis(){
  while(running){try(DatagramSocket socket=new DatagramSocket(null)){
   aisSocket=socket; socket.setReuseAddress(true); socket.bind(new InetSocketAddress(10112)); socket.setSoTimeout(1000);
   byte[] bytes=new byte[236]; DatagramPacket packet=new DatagramPacket(bytes,bytes.length);
   while(running){try{packet.setLength(bytes.length);socket.receive(packet);}catch(SocketTimeoutException timeout){continue;}
    if(!"192.168.4.1".equals(packet.getAddress().getHostAddress())||packet.getLength()<12)continue;
    java.nio.ByteBuffer buf=java.nio.ByteBuffer.wrap(bytes,0,packet.getLength()).order(java.nio.ByteOrder.LITTLE_ENDIAN);
    if(buf.getInt()!=0x32494d47)continue;int pgn=buf.getInt();buf.get();buf.get();int priority=buf.get()&255,len=buf.get()&255;
    if(priority>7||len<1||len>223||packet.getLength()!=12+len)continue;
    if(pgn!=129038&&pgn!=129039)continue;if(len<(pgn==129038?26:25))continue;
    int type=buf.get()&63;if(pgn==129038?(type<1||type>3):type!=18)continue;
    long mmsi=Integer.toUnsignedLong(buf.getInt());double lon=buf.getInt()*1e-7,lat=buf.getInt()*1e-7;buf.get();int cog=buf.getShort()&65535;
    if(mmsi<1||mmsi>999999999||Math.abs(lat)>90||Math.abs(lon)>180)continue;
    long now=android.os.SystemClock.elapsedRealtime();JSONObject target=new JSONObject();target.put("latitude_deg",lat);target.put("longitude_deg",lon);target.put("name",Long.toString(mmsi));if(cog<=62831)target.put("cog_deg",Math.toDegrees(cog*0.0001));
    aisPositions.entrySet().removeIf(e->now-e.getValue().received>180000);if(aisPositions.size()<512||aisPositions.containsKey(mmsi))aisPositions.put(mmsi,new Snapshot(target,now));aisPacketTime=now;
   }
  }catch(Exception e){if(running)try{Thread.sleep(1000);}catch(InterruptedException stop){return;}}finally{aisSocket=null;}}
 }
 org.json.JSONArray currentAis(){long now=android.os.SystemClock.elapsedRealtime();if(aisPacketTime==0||now-aisPacketTime>180000)return null;org.json.JSONArray result=new org.json.JSONArray();for(Snapshot target:aisPositions.values())if(now-target.received<=180000)result.put(target.data);return result;}

 boolean night=false,recordHeel=false; double shallowLimit=1.0; float brightness=1f; android.widget.LinearLayout drawer; android.widget.FrameLayout root;
 void applyBrightness(){WindowManager.LayoutParams a=getWindow().getAttributes();a.screenBrightness=Math.max(.02f,brightness*(night?.35f:1f));getWindow().setAttributes(a);}
 void settings(){if(drawer!=null)return;android.widget.ScrollView scroll=new android.widget.ScrollView(this);drawer=new android.widget.LinearLayout(this);drawer.setOrientation(1);drawer.setPadding(24,16,24,24);drawer.setBackgroundColor(0xff17232c);scroll.addView(drawer);root.addView(scroll,new android.widget.FrameLayout.LayoutParams(-1,-2,Gravity.TOP));android.widget.Button close=new android.widget.Button(this);close.setText("Close settings ▲");drawer.addView(close);close.setOnClickListener(v->{root.removeView(scroll);drawer=null;});label("CONNECTION • LIVE BOAT WI-FI");settingButton("Connection diagnostics",this::connectionDiagnostics);label("DEPTH");settingButton("Keel offset (m)",()->gauge.depthSettings());settingButton("Depth graph duration",()->gauge.historySettings());settingButton("Shallow water warning (m)",()->shallowSettings());label("AIS");settingButton("Radar range",()->gauge.radarSettings());label("ANCHOR WATCH");settingButton("Anchor radius / set / disarm",()->gauge.anchorSettings());label("SOFTWARE UPDATE");label("Installed: "+AppUpdater.version(this));settingButton("Check for updates",()->AppUpdater.check(this));settingButton("Share latest app — QR code",()->QrShare.show(this));label("SAIL PLAN");choice("Headsail","headsail",new String[]{"No. 1","No. 2","No. 3","Asymmetric kite"});choice("Mainsail","mainsail",new String[]{"Full","1 reef","2 reefs"});label("PERFORMANCE • SHE’S APPLES II (AUS 4527)");choice("Red dotted upwind sector","vmgSector",new String[]{"Polar — best upwind VMG (dynamic)","Fixed ±35° — original no-go sector"});label("ORC reference: 6–20 kn; estimated outside range. Targets are advisory, not safe-course guidance.");android.widget.Switch learn=new android.widget.Switch(this);learn.setText("Learn sailing performance (real sailing only)");learn.setTextColor(Color.WHITE);learn.setChecked(recordHeel);drawer.addView(learn);learn.setOnCheckedChangeListener((v,b)->{recordHeel=b;gauge.heelLearner.reset();gauge.invalidate();});label("Enable only when sailing under sail, engine off. Disable when motoring.");label("BRIGHTNESS");android.widget.SeekBar bar=new android.widget.SeekBar(this);bar.setMax(100);bar.setProgress((int)(brightness*100));drawer.addView(bar);bar.setOnSeekBarChangeListener(new android.widget.SeekBar.OnSeekBarChangeListener(){public void onStartTrackingTouch(android.widget.SeekBar b){}public void onStopTrackingTouch(android.widget.SeekBar b){}public void onProgressChanged(android.widget.SeekBar b,int n,boolean user){brightness=n/100f;getPreferences(0).edit().putFloat("brightness",brightness).apply();applyBrightness();}});android.widget.Switch mode=new android.widget.Switch(this);mode.setText("Night mode (red instruments)");mode.setTextColor(Color.WHITE);mode.setChecked(night);drawer.addView(mode);mode.setOnCheckedChangeListener((v,b)->{night=b;getPreferences(0).edit().putBoolean("night",b).apply();applyBrightness();gauge.invalidate();});}
 void settingButton(String title,Runnable action){android.widget.Button b=new android.widget.Button(this);b.setText(title);drawer.addView(b);b.setOnClickListener(v->action.run());}
 void shallowSettings(){android.widget.EditText e=new android.widget.EditText(this);e.setInputType(8194);e.setText(Double.toString(shallowLimit));new android.app.AlertDialog.Builder(this).setTitle("Shallow warning clearance (m)").setView(e).setNegativeButton("Cancel",null).setPositiveButton("Save",(d,w)->{try{double n=Double.parseDouble(e.getText().toString());if(!Double.isFinite(n)||n<0.1||n>20)throw new IllegalArgumentException();shallowLimit=n;getPreferences(0).edit().putFloat("shallowLimit",(float)n).apply();gauge.invalidate();}catch(Exception ex){android.widget.Toast.makeText(this,"Enter 0.1–20 m",0).show();}}).show();}
 void label(String title){android.widget.TextView t=new android.widget.TextView(this);t.setText(title);t.setTextColor(Color.WHITE);t.setTextSize(16);drawer.addView(t);}
 void choice(String title,String key,String[] options){label(title);android.widget.Spinner sp=new android.widget.Spinner(this);android.widget.ArrayAdapter<String> adapter=new android.widget.ArrayAdapter<>(this,android.R.layout.simple_spinner_dropdown_item,options);sp.setAdapter(adapter);sp.setSelection(Math.max(0,Math.min(options.length-1,getPreferences(0).getInt(key,0))));drawer.addView(sp);sp.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){public void onNothingSelected(android.widget.AdapterView<?> p){}public void onItemSelected(android.widget.AdapterView<?> p,View v,int i,long id){getPreferences(0).edit().putInt(key,i).apply();}});}
 @Override public void onCreate(Bundle b){super.onCreate(b);getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);getWindow().getDecorView().setSystemUiVisibility(5894);gauge=new Gauge(this);root=new android.widget.FrameLayout(this);root.addView(gauge);setContentView(root);shallowLimit=getPreferences(0).getFloat("shallowLimit",1f);brightness=getPreferences(0).getFloat("brightness",1f);night=getPreferences(0).getBoolean("night",false);applyBrightness();worker=Executors.newSingleThreadScheduledExecutor();worker.scheduleWithFixedDelay(this::poll,0,200,TimeUnit.MILLISECONDS);aisThread=new Thread(this::receiveAis,"marine-ais");aisThread.start();instrumentThread=new Thread(this::receiveInstrument,"marine-instruments");instrumentThread.start();}
 void poll(){if(lastUdp!=0 && android.os.SystemClock.elapsedRealtime()-lastUdp<1500)return;HttpURLConnection c=null;try{
 ConnectivityManager cm=(ConnectivityManager)getSystemService(CONNECTIVITY_SERVICE);Network wifi=null;
 for(Network n:cm.getAllNetworks()){NetworkCapabilities cap=cm.getNetworkCapabilities(n);if(cap!=null&&cap.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)){wifi=n;break;}}
 if(wifi==null)return;
 c=(HttpURLConnection)wifi.openConnection(new URL("http://192.168.4.1/data.json"));c.setConnectTimeout(1000);c.setReadTimeout(1000);c.setUseCaches(false);c.setInstanceFollowRedirects(false);
 try(InputStream in=c.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){byte[] buf=new byte[1024];int k;while((k=in.read(buf))!=-1){out.write(buf,0,k);if(out.size()>16384)throw new IOException("payload");}JSONObject j=new JSONObject(out.toString("UTF-8"));acceptInstrument(j,false);}
 }catch(Exception ignored){httpFailures++;}finally{if(c!=null)c.disconnect();}}
 @Override protected void onDestroy(){running=false;if(instrumentSocket!=null)instrumentSocket.close();if(instrumentThread!=null)instrumentThread.interrupt();if(aisSocket!=null)aisSocket.close();if(aisThread!=null)aisThread.interrupt();if(worker!=null)worker.shutdownNow();super.onDestroy();}
 class Gauge extends View {
 static final int HEADING_COLOR=0xffffdf27,SPEED_COLOR=Color.WHITE,DEPTH_COLOR=0xff6fd6ff,APPARENT_COLOR=0xff2f7fbf,TRUE_WIND_COLOR=0xff55e47d;
 final HeelLearning heelLearner=new HeelLearning(); long lastHeelSample=0,lastHeelReceived=0;
 double polarWind=Double.NaN,polarAngle=Double.NaN,learnedHeel=Double.NaN,polarPercent=Double.NaN;boolean polarWater=false;
 Paint p=new Paint(3); int page=0; float down,downY; JSONObject frame; boolean fresh;
 String[] names={"APPARENT WIND","TRUE WIND","COMPASS","SPEED / DEPTH","ENVIRONMENT","AIS RADAR","ANCHOR WATCH","FOUR DATA"};
 final double[] history=new double[600]; int historyIndex=0,historyCount=0,historyMinutes=3; long lastDepthSample=0; double keelOffset=Double.NaN;
 Gauge(Context c){super(c);heelLearner.decode(getPreferences(0).getString("heelBinsV1",""));historyMinutes=getPreferences(0).getInt("historyMinutes",3);keelOffset=Double.longBitsToDouble(getPreferences(0).getLong("keelOffset",Double.doubleToLongBits(Double.NaN)));}
 void historySettings(){String[] labels={"1 minute","2 minutes","3 minutes","10 minutes"};int[] mins={1,2,3,10};new android.app.AlertDialog.Builder(MainActivity.this).setTitle("Graph history").setItems(labels,(d,i)->{historyMinutes=mins[i];getPreferences(0).edit().putInt("historyMinutes",historyMinutes).apply();}).show();}
 void depthSettings(){android.widget.EditText e=new android.widget.EditText(MainActivity.this);e.setInputType(8194|4096);if(Double.isFinite(keelOffset))e.setText(Double.toString(keelOffset));new android.app.AlertDialog.Builder(MainActivity.this).setTitle("Transducer to keel offset (m)").setMessage("Negative if keel is below sensor. Clearance = raw depth + offset.").setView(e).setNeutralButton("History",(d,w)->historySettings()).setNegativeButton("Cancel",null).setPositiveButton("Save",(d,w)->{try{double v=Double.parseDouble(e.getText().toString());if(!Double.isFinite(v)||Math.abs(v)>10)throw new IllegalArgumentException();keelOffset=v;getPreferences(0).edit().putLong("keelOffset",Double.doubleToLongBits(v)).apply();historyCount=0;}catch(Exception ex){android.widget.Toast.makeText(MainActivity.this,"Enter an offset between -10 and 10 m",0).show();}}).show();}
 double effectiveOffset(){return keelOffset;}
 void sampleDepth(){long now=android.os.SystemClock.elapsedRealtime();if(now-lastDepthSample<1000)return;lastDepthSample=now;history[historyIndex]=val("depth_transducer_m");historyIndex=(historyIndex+1)%history.length;historyCount=Math.min(history.length,historyCount+1);}
 void performance(long received){
  polarWind=val("tws_m_s")*1.94384449;polarAngle=ApplesPolar.signed(val("twa_deg"));polarWater=false;
  double stw=val("stw_m_s"),aws=val("aws_m_s"),awa=val("awa_deg");
  if(Double.isFinite(stw)&&stw>=0&&Double.isFinite(aws)&&Double.isFinite(awa)){
   double a=Math.toRadians(awa),x=aws*Math.cos(a)-stw,y=aws*Math.sin(a);
   polarWind=Math.hypot(x,y)*1.94384449;polarAngle=Math.toDegrees(Math.atan2(y,x));polarWater=true;
  }
  if(frame.optBoolean("calibrating",false)||(!polarWater&&frame.optBoolean("true_wind_estimated",false))){polarWind=polarAngle=Double.NaN;}
  int rig=getPreferences(0).getInt("headsail",0)*3+getPreferences(0).getInt("mainsail",0);
  double heel=val("heel_deg"),speed=polarWater?stw*1.94384449:val("sog_m_s")*1.94384449;
  polarPercent=ApplesPolar.percent(polarWind,polarAngle,speed);
  String condition=HeelLearning.condition(rig,polarWind,polarAngle,polarWater);
  long now=android.os.SystemClock.elapsedRealtime();
  boolean eligible=recordHeel&&fresh&&!frame.optBoolean("calibrating",false)&&condition!=null&&Double.isFinite(heel)&&Double.isFinite(speed);
  if(!eligible){heelLearner.reset();lastHeelSample=0;}
  else if(now-lastHeelSample>=1000&&received!=lastHeelReceived){
   if(lastHeelSample!=0&&now-lastHeelSample>2200)heelLearner.reset();
   lastHeelSample=now;lastHeelReceived=received;
   if(heelLearner.sample(condition,heel,speed))getPreferences(0).edit().putString("heelBinsV1",heelLearner.encode()).apply();
  }
  double magnitude=heelLearner.target(condition);
  // Use observed heel sign when available, otherwise opposite to the wind side.
  learnedHeel=Double.isFinite(magnitude)&&Double.isFinite(heel)?Math.copySign(magnitude,Math.abs(heel)>1?heel:-polarAngle):Double.NaN;
 }
 void depth(Canvas c){int cyan=0xff00cfe8,muted=0xffa1b5c9;p.setStyle(Paint.Style.FILL);p.setColor(0xff050d16);c.drawRect(0,0,480,480,p);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);p.setColor(cyan);c.drawRoundRect(1,1,479,479,8,8,p);p.setStyle(Paint.Style.FILL);
 double sog=val("sog_m_s")*1.94384449,raw=val("depth_transducer_m"),clearance=raw+effectiveOffset();
 centered(c,"SPEED OVER GROUND",150,25,20,SPEED_COLOR);speedWithPercent(c,fmt(sog,1),150,91,72,276,SPEED_COLOR);centered(c,"GPS / kn",150,139,16,SPEED_COLOR);
 centered(c,"POLAR TARGET",374,40,16,SPEED_COLOR);centered(c,fmt(ApplesPolar.speed(polarWind,polarAngle),1),374,88,43,SPEED_COLOR);centered(c,polarWater&&!ApplesPolar.estimated(polarWind)?"STW / kn":"STW / kn (est.)",374,123,14,SPEED_COLOR);
 p.setColor(0xff153448);c.drawRect(40,169,440,183,p);if(Double.isFinite(sog)){p.setColor(SPEED_COLOR);c.drawRect(40,169,40+400*(float)Math.max(0,Math.min(1,sog/12)),183,p);}for(int i=0;i<=6;i++)centered(c,Integer.toString(i*2),40+i*400/6,154,16,SPEED_COLOR);
 line(c,4,200,476,200,cyan,2);centered(c,"DEPTH BELOW KEEL",240,223,24,DEPTH_COLOR);centered(c,fmt(clearance,1),240,282,72,DEPTH_COLOR);centered(c,!Double.isFinite(effectiveOffset())?"SET KEEL OFFSET":!Double.isFinite(raw)?"NO DEPTH DATA":clearance<=shallowLimit?"SHALLOW WATER • m":"m",240,327,16,Double.isFinite(clearance)&&clearance<=shallowLimit?0xffff4545:DEPTH_COLOR);
 p.setColor(0xff071722);c.drawRect(60,339,470,455,p);int visible=Math.min(historyCount,historyMinutes*60);double max=5;for(int i=0;i<visible;i++){double v=history[(historyIndex-visible+i+600)%600]+effectiveOffset();if(Double.isFinite(v))max=Math.max(max,v<=5?5:Math.ceil(v/10)*10);}
 for(int i=0;i<4;i++){float y=339+i*116/3f;line(c,60,y,470,y,0xff285166,1);centered(c,fmt(max*i/3,1),29,Math.max(345,Math.min(455,y)),16,DEPTH_COLOR);}
 if(Double.isFinite(effectiveOffset())){for(int i=1;i<visible;i++){double a=history[(historyIndex-visible+i-1+600)%600]+effectiveOffset(),b=history[(historyIndex-visible+i+600)%600]+effectiveOffset();if(Double.isFinite(a)&&Double.isFinite(b)){float x=470-(visible-i)*410f/(historyMinutes*60-1),xx=x+410f/(historyMinutes*60-1);line(c,x,339+116*(float)Math.max(0,Math.min(1,a/max)),xx,339+116*(float)Math.max(0,Math.min(1,b/max)),b<=shallowLimit?0xffff4545:DEPTH_COLOR,b<=shallowLimit?4:2);}}}
 centered(c,fresh?historyMinutes+" min | Auto range":"NO LIVE DATA",240,470,16,fresh?muted:0xffffbb45);
 }
 double val(String key){return fresh?frame.optDouble(key,Double.NaN):Double.NaN;}
 String fmt(double v,int decimals){return Double.isFinite(v)?String.format(Locale.US,"%."+decimals+"f",v):"--";}
 void txt(Canvas c,String s,float x,float y,float size,int color){p.setStyle(Paint.Style.FILL);p.setColor(color);p.setTypeface(Typeface.create("sans-serif",Typeface.BOLD));p.setTextAlign(Paint.Align.CENTER);p.setTextSize(size);c.drawText(s,x,y,p);}
 void line(Canvas c,float x,float y,float xx,float yy,int color,float width){p.setColor(color);p.setStrokeWidth(width);c.drawLine(x,y,xx,yy,p);}
 void centered(Canvas c,String s,float x,float y,float size,int color){p.setTextSize(size);p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setColor(color);p.setStyle(Paint.Style.FILL);p.setTextAlign(Paint.Align.CENTER);c.drawText(s,x,y-(p.ascent()+p.descent())/2,p);}
 boolean dynamicSector(){return getPreferences(0).getInt("vmgSector",0)==0;}
 double sectorLimit(boolean apparent){
  if(!dynamicSector())return 35;
  return apparent?ApplesPolar.apparentBeat(polarWind):ApplesPolar.beat(polarWind);
 }
 void wind(Canvas c,double angle,double speed){
 p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);p.setColor(0xff53616e);c.drawCircle(240,240,223,p);p.setStyle(Paint.Style.FILL);
 double limit=sectorLimit(page==0);
 if(Double.isFinite(angle)&&Double.isFinite(limit)){p.setColor(0xffff4a52);int steps=Math.max(2,(int)Math.ceil(2*limit/4.5));for(int r=0;r<7;r++)for(int j=0;j<=steps;j++){double a=Math.toRadians(-limit+2*limit*j/steps);float rad=125+r*8;c.drawCircle(240+rad*(float)Math.sin(a),240-rad*(float)Math.cos(a),2,p);}}
 for(int j=0;j<72;j++){double a=Math.toRadians(j*5);float si=(float)Math.sin(a),co=(float)Math.cos(a),inner=j%6==0?200:j%2==0?207:213;line(c,240+si*inner,240-co*inner,240+si*221,240-co*221,Color.WHITE,j%6==0?3:1);}
 for(int j=0;j<12;j++){int a=j*30;double t=Math.toRadians(a);centered(c,Integer.toString(a>180?360-a:a),240+180*(float)Math.sin(t),240-180*(float)Math.cos(t),24,a>180?0xffff4a52:a>0&&a<180?0xff55e47d:Color.WHITE);}
 int windColor=page==0?APPARENT_COLOR:TRUE_WIND_COLOR;
 centered(c,page==0?"APPARENT":"TRUE",page==0?70:38,18,24,windColor);centered(c,"WIND",440,18,24,windColor);
 centered(c,fmt(speed*1.94384449,1),240,244,96,windColor);centered(c,"kn",240,307,24,windColor);
 double a=Math.IEEEremainder(angle,360);centered(c,Double.isFinite(a)?fmt(Math.abs(a),0)+"° "+(a<0?"PORT":a>0?"STBD":""):"--",240,335,24,windColor);
 centered(c,!fresh?"NO DATA":!Double.isFinite(speed)&&!Double.isFinite(angle)?"NO WIND DATA":!Double.isFinite(speed)?"NO WIND SPEED":!Double.isFinite(angle)?"NO WIND ANGLE":dynamicSector()&&!Double.isFinite(limit)?"VMG LIMIT UNAVAILABLE":"",240,368,16,0xffffbb45);
 if(Double.isFinite(a)){double t=Math.toRadians(a);float si=(float)Math.sin(t),co=(float)Math.cos(t),x=240+212*si,y=240-212*co;Path arrow=new Path();arrow.moveTo(x-21*si,y+21*co);arrow.lineTo(x+20*si-15*co,y-20*co-15*si);arrow.lineTo(x+20*si+15*co,y-20*co+15*si);arrow.close();p.setColor(windColor);p.setStyle(page==0?Paint.Style.FILL:Paint.Style.STROKE);p.setStrokeWidth(3);c.drawPath(arrow,p);p.setStyle(Paint.Style.FILL);}
 }
 float cx(double a,double r){return 240+(float)(r*Math.sin(Math.toRadians(a)));}
 float cy(double a,double r){return 208-(float)(r*Math.cos(Math.toRadians(a)));}
 void triangle(Canvas c,float x,float y,float x1,float y1,float x2,float y2,int color,boolean open){Path q=new Path();q.moveTo(x,y);q.lineTo(x1,y1);q.lineTo(x2,y2);q.close();p.setStyle(Paint.Style.FILL);p.setColor(open?0xff080a0c:color);c.drawPath(q,p);if(open){p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(4);p.setColor(color);c.drawPath(q,p);p.setStyle(Paint.Style.FILL);}}
 void vmgArrow(Canvas c,double a){if(Double.isFinite(a)){triangle(c,cx(a,205),cy(a,205),cx(a-3.5,182),cy(a-3.5,182),cx(a+3.5,182),cy(a+3.5,182),0xff080a0c,false);triangle(c,cx(a,202),cy(a,202),cx(a-2.5,185),cy(a-2.5,185),cx(a+2.5,185),cy(a+2.5,185),Color.WHITE,false);}}
 void compassArrow(Canvas c,double a,int r,int color,boolean open){if(Double.isFinite(a))triangle(c,cx(a,r-33),cy(a,r-33),cx(a-4.4,r),cy(a-4.4,r),cx(a+4.4,r),cy(a+4.4,r),color,open);}
 float hx(double a){return 240+(float)(a*3.82);}
 float hy(double a){return 443-(float)(.017*a*a);}
 void corner(Canvas c,String value,boolean left,int color){float x=left?4:476;for(int size:new int[]{72,48,36,32,28,24,16}){p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setTextSize(size);float w=p.measureText(value),h=p.descent()-p.ascent(),edge=left?x+w:x-w;float dx=Math.abs(edge-240),dy=Math.max(0,208-(20+h+20));if(dx*dx+dy*dy>207*207||size==16){centered(c,value,left?x+w/2:x-w/2,20+h/2,size,color);centered(c,"kn",left?14:466,20+h+10,16,color);break;}}}
 String percentLabel(){return Double.isFinite(polarPercent)?(polarWater&&!ApplesPolar.estimated(polarWind)?"":"~")+fmt(polarPercent,0)+"%":"--%";}
 String percentBasis(){return ApplesPolar.estimated(polarWind)?"POLAR EST.":polarWater?"STW POLAR":"GPS EST.";}
 // Keep primary digits as large as possible, with a compact right-hand performance badge.
 void speedWithPercent(Canvas c,String value,float x,float y,float size,float maxWidth,int color){
  String pct=percentLabel(),basis=percentBasis();
  p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));
  float small=Math.min(28,size*.36f),caption=Math.min(12,small*.43f),gap=Math.max(4,size*.08f);
  p.setTextSize(size);float vw=p.measureText(value);
  p.setTextSize(small);float pw=p.measureText(pct);
  p.setTextSize(caption);float bw=p.measureText(basis);
  float right=Math.max(pw,bw),total=vw+gap+right;
  float scale=Math.min(1,maxWidth/Math.max(total,1));size*=scale;small*=scale;caption*=scale;gap*=scale;vw*=scale;right*=scale;
  float start=x-(vw+gap+right)/2;
  centered(c,value,start+vw/2,y,size,color);
  centered(c,pct,start+vw+gap+right/2,y-small*.19f,small,Color.WHITE);
  centered(c,basis,start+vw+gap+right/2,y+small*.68f,caption,0xffaab8c5);
 }
 void compassMetric(Canvas c,String label,String value,String unit,float x,float top,float width,float height,int color){
  float labelSize=Math.min(15f,Math.min(width*.072f,height*.12f));
  p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setTextSize(labelSize);
  float labelWidth=p.measureText(label);if(labelWidth>width*.94f)labelSize*=width*.94f/labelWidth;
  float unitSize=Math.min(14f,Math.min(height*.11f,width*.065f));
  p.setTextSize(unitSize);float unitWidth=p.measureText(unit);if(unitWidth>width*.94f)unitSize*=width*.94f/unitWidth;
  float valueTop=top+labelSize*1.3f+2, valueBottom=top+height-unitSize*1.3f-2;
  float size=Math.max(1,valueBottom-valueTop);
  p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setTextSize(size);
  float measured=p.measureText(value),fontHeight=p.descent()-p.ascent();
  size*=Math.min(1f,Math.min(width*.96f/Math.max(1,measured),(valueBottom-valueTop)/Math.max(1,fontHeight)));
  centered(c,label,x,top+labelSize*.65f,labelSize,color);
  if("SPEED OVER GROUND".equals(label))speedWithPercent(c,value,x,(valueTop+valueBottom)/2,size,width*.96f,color);else centered(c,value,x,(valueTop+valueBottom)/2,size,color);
  centered(c,unit,x,top+height-unitSize*.65f,unitSize,unit.startsWith("SHALLOW WATER")?0xffff4545:color);
 }
 void compass(Canvas c,float width,float height){int bg=0xff080a0c,mut=0xffaab8c5,red=0xffff4a52,green=0xff55e47d;double h=val("heading_deg"),awa=val("awa_deg"),twa=val("twa_deg"),heel=val("heel_deg");String headingRef=frame.optString("heading_reference");boolean magnetic="magnetic".equals(headingRef),trueNorth="true".equals(headingRef);boolean ok=Double.isFinite(h)&&(magnetic||trueNorth)&&!frame.optBoolean("calibrating",false);double rot=ok?h:0;
 p.setStyle(Paint.Style.FILL);p.setColor(bg);c.drawRect(0,0,width,height,p);
 boolean wide=width>=height*1.2f;
 float side=wide?Math.min(width*.32f,(width-height*.54f)/2f):width/2f;
 float left=side/2f,right=width-side/2f;
 float band=wide?height*.45f:Math.min(height*.24f,width*.29f);
 float windTop=4f,bottomTop=height-band-4f;
 float roseScale=wide?Math.min((height-8f)/497f,(width-2*side)/450f):Math.min(width/450f,(height-2*band-8f)/497f);
 float roseTop=wide?(height-497f*roseScale)/2f:band+4f+(height-2*band-8f-497f*roseScale)/2f;
 compassMetric(c,"APPARENT WIND",fmt(val("aws_m_s")*1.94384449,1),"kn",left,windTop,side,band,APPARENT_COLOR);
 compassMetric(c,"TRUE WIND",fmt(val("tws_m_s")*1.94384449,1),"kn",right,windTop,side,band,TRUE_WIND_COLOR);
 c.save();c.translate(width/2f-240*roseScale,roseTop+17*roseScale);c.scale(roseScale,roseScale);
 double limit=sectorLimit(false),sectorCenter=dynamicSector()?polarAngle:awa;
 if(Double.isFinite(sectorCenter)&&Double.isFinite(limit)){p.setColor(red);int steps=Math.max(2,(int)Math.ceil(2*limit/5));for(int r=131;r<=181;r+=8)for(int j=0;j<=steps;j++){double a=sectorCenter-limit+2*limit*j/steps;c.drawCircle(cx(a,r),cy(a,r),1.9f,p);}}
 p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);p.setColor(0xff53616e);c.drawCircle(240,208,203,p);p.setStyle(Paint.Style.FILL);
 for(int i=0;i<72;i++){double a=i*5-rot;int r=i%6==0?185:i%2==0?191:196;line(c,cx(a,r),cy(a,r),cx(a,202),cy(a,202),Color.WHITE,i%6==0?3:1.5f);}
 if(ok)triangle(c,240,1,229,19,251,19,Color.WHITE,false);
 compassArrow(c,awa,210,APPARENT_COLOR,false);compassArrow(c,twa,225,TRUE_WIND_COLOR,true);
 double wp=val("waypoint_bearing_deg");if(ok&&Double.isFinite(wp)&&headingRef.equals(frame.optString("waypoint_reference"))){double a=wp-h;p.setColor(bg);c.drawCircle(cx(a,194),cy(a,194),11,p);p.setColor(0xffffdf27);c.drawCircle(cx(a,194),cy(a,194),9,p);centered(c,String.format(Locale.US,"WP %03d° %s",Math.floorMod(Math.round(wp),360),magnetic?"M":"T"),240,110,16,0xffffdf27);}else if(Double.isFinite(wp))centered(c,"WP: REFERENCE UNAVAILABLE",240,110,16,0xffffdf27);
 String[] labels={"N","30","60","E","120","150","S","210","240","W","300","330"};for(int i=0;i<12;i++)centered(c,labels[i],cx(i*30-rot,164),cy(i*30-rot,164),i%3==0?48:24,i==0?red:Color.WHITE);

 centered(c,ok?String.format(Locale.US,"%03d°",Math.floorMod(Math.round(h),360)):"--",240,217,96,HEADING_COLOR);centered(c,ok?(magnetic?"MAGNETIC":"TRUE NORTH"):frame.optBoolean("calibrating",false)?"CALIBRATING":"HEADING UNAVAILABLE",240,270,16,mut);if(!ok)centered(c,fresh?"ARROWS REL TO BOW":"NO LIVE DATA",240,137,16,mut);
 double relativeWp=ok&&Double.isFinite(wp)&&headingRef.equals(frame.optString("waypoint_reference"))?ApplesPolar.signed(wp-h):Double.NaN;
 double targetCourse=Double.isFinite(wp)&&!Double.isFinite(relativeWp)?Double.NaN:ApplesPolar.target(polarWind,polarAngle,relativeWp);
 vmgArrow(c,targetCourse);if(Double.isFinite(targetCourse)&&ApplesPolar.estimated(polarWind))centered(c,"VMG EST.",240,160,13,mut);
 if(dynamicSector()&&!Double.isFinite(limit)&&ok)centered(c,"VMG LIMIT UNAVAILABLE",240,137,13,mut);
 centered(c,"HEEL",240,292,16,mut);centered(c,Double.isFinite(heel)?fmt(Math.abs(heel),1)+"°":"--",240,318,48,Color.WHITE);centered(c,Double.isFinite(heel)?heel<-.1?"PORT":heel>.1?"STARBOARD":"LEVEL":"IMU LOST",240,352,16,Double.isFinite(heel)?mut:red);
 for(int i=-45;i<45;i++)line(c,hx(i),hy(i),hx(i+1),hy(i+1),0xff53616e,14);for(int i=-45;i<45;i++)line(c,hx(i),hy(i),hx(i+1),hy(i+1),0xff17232c,9);
 for(int i=-45;i<=45;i+=5){line(c,hx(i),hy(i)+9,hx(i),hy(i)+(i%15==0?19:14),i<0?red:i>0?green:Color.WHITE,2);if(i%15==0)centered(c,Integer.toString(Math.abs(i)),hx(i),hy(i)+28,16,Color.WHITE);}
 if(Double.isFinite(learnedHeel)){double v=Math.max(-45,Math.min(45,learnedHeel));line(c,hx(v),hy(v)-19,hx(v),hy(v)+6,Color.WHITE,4);centered(c,(polarWater?"TARGET":"GPS TARGET")+" HEEL "+fmt(Math.abs(v),0)+"°",240,380,15,Color.WHITE);}else centered(c,recordHeel?"HEEL LEARNING":"NO LEARNED HEEL",240,380,13,mut);
 if(Double.isFinite(heel)){double v=Math.max(-45,Math.min(45,heel));p.setColor(0xff53616e);c.drawCircle(hx(v),hy(v),12,p);p.setColor(Color.WHITE);c.drawCircle(hx(v),hy(v),10,p);}
 c.restore();
 double raw=val("depth_transducer_m"),clearance=raw+effectiveOffset();
 compassMetric(c,"DEPTH BELOW KEEL",fmt(clearance,1),!Double.isFinite(effectiveOffset())?"SET KEEL OFFSET":!Double.isFinite(raw)?"NO DEPTH DATA":clearance<=shallowLimit?"SHALLOW WATER • m":"m",left,bottomTop,side,band,DEPTH_COLOR);
 compassMetric(c,"SPEED OVER GROUND",fmt(val("sog_m_s")*1.94384449,1),"kn",right,bottomTop,side,band,SPEED_COLOR);
 }
 void fourData(Canvas c,float width,float height){
 boolean wide=width>=height*1.2f;float band=height/(wide?2f:4f),cellWidth=width/(wide?2f:1f);double h=val("heading_deg"),raw=val("depth_transducer_m"),clearance=raw+effectiveOffset();String ref=frame.optString("heading_reference");boolean valid=Double.isFinite(h)&&("true".equals(ref)||"magnetic".equals(ref))&&!frame.optBoolean("calibrating",false);
 String[] labels={"SPEED OVER GROUND","APPARENT WIND SPEED","HEADING","DEPTH BELOW KEEL"};
 String[] values={fmt(val("sog_m_s")*1.94384449,1),fmt(val("aws_m_s")*1.94384449,1),valid?String.format(Locale.US,"%03d°",Math.floorMod(Math.round(h),360)):"--",fmt(clearance,1)};
 String[] units={"knots","knots",valid?("true".equals(ref)?"TRUE":"MAGNETIC"):"HEADING UNAVAILABLE",!Double.isFinite(effectiveOffset())?"SET KEEL OFFSET":!Double.isFinite(raw)?"NO DEPTH DATA":clearance<=shallowLimit?"SHALLOW WATER • m":"metres"};
 int[] colors={SPEED_COLOR,APPARENT_COLOR,HEADING_COLOR,DEPTH_COLOR};
 for(int i=0;i<4;i++){float top=(wide?i/2:i)*band,x=(wide?i%2+.5f:.5f)*cellWidth;compassMetric(c,labels[i],values[i],units[i],x,top+2,cellWidth,band-4,colors[i]);}
 if(wide){line(c,width/2,4,width/2,height-4,0xff404040,1);line(c,4,band,width-4,band,0xff404040,1);}else for(int i=1;i<4;i++)line(c,8,i*band,width-8,i*band,0xff404040,1);
 }
 double anchorLat=Double.NaN,anchorLon=Double.NaN,anchorRadius=getPreferences(0).getFloat("anchorRadius",30); int radarRange=getPreferences(0).getInt("radarRange",2);
 void radarSettings(){int[] ranges={2,4,8,10,20};new android.app.AlertDialog.Builder(MainActivity.this).setTitle("AIS radar range (NM)").setItems(new String[]{"2","4","8","10","20"},(d,i)->{radarRange=ranges[i];getPreferences(0).edit().putInt("radarRange",radarRange).apply();invalidate();}).show();}
 double lat(){return val("latitude_deg");} double lon(){return val("longitude_deg");}
 boolean position(double a,double b){return Double.isFinite(a)&&Double.isFinite(b)&&Math.abs(a)<=90&&Math.abs(b)<=180;}
 double distance(double a,double b,double d,double e){double x=Math.toRadians(d-a),y=Math.toRadians(e-b);double h=Math.sin(x/2)*Math.sin(x/2)+Math.cos(Math.toRadians(a))*Math.cos(Math.toRadians(d))*Math.sin(y/2)*Math.sin(y/2);return 12742000*Math.asin(Math.sqrt(Math.min(1,Math.max(0,h))));}
 double bearing(double a,double b,double d,double e){double x=Math.toRadians(e-b),p=Math.toRadians(a),q=Math.toRadians(d);return Math.atan2(Math.sin(x)*Math.cos(q),Math.cos(p)*Math.sin(q)-Math.sin(p)*Math.cos(q)*Math.cos(x));}
 void rings(Canvas c,String title,String scale){centered(c,title,240,20,28,Color.WHITE);p.setStyle(Paint.Style.STROKE);p.setColor(0xff355a70);p.setStrokeWidth(2);for(int i=1;i<=3;i++)c.drawCircle(240,230,180*i/3f,p);p.setStyle(Paint.Style.FILL);line(c,60,230,420,230,0xff355a70,1);line(c,240,50,240,410,0xff355a70,1);centered(c,"N",240,42,18,HEADING_COLOR);centered(c,"E",432,230,18,HEADING_COLOR);centered(c,"S",240,422,18,HEADING_COLOR);centered(c,"W",48,230,18,HEADING_COLOR);centered(c,scale,240,445,18,Color.WHITE);}
 void ais(Canvas c){rings(c,"AIS RADAR",radarRange+" NM • NORTH UP");double a=lat(),b=lon();org.json.JSONArray list=currentAis();if(!position(a,b)){centered(c,"NO GPS POSITION",240,230,25,0xffffbb45);return;}if(!fresh||list==null){centered(c,"AIS DATA UNAVAILABLE",240,230,22,0xffffbb45);return;}p.setColor(Color.WHITE);c.drawCircle(240,230,5,p);int shown=0;for(int i=0;i<list.length();i++){JSONObject v=list.optJSONObject(i);if(v==null)continue;double d=v.optDouble("latitude_deg",Double.NaN),e=v.optDouble("longitude_deg",Double.NaN);if(!position(d,e))continue;double r=distance(a,b,d,e)*180/(radarRange*1852.0),ang=bearing(a,b,d,e);if(r>180)continue;float x=240+(float)(r*Math.sin(ang)),y=230-(float)(r*Math.cos(ang));double course=v.optDouble("cog_deg",Double.NaN);if(Double.isFinite(course)){c.save();c.rotate((float)course,x,y);triangle(c,x,y-9,x-6,y+6,x+6,y+6,HEADING_COLOR,false);c.restore();}else{p.setColor(0xff55e47d);c.drawCircle(x,y,5,p);}centered(c,v.optString("name","AIS"),x,y+17,13,0xff55e47d);shown++;}centered(c,shown+" targets in range • tap to zoom",240,470,16,Color.WHITE);}
 void anchor(Canvas c){rings(c,"ANCHOR WATCH",fmt(anchorRadius,0)+" m alarm radius");double a=lat(),b=lon();boolean armed=position(anchorLat,anchorLon);if(!position(a,b)){centered(c,armed?"GPS LOST — WATCH UNAVAILABLE":"NO GPS POSITION",240,230,21,0xffffbb45);return;}if(!armed){centered(c,"TAP TO SET ANCHOR",240,230,23,Color.WHITE);centered(c,"Not armed",240,470,18,0xffffbb45);return;}double d=distance(anchorLat,anchorLon,a,b),ang=bearing(anchorLat,anchorLon,a,b);boolean outside=d>anchorRadius;int color=outside?0xffff3838:0xff55e47d;double r=Math.min(180,d*180/anchorRadius);p.setColor(color);c.drawCircle(240+(float)(r*Math.sin(ang)),230-(float)(r*Math.cos(ang)),9,p);centered(c,fmt(d,1)+" m",240,190,45,Color.WHITE);centered(c,outside?"OUTSIDE ANCHOR LIMIT":"INSIDE ANCHOR LIMIT",240,270,21,color);centered(c,"Foreground visual watch • tap settings",240,470,15,Color.WHITE);}
 void anchorSettings(){android.widget.EditText input=new android.widget.EditText(MainActivity.this);input.setInputType(8194);input.setText(fmt(anchorRadius,0));new android.app.AlertDialog.Builder(MainActivity.this).setTitle("Anchor watch radius (m)").setMessage("Foreground visual watch only. Not a substitute for an independent anchor alarm.").setView(input).setNeutralButton("Disarm",(d,w)->{anchorLat=Double.NaN;anchorLon=Double.NaN;}).setNegativeButton("Cancel",null).setPositiveButton("Set anchor",(d,w)->{try{double radius=Double.parseDouble(input.getText().toString());Snapshot latest=snapshot; long age=android.os.SystemClock.elapsedRealtime()-latest.received; double a=latest.data.optDouble("latitude_deg",Double.NaN),b=latest.data.optDouble("longitude_deg",Double.NaN);if(!Double.isFinite(radius)||radius<5||radius>500||!position(a,b)||latest.received==0||age<0||age>=5000)throw new IllegalArgumentException();anchorRadius=radius;getPreferences(0).edit().putFloat("anchorRadius",(float)radius).apply();anchorLat=a;anchorLon=b;}catch(Exception ex){android.widget.Toast.makeText(MainActivity.this,"Valid GPS and radius 5–500 m required",1).show();}}).show();}
 void environmentReading(Canvas c,String key,String unit,int decimals,int y){double v=val(key);boolean available=Double.isFinite(v);txt(c,fmt(v,decimals)+" "+unit,240,y,52,available?Color.WHITE:0xffffbb45);if(!available)centered(c,"NO SENSOR DATA",240,y+25,16,0xffffbb45);}
 @Override protected void onDraw(Canvas c){super.onDraw(c);c.drawColor(Color.BLACK);if(night){Paint filter=new Paint();filter.setColorFilter(new ColorMatrixColorFilter(new float[]{.65f,.25f,.1f,0,0, 0,0,0,0,0, 0,0,0,0,0, 0,0,0,1,0}));c.saveLayer(0,0,getWidth(),getHeight(),filter);}Snapshot current=snapshot;frame=current.data;long received=current.received;fresh=received>0&&android.os.SystemClock.elapsedRealtime()-received<5000;performance(received);float banner=Math.min(getHeight()/5f,Math.max(32f,32f*getResources().getDisplayMetrics().density));float scale=Math.min(getWidth(),getHeight()-banner)/480f;c.save();float logicalWidth=(page==2||page==7)?getWidth()/scale:480f;float logicalHeight=(page==2||page==7)?(getHeight()-banner)/scale:480f;c.translate((getWidth()-logicalWidth*scale)/2,banner+(getHeight()-banner-logicalHeight*scale)/2);c.scale(scale,scale);sampleDepth();if(page==4)txt(c,names[page],240,29,23,Color.WHITE);
 if(page<2){String prefix=page==0?"a":"t";wind(c,val(prefix+"wa_deg"),val(prefix+"ws_m_s"));}
 else if(page==2){compass(c,logicalWidth,logicalHeight);}
 else if(page==3){depth(c);}
 else if(page==5){ais(c);}else if(page==6){anchor(c);}else if(page==7){fourData(c,logicalWidth,logicalHeight);}else {environmentReading(c,"pressure_hpa","hPa",1,135);environmentReading(c,"temperature_c","°C",1,245);environmentReading(c,"humidity_pct","% RH",0,355);}
 if(page==4){boolean complete=fresh&&Double.isFinite(val("pressure_hpa"))&&Double.isFinite(val("temperature_c"))&&Double.isFinite(val("humidity_pct"));txt(c,complete?"LIVE • SWIPE":fresh?"SENSOR DATA UNAVAILABLE":"NO LIVE DATA • CONNECT TO MARINE WI-FI",240,473,16,complete?0xff43c986:0xffffd530);}c.restore();if(night)c.restore();{p.setStyle(Paint.Style.FILL);p.setColor(fresh?0xff17232c:0xff663000);c.drawRect(0,0,getWidth(),banner,p);centered(c,fresh?"SETTINGS ▼":received==0?"NO LIVE DATA • SETTINGS ▼":"LIVE DATA LOST • SETTINGS ▼",getWidth()/2f,banner/2f,Math.min(banner*.55f,getWidth()/36f),0xffffdf80);}if(running)postInvalidateDelayed(200);}
 @Override public boolean onTouchEvent(android.view.MotionEvent e){if(e.getAction()==0){down=e.getX();downY=e.getY();return true;}if(e.getAction()==1){float dx=e.getX()-down;if(downY<Math.max(48f,48f*getResources().getDisplayMetrics().density)&&e.getY()-downY>30&&Math.abs(dx)<100 || downY<32*getResources().getDisplayMetrics().density&&Math.abs(dx)<20&&Math.abs(e.getY()-downY)<20){settings();return true;}if((page==3||page==7)&&downY-e.getY()>50&&Math.abs(dx)<50){settings();return true;}if(Math.abs(dx)>30){page=(page+(dx<0?1:names.length-1))%names.length;invalidate();}else if(Math.abs(dx)<20&&Math.abs(e.getY()-downY)<20){if(page==5){radarSettings();}else if(page==6){anchorSettings();}}return true;}return true;}
 }
}
