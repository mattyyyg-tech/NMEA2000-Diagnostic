// Read-only wireless bridge. Master: WPA2 soft AP, receiver: station.
// No wireless data is ever written to CAN. Restart required after mode changes.
constexpr uint16_t GW_RAW=10112,GW_JSON=10113;
enum GatewayMode:uint8_t{GW_OFF,GW_MASTER,GW_CLIENT};
GatewayMode gwMode=GW_OFF;
String gwSsid,gwPass;WiFiUDP gwUdp,gwJson;WebServer gwWeb(80);
bool gwReady=false;uint32_t gwLastRx=0,gwLastAttempt=0,gwLastTx=0;
QueueHandle_t gwQueue=nullptr;
lv_obj_t *gwPanel=nullptr,*gwModeChoice=nullptr,*gwSsidField=nullptr,*gwPassField=nullptr,*gwStatus=nullptr,*gwKeyboard=nullptr;
struct __attribute__((packed)) GwFrame{uint32_t magic,pgn;uint8_t src,dst,pri,len;uint8_t data[223];};
struct GwQueued{GwFrame frame;uint32_t at;};
struct __attribute__((packed)) GwSensor{uint32_t magic;uint8_t flags,quality;float h,heel,pitch,rot,p,t,rh;};
constexpr uint32_t GW_MAGIC=0x32494d47,GW_SENSOR=0x53494d47;
bool gatewayClient(){return gwMode==GW_CLIENT;}
bool gwAllowed(uint32_t p,int n){
 switch(p){
 case 126992:return n>=8;case 127250:return n>=8;case 127251:return n>=5;case 127257:return n>=7;case 127258:return n>=6;
 case 127488:return n>=3;case 128259:return n>=3;case 128267:return n>=5;case 129025:return n>=8;case 129026:return n>=6;
 case 129029:return n>=43;case 129038:return n>=26;case 129039:return n>=25;case 129283:return n>=6;case 129284:return n>=34;
 case 129794:return n>=74;case 129809:return n>=25;case 129810:return n>=32;
 case 130306:return n>=6;case 130310:return n>=8;case 130311:return n>=8;case 130312:return n>=7;case 130313:return n>=8;case 130314:return n>=7;case 130316:return n>=7;default:return false;
 }
}
void gatewayQueue(uint32_t p,uint8_t src,uint8_t dst,uint8_t pri,const uint8_t* b,int n){
 if(gwMode!=GW_MASTER||!gwQueue||n<1||n>223||!gwAllowed(p,n))return;
 GwQueued q={};q.at=millis();q.frame.magic=GW_MAGIC;q.frame.pgn=p;q.frame.src=src;q.frame.dst=dst;q.frame.pri=pri;q.frame.len=n;memcpy(q.frame.data,b,n);xQueueSend(gwQueue,&q,0);
}
void gwSend(WiFiUDP& u,uint16_t port,const uint8_t* b,size_t n){
 if(!gwReady)return;
 if(u.beginPacket(IPAddress(192,168,4,255),port)){u.write(b,n);u.endPacket();}
}
String gwPayload="{}";
void gatewayBoot(){
 Preferences p;const char* ssid="Matty G Tech";const char* pw="12345678";
 gwSsid=ssid;gwPass=pw;
 gwMode=GW_MASTER;
 if(p.begin("marinewifi",false)){
   uint8_t m=p.getUChar("mode",GW_MASTER);gwMode=m<=2?GatewayMode(m):GW_MASTER;
   if(gwMode==GW_CLIENT){gwSsid=p.getString("ssid",ssid);gwPass=p.getString("pass",pw);}
   else {if(p.getString("ssid","")!=ssid)p.putString("ssid",ssid);if(p.getString("pass","")!=pw)p.putString("pass",pw);}
   if(!p.isKey("mode"))p.putUChar("mode",gwMode);
   p.end();
 }
 if(gwMode==GW_MASTER){gwPayload.reserve(1024);gwQueue=xQueueCreate(32,sizeof(GwQueued));WiFi.mode(WIFI_AP);gwReady=gwQueue&&WiFi.softAP(gwSsid.c_str(),gwPass.c_str(),6,0,4);if(gwReady){gwWeb.on("/data.json",HTTP_GET,[]{gwWeb.sendHeader("Cache-Control","no-store");gwWeb.send(200,"application/json",gwPayload);});gwWeb.on("/",HTTP_GET,[]{gwWeb.send(200,"text/html","<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'><title>Marine instruments</title><style>body{background:#080a0b;color:white;font:24px Arial}pre{white-space:pre-wrap;font-size:18px}</style><h2>Marine instruments</h2><p>Read-only live data (SI units and degrees)</p><pre id=d>Waiting</pre><script>async function f(){try{let r=await fetch('/data.json',{cache:'no-store'});if(!r.ok)throw 0;document.getElementById('d').textContent=JSON.stringify(await r.json(),null,2)}catch(e){document.getElementById('d').textContent='DATA LOST'}setTimeout(f,1000)}f()</script>");});gwWeb.begin();}}
 else if(gwMode==GW_CLIENT){WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin(gwSsid.c_str(),gwPass.c_str());}
 else WiFi.mode(WIFI_OFF);
}
void gatewayPoll(){
 if(gwMode==GW_MASTER&&gwReady){GwQueued q;for(int i=0;i<12&&xQueueReceive(gwQueue,&q,0)==pdTRUE;i++)if(millis()-q.at<500)gwSend(gwUdp,GW_RAW,(uint8_t*)&q.frame,offsetof(GwFrame,data)+q.frame.len);gwWeb.handleClient();}
 if(gwMode!=GW_CLIENT)return;
 if(WiFi.status()!=WL_CONNECTED){if(gwReady){gwUdp.stop();gwReady=false;}if(millis()-gwLastAttempt>5000){gwLastAttempt=millis();WiFi.reconnect();}return;}
 if(!gwReady){gwReady=gwUdp.begin(GW_RAW);if(!gwReady)return;}
 for(int i=0;i<16;i++){
 int n=gwUdp.parsePacket();if(n<=0)break;uint8_t bytes[sizeof(GwFrame)]={};IPAddress source=gwUdp.remoteIP();if(n>int(sizeof bytes)){while(gwUdp.available())gwUdp.read();continue;}int got=gwUdp.read(bytes,n);
 if(got!=n||n<4||source!=WiFi.gatewayIP())continue;
 uint32_t magic;memcpy(&magic,bytes,4);
 if(magic==GW_MAGIC&&n>=int(offsetof(GwFrame,data))){GwFrame f={};memcpy(&f,bytes,n);if(f.len>0&&f.len<=223&&n==int(offsetof(GwFrame,data)+f.len)&&f.pri<=7&&gwAllowed(f.pgn,f.len)){marine_wifi_decode(f.pgn,f.src,f.dst,f.pri,f.data,f.len);gwLastRx=millis();}}
 else if(magic==GW_SENSOR&&n==sizeof(GwSensor)){GwSensor a;memcpy(&a,bytes,n);uint32_t now=millis();imuSeen=(a.flags&1)&&a.quality<=3&&isfinite(a.h)&&a.h>=0&&a.h<360&&isfinite(a.heel)&&fabsf(a.heel)<=180&&isfinite(a.pitch)&&fabsf(a.pitch)<=90;imuHeading=a.h;heel=a.heel;pitch=a.pitch;imuQuality=a.quality;imuStamp=now;gyroSeen=(a.flags&2)&&isfinite(a.rot)&&fabsf(a.rot)<720;rot=a.rot;gyroStamp=now;envSeen=(a.flags&4)&&isfinite(a.p)&&a.p>=300&&a.p<=1100&&isfinite(a.t)&&a.t>=-40&&a.t<=85&&isfinite(a.rh)&&a.rh>=0&&a.rh<=100;pressure=a.p;temp=a.t;humidity=a.rh;envStamp=now;gwLastRx=now;}
 }
}
void gatewayPublish(uint32_t now,const Nav& n,float mag,float aws,float awa,float tws,float twa,float sog){
 if(gwMode!=GW_MASTER||!gwReady||now-gwLastTx<200)return;gwLastTx=now;
 GwSensor a={};a.magic=GW_SENSOR;bool cal=swing.phase!=CompassSwing::Idle;
 if(!cal&&localHeadingValid(now)&&imuQuality==3)a.flags|=1;if(!cal&&gyroSeen&&now-gyroStamp<350)a.flags|=2;if(envSeen&&now-envStamp<5000)a.flags|=4;
 a.quality=imuQuality;a.h=imuHeading;a.heel=heel;a.pitch=pitch;a.rot=rot;a.p=pressure;a.t=temp;a.rh=humidity;gwSend(gwUdp,GW_RAW,(uint8_t*)&a,sizeof a);
 // JSON uses explicit units and null for missing data; never pretend COG is heading.
 StaticJsonDocument<2048> j; j["protocol"]="marine-instruments-1";j["uptime_ms"]=now;j["heading_reference"]="magnetic";j["calibrating"]=cal;
 auto put=[&](const char* key,float v){if(isfinite(v))j[key]=v;else j[key]=nullptr;};
 put("heading_deg",cal|| (localHeadingValid(now)&&imuQuality<3)?NAN:mag);put("heel_deg",a.flags&1?heel:NAN);put("pitch_deg",a.flags&1?pitch:NAN);put("rot_deg_s",a.flags&2?rot:NAN);
 put("aws_m_s",aws);put("awa_deg",awa);put("tws_m_s",cal?NAN:tws);put("twa_deg",cal?NAN:twa);put("sog_m_s",sog);put("stw_m_s",fresh(n.waterSpeed,now)?n.waterSpeed.a:NAN);j["true_wind_estimated"]=trueWindEstimated;put("cog_true_deg",fresh(n.gps,now)&&n.gps.c==0?n.gps.a:NAN);
 put("latitude_deg",fresh(n.position,now)?n.position.a:NAN);put("longitude_deg",fresh(n.position,now)?n.position.b:NAN);put("depth_transducer_m",fresh(n.depth,now)?n.depth.a:NAN);
 put("waypoint_bearing_deg",fresh(n.waypoint,now)?n.waypoint.a:NAN);j["waypoint_reference"]=fresh(n.waypoint,now)?(n.waypoint.b==0?"true":"magnetic"):"unknown";
 auto w=weatherView(now,n);put("pressure_hpa",w.p);put("temperature_c",w.t);put("humidity_pct",w.rh);put("dew_point_c",w.dew);
 gwPayload.remove(0);serializeJson(j,gwPayload);gwSend(gwJson,GW_JSON,(const uint8_t*)gwPayload.c_str(),gwPayload.length());
}
void gwClose(lv_event_t*){if(gwPanel){lv_obj_del(gwPanel);gwPanel=nullptr;gwKeyboard=nullptr;}}
void gwSave(lv_event_t*){
 int m=lv_dropdown_get_selected(gwModeChoice);String ssid=lv_textarea_get_text(gwSsidField),pw=lv_textarea_get_text(gwPassField);if(m!=GW_CLIENT){ssid="Matty G Tech";pw="12345678";}
 if(m&&(!ssid.length()||ssid.length()>32||pw.length()<8||pw.length()>63)){lv_label_set_text(gwStatus,"SSID 1-32; password 8-63");return;}
 Preferences p;if(!p.begin("marinewifi",false)){lv_label_set_text(gwStatus,"SETTINGS SAVE FAILED");return;}
 bool ok=p.putString("ssid",ssid)>0&&p.putString("pass",pw)>0&&p.putUChar("mode",m)==1;p.end();
 if(!ok){lv_label_set_text(gwStatus,"SETTINGS SAVE FAILED");return;}
 // Explicit save/restart. No runtime mode switch or CAN feedback loop.
 ESP.restart();
}
void gwEdit(lv_event_t* e){auto t=lv_event_get_target(e);lv_keyboard_set_textarea(gwKeyboard,t);lv_obj_clear_flag(gwKeyboard,LV_OBJ_FLAG_HIDDEN);}
void gwKey(lv_event_t*){lv_obj_add_flag(gwKeyboard,LV_OBJ_FLAG_HIDDEN);lv_keyboard_set_textarea(gwKeyboard,nullptr);}
void gatewaySettings(lv_event_t*){
 if(gwPanel)return;gwPanel=lv_obj_create(lv_layer_top());lv_obj_set_size(gwPanel,480,480);lv_obj_set_pos(gwPanel,0,0);lv_obj_set_style_bg_color(gwPanel,lv_color_black(),0);lv_obj_set_style_bg_opa(gwPanel,LV_OPA_COVER,0);lv_obj_set_style_pad_all(gwPanel,0,0);lv_obj_clear_flag(gwPanel,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
 text(gwPanel,"WI-FI GATEWAY",&inter_24,240,28);gwModeChoice=lv_dropdown_create(gwPanel);lv_dropdown_set_options(gwModeChoice,"OFF / WIRED\nMASTER / TRANSMIT\nCLIENT / RECEIVE");lv_dropdown_set_selected(gwModeChoice,gwMode);lv_obj_set_size(gwModeChoice,420,52);lv_obj_set_pos(gwModeChoice,30,55);
 text(gwPanel,"NETWORK NAME",&inter_16,240,124);gwSsidField=lv_textarea_create(gwPanel);lv_textarea_set_one_line(gwSsidField,true);lv_textarea_set_max_length(gwSsidField,32);lv_textarea_set_text(gwSsidField,gwSsid.c_str());lv_obj_set_size(gwSsidField,420,48);lv_obj_set_pos(gwSsidField,30,138);lv_obj_add_event_cb(gwSsidField,gwEdit,LV_EVENT_CLICKED,nullptr);
 text(gwPanel,"NETWORK PASSWORD (KEEP PRIVATE)",&inter_16,240,205);gwPassField=lv_textarea_create(gwPanel);lv_textarea_set_one_line(gwPassField,true);lv_textarea_set_max_length(gwPassField,63);lv_textarea_set_text(gwPassField,gwPass.c_str());lv_obj_set_size(gwPassField,420,48);lv_obj_set_pos(gwPassField,30,219);lv_obj_add_event_cb(gwPassField,gwEdit,LV_EVENT_CLICKED,nullptr);
 String status=gwMode==GW_MASTER?(gwReady?"MASTER: "+String(WiFi.softAPgetStationNum())+" CLIENTS":"MASTER FAILED"):gwMode==GW_CLIENT?(gwLastRx&&millis()-gwLastRx<5000?"RECEIVING DATA":"WAITING FOR DATA"):"WIRED / WIFI OFF";
 gwStatus=text(gwPanel,status.c_str(),&inter_16,240,291);
 extraButton(gwPanel,"SAVE AND RESTART",320,gwSave);extraButton(gwPanel,"CANCEL",386,gwClose);
 gwKeyboard=lv_keyboard_create(gwPanel);lv_obj_set_size(gwKeyboard,480,240);lv_obj_align(gwKeyboard,LV_ALIGN_BOTTOM_MID,0,0);lv_obj_add_event_cb(gwKeyboard,gwKey,LV_EVENT_READY,nullptr);lv_obj_add_event_cb(gwKeyboard,gwKey,LV_EVENT_CANCEL,nullptr);lv_obj_add_flag(gwKeyboard,LV_OBJ_FLAG_HIDDEN);
}
