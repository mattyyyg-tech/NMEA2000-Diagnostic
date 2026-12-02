#include <Arduino.h>
#include <WiFi.h>
#include "SD_Card.h"
#include <stdio.h>
#include <dirent.h>
#include <lvgl.h>
#if LV_FONT_MONTSERRAT_20
#define DIAG_FONT (&lv_font_montserrat_20)
#else
#define DIAG_FONT LV_FONT_DEFAULT
#endif
#include <driver/twai.h>
#include "nmea2000_config.h"
#include <vector>
#include <algorithm>
#include <cmath>
struct Def {uint32_t p; const char* name; int bit,len; bool sign; double scale,offset; const char* unit; double factor; const char* display; int ref=-1;};
static const Def defs[]={
{0,"True wind speed",0,0,false,0,0,"",1,"kn"},
{0,"True wind angle",0,0,false,0,0,"",1,"deg"},
{0,"Apparent wind speed",0,0,false,0,0,"",1,"kn"},
{0,"Apparent wind angle",0,0,false,0,0,"",1,"deg"},
{0,"Calculated true heading",0,0,false,0,0,"",1,"deg T"},
{0,"True wind direction (experimental)",0,0,false,0,0,"",1,"deg T"},
{65306,"EXPERIMENTAL Raymarine magnetic",16,16,false,360.0/32768,0,"deg",1,"deg M"},
{65306,"EXPERIMENTAL Raymarine true",16,16,false,360.0/32768,0,"deg",1,"deg T"},
{65359,"Raymarine heading candidate",0,0,false,0,0,"",1,""},
{130577,"Direction data (raw)",0,0,false,0,0,"",1,""},
{126720,"Addressed proprietary (raw)",0,0,false,0,0,"",1,""},
{127250,"True heading received",8,16,false,.0001,0,"rad",57.2957795,"deg T",0},
{127250,"Magnetic heading received",8,16,false,.0001,0,"rad",57.2957795,"deg M",1},
{127250,"Heading variation",40,16,true,.0001,0,"rad",57.2957795,"deg"},
{127250,"Heading reference",56,2,false,1,0,"enum",1,""},
{127251,"Rate of turn",8,32,true,3.125e-8,0,"rad/s",57.2957795,"deg/s"},
{130306,"Received PGN: water wind speed",8,16,false,.01,0,"m/s",1.943844,"kn",4},
{130306,"Received PGN: north wind speed",8,16,false,.01,0,"m/s",1.943844,"kn",0},
{130306,"Magnetic wind direction",24,16,false,.0001,0,"rad",57.2957795,"deg M",1},

{126992,"System time: source",8,4,false,1,0,"enum",1,"enum"},
{126992,"System date",16,16,false,1,0,"days",1,"days"},
{126992,"System time UTC",32,32,false,0.0001,0,"s",1,"s"},
{126993,"Heartbeat interval",0,16,false,0.01,0,"s",1,"s"},
{126993,"Heartbeat sequence",16,8,false,1,0,"",1,""},
{127258,"Magnetic variation",32,16,true,0.0001,0,"rad",57.2957795,"deg"},
{129283,"Cross-track error",16,32,true,0.01,0,"m",1,"m"},
{129284,"Distance to waypoint",8,32,false,0.01,0,"m",1,"m"},
{129284,"Bearing origin to destination",64,16,false,0.0001,0,"rad",57.2957795,"deg"},
{129284,"Bearing to waypoint",80,16,false,0.0001,0,"rad",57.2957795,"deg"},
{129284,"Origin waypoint ID",96,32,false,1,0,"",1,""},
{129284,"Destination waypoint ID",128,32,false,1,0,"",1,""},
{129284,"Waypoint latitude",160,32,true,1e-7,0,"deg",1,"deg"},
{129284,"Waypoint longitude",192,32,true,1e-7,0,"deg",1,"deg"},
{129284,"Waypoint closing speed",224,16,true,0.01,0,"m/s",1.943844,"kn"},
{129539,"GNSS desired mode",8,3,false,1,0,"enum",1,"enum"},
{129539,"GNSS actual mode",11,3,false,1,0,"enum",1,"enum"},
{129539,"HDOP",16,16,true,0.01,0,"",1,""},
{129539,"VDOP",32,16,true,0.01,0,"",1,""},
{129539,"TDOP",48,16,true,0.01,0,"",1,""},
{129540,"Satellites in view",16,8,false,1,0,"",1,""},
{130310,"Water temperature",8,16,false,0.01,0,"K",1,"K"},
{130310,"Outside air temperature",24,16,false,0.01,0,"K",1,"K"},
{130310,"Atmospheric pressure",40,16,false,100,0,"Pa",0.01,"hPa"},
{130312,"Temperature instance",8,8,false,1,0,"",1,""},
{130312,"Temperature source",16,8,false,1,0,"enum",1,"enum"},
{130312,"Actual temperature",24,16,false,0.01,0,"K",1,"K"},
{130312,"Set temperature",40,16,false,0.01,0,"K",1,"K"},
{126208,"Group function code",0,8,false,1,0,"enum",1,"enum"},
{126208,"Group function target PGN",8,24,false,1,0,"",1,""},
{129285,"Route and waypoint information",0,0,false,0,0,"",1,""},
{130822,"Proprietary 130822",0,0,false,0,0,"",1,""},
{130824,"Proprietary 130824",0,0,false,0,0,"",1,""},
{130846,"Proprietary 130846",0,0,false,0,0,"",1,""},

{130306,"Apparent wind angle",24,16,false,.0001,0,"rad",57.2957795,"deg",2},{130306,"Apparent wind speed",8,16,false,.01,0,"m/s",1.943844,"kn",2},{130306,"Received PGN: boat true wind angle",24,16,false,.0001,0,"rad",57.2957795,"deg",3},{130306,"Received PGN: boat true wind speed",8,16,false,.01,0,"m/s",1.943844,"kn",3},{130306,"Received PGN: north wind direction",24,16,false,.0001,0,"rad",57.2957795,"deg",0},{130306,"Received PGN: water wind angle",24,16,false,.0001,0,"rad",57.2957795,"deg",4},
{127250,"Heading",8,16,false,.0001,0,"rad",57.2957795,"deg"},{128267,"Depth",8,32,false,.01,0,"m",1,"m"},{128267,"Depth offset",40,16,true,.001,0,"m",1,"m"},{128259,"Water speed",8,16,false,.01,0,"m/s",1.943844,"kn"},{129026,"COG",16,16,false,.0001,0,"rad",57.2957795,"deg"},{129026,"SOG",32,16,false,.01,0,"m/s",1.943844,"kn"},{129025,"Latitude",0,32,true,1e-7,0,"deg",1,"deg"},{129025,"Longitude",32,32,true,1e-7,0,"deg",1,"deg"},{127245,"Rudder",32,16,true,.0001,0,"rad",57.2957795,"deg"},{127508,"Battery voltage",8,16,true,.01,0,"V",1,"V"},{127508,"Battery current",24,16,true,.1,0,"A",1,"A"},{127488,"Engine RPM",8,16,false,.25,0,"rpm",1,"rpm"},{127488,"Engine boost",24,16,false,100,0,"Pa",.001,"kPa"},{127505,"Tank level",8,16,true,.004,0,"%",1,"%"},{127505,"Tank capacity",24,32,false,.1,0,"L",1,"L"},
{127489,"Engine oil pressure",8,16,false,100,0,"Pa",.001,"kPa"},{127489,"Engine oil temperature",24,16,false,.1,0,"K",1,"K"},{127489,"Coolant temperature",40,16,false,.01,0,"K",1,"K"},{127489,"Alternator voltage",56,16,true,.01,0,"V",1,"V"},{127489,"Fuel flow",72,16,true,.1,0,"L/h",1,"L/h"},{127489,"Engine hours",88,32,false,1,0,"s",1.0/3600,"h"},{127489,"Coolant pressure",120,16,false,100,0,"Pa",.001,"kPa"},{127489,"Fuel pressure",136,16,false,1000,0,"Pa",.001,"kPa"},{127489,"Engine status 1",160,16,false,1,0,"bits",1,"bits"},{127489,"Engine status 2",176,16,false,1,0,"bits",1,"bits"},{127489,"Engine load",192,8,true,1,0,"%",1,"%"},{127489,"Engine torque",200,8,true,1,0,"%",1,"%"},{127505,"Tank fluid type",4,4,false,1,0,"enum",1,"enum"},{127505,"Tank instance",0,4,false,1,0,"index",1,"index"},{127493,"Transmission gear",8,2,false,1,0,"enum",1,"enum"},{127493,"Transmission oil pressure",16,16,false,100,0,"Pa",.001,"kPa"},{127493,"Transmission oil temperature",32,16,false,.1,0,"K",1,"K"},{127493,"Transmission (raw frames)",0,0,false,0,0,"",0,""},{127497,"Engine trip (raw frames)",0,0,false,0,0,"",0,""},{127498,"Engine static (raw frames)",0,0,false,0,0,"",0,""},{127237,"Autopilot (raw frames)",0,0,false,0,0,"",0,""},{129029,"GNSS (raw frames)",0,0,false,0,0,"",0,""},{129038,"AIS A (raw frames)",0,0,false,0,0,"",0,""},{129039,"AIS B (raw frames)",0,0,false,0,0,"",0,""},{126996,"Product info (raw frames)",0,0,false,0,0,"",0,""},{60928,"Address claim (raw frame)",0,0,false,0,0,"",0,""}};
struct Frame {uint32_t p,id,at,count; uint8_t src,dst,n,instance,ref; uint8_t b[223];};
struct Packet {Frame f; uint8_t seq,next,total;};
static std::vector<Packet> packets;
static bool fast(uint32_t p){switch(p){case 126464:case 130577:case 126720:case 126208:case 129285:case 129540:case 130822:case 130824:case 130846:case 126996:case 126998:case 127237:case 127489:case 127497:case 127498:case 129029:case 129038:case 129039:case 129794:case 129284:case 128275:return true;default:return false;}}
static bool assemble(Frame& f){if(!fast(f.p))return true;if(f.n<2)return false;uint8_t seq=f.b[0]>>5,idx=f.b[0]&31;auto it=std::find_if(packets.begin(),packets.end(),[&](const Packet& a){return a.f.id==f.id&&a.seq==seq;});if(idx==0){if(it!=packets.end())packets.erase(it);if(f.b[1]==0||f.b[1]>223)return false;if(packets.size()>=32)packets.erase(packets.begin());Packet a={};a.f=f;a.seq=seq;a.next=1;a.total=f.b[1];a.f.n=std::min<int>(f.n-2,a.total);memmove(a.f.b,f.b+2,a.f.n);packets.push_back(a);it=packets.end()-1;}else{if(it==packets.end())return false;if(it->next!=idx||f.at-it->f.at>750){packets.erase(it);return false;}int n=std::min<int>(f.n-1,it->total-it->f.n);memcpy(it->f.b+it->f.n,f.b+1,n);it->f.n+=n;it->next++;it->f.at=f.at;}if(it->f.n<it->total)return false;f=it->f;packets.erase(it);return true;}
static std::vector<Frame> frames; static lv_obj_t *list,*detail,*status,*body; static std::vector<lv_obj_t*> labels; static std::vector<uint32_t> unknown; static int selected=-1; static bool ready=false; static uint32_t last=0,dropped=0;
static uint32_t pgn(uint32_t id){uint32_t p=(id>>8)&0x3ffff; return ((p>>8)&255)<240?p&0x3ff00:p;}
static bool match(const Def& d,const Frame& f){return d.p==f.p&&(d.ref<0||d.ref==f.ref)&&(d.p!=65306||(f.n==8&&((f.b[0]|(f.b[1]<<8))&2047)==1851));}
static bool value(const Def& d,const Frame& f,int64_t& raw){if(!d.len||d.bit+d.len>f.n*8)return false; uint64_t u=0; for(int i=0;i<d.len;i++)u|=uint64_t((f.b[(d.bit+i)/8]>>((d.bit+i)%8))&1)<<i; uint64_t max=(1ULL<<(d.len-(d.sign?1:0)))-1; raw=u; if(d.sign&&(u&(1ULL<<(d.len-1))))raw=int64_t(u)-(1LL<<d.len); return d.len<8 || raw<int64_t(max-1);}
static bool fresh(const Frame& f){return millis()-f.at<5000;}
static double wrap(double a){a=fmod(a,2*PI);return a<0?a+2*PI:a;}
static bool readField(const Frame& f,int bit,int len,bool sign,double scale,double& out){
 Def d={f.p,"",bit,len,sign,scale,0,"",1,""};int64_t raw;if(!value(d,f,raw))return false;out=raw*scale;return true;
}
static bool latestField(uint32_t p,int ref,int bit,int len,bool sign,double scale,double& out){
 const Frame* best=nullptr;double v;for(auto& f:frames)if(f.p==p&&(ref<0||f.ref==ref)&&fresh(f)&&readField(f,bit,len,sign,scale,v)&&(!best||millis()-f.at<millis()-best->at)){best=&f;out=v;}return best!=nullptr;
}
static bool experimentalHeading(const Frame& f,bool truth,double& h){if(f.p!=65306||f.n!=8||((f.b[0]|(f.b[1]<<8))&2047)!=1851||!fresh(f))return false;unsigned raw=f.b[2]|(f.b[3]<<8);if(raw>=32768)return false;h=raw*360.0/32768;if(truth){double v;if(!latestField(127258,-1,32,16,true,.0001,v))return false;h=fmod(h+v*RAD_TO_DEG+360,360);}return true;}
static bool trueHeading(double& h){
 if(latestField(127250,0,8,16,false,.0001,h)&&h<=2*PI)return true;
 double m,v;if(!latestField(127250,1,8,16,false,.0001,m)||m>2*PI)return false;
 if(!latestField(127250,1,40,16,true,.0001,v)&&!latestField(127258,-1,32,16,true,.0001,v))return false;
 h=wrap(m+v);return true;
}
static bool windHeading(double& h){if(trueHeading(h))return true;for(auto& f:frames){double deg;if(experimentalHeading(f,true,deg)){h=deg*DEG_TO_RAD;return true;}}return false;}
static bool calculated(int i,double& result){
 double h;if(i==4){if(!trueHeading(h))return false;result=h*RAD_TO_DEG;return true;}
 double a,w;const Frame* best=nullptr;
 for(auto& f:frames){double aa,ww;if(f.p==130306&&f.ref==2&&fresh(f)&&readField(f,24,16,false,.0001,aa)&&aa<=2*PI&&readField(f,8,16,false,.01,ww)&&(!best||millis()-f.at<millis()-best->at)){best=&f;a=aa;w=ww;}}
 if(!best)return false;
 if(i==2){result=w*1.943844;return true;}if(i==3){result=a*RAD_TO_DEG;return true;}
 double x=w*cos(a),y=w*sin(a),speed;
 if(i==0||i==1||i==5){if(!latestField(128259,-1,8,16,false,.01,speed))return false;x-=speed;if(i==0){result=hypot(x,y)*1.943844;return true;}if(hypot(x,y)<.01)return false;double angle=atan2(y,x);if(i==5){if(!windHeading(h))return false;angle+=h;}result=wrap(angle)*RAD_TO_DEG;return true;}
 if(!trueHeading(h))return false;
 const Frame* gps=nullptr;double cog,sog;for(auto& f:frames){double c,g;if(f.p==129026&&f.ref==0&&fresh(f)&&readField(f,16,16,false,.0001,c)&&c<=2*PI&&readField(f,32,16,false,.01,g)&&(!gps||millis()-f.at<millis()-gps->at)){gps=&f;cog=c;sog=g;}}
 if(!gps)return false;
 x=w*cos(h+a)-sog*cos(cog);y=w*sin(h+a)-sog*sin(cog);
 if(i==2){result=hypot(x,y)*1.943844;return true;}if(hypot(x,y)<.01)return false;result=wrap(atan2(y,x))*RAD_TO_DEG;return true;
}
static lv_obj_t *inspect,*inspectText; static int filter=-1; static bool inspecting=false; struct RawStream {uint32_t id,p,count,first,at; uint8_t n,b[8],lo[8],hi[8],changed;}; static std::vector<RawStream> rawStreams; static uint32_t rawDropped=0;
static void capture(const Frame& f){auto it=std::find_if(rawStreams.begin(),rawStreams.end(),[&](const RawStream& r){return r.id==f.id;});if(it==rawStreams.end()){if(rawStreams.size()>=512){rawDropped++;return;}RawStream r={};r.id=f.id;r.p=f.p;r.first=r.at=f.at;r.count=1;r.n=f.n;memcpy(r.b,f.b,f.n);memcpy(r.lo,f.b,f.n);memcpy(r.hi,f.b,f.n);rawStreams.push_back(r);return;}auto& r=*it;r.changed=0;for(int j=0;j<f.n;j++){if(j>=r.n){r.lo[j]=r.hi[j]=f.b[j];}else{if(r.b[j]!=f.b[j])r.changed|=1<<j;r.lo[j]=std::min(r.lo[j],f.b[j]);r.hi[j]=std::max(r.hi[j],f.b[j]);}r.b[j]=f.b[j];}r.n=f.n;r.at=f.at;r.count++;}
static bool setBusMode(bool tx){twai_stop();twai_driver_uninstall();twai_general_config_t g=TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)CAN_TX_PIN,(gpio_num_t)CAN_RX_PIN,tx?TWAI_MODE_NORMAL:TWAI_MODE_LISTEN_ONLY);g.tx_queue_len=tx?16:0;g.rx_queue_len=512;twai_timing_config_t t=TWAI_TIMING_CONFIG_250KBITS();twai_filter_config_t a=TWAI_FILTER_CONFIG_ACCEPT_ALL();ready=twai_driver_install(&g,&t,&a)==ESP_OK&&twai_start()==ESP_OK;return ready;}
static bool active=false; static uint32_t claimAt=0; static uint8_t ownAddress=254; static uint8_t ownName[8]={}; static lv_obj_t* activeText=nullptr; static bool occupied[254]={};
static FILE* logFile=nullptr; static lv_obj_t* logText=nullptr; static uint32_t logRows=0,logFlush=0; static char logPath[80]=""; static bool logError=false;
static void logFrame(const char* dir,uint32_t id,const uint8_t* b,unsigned n){if(!logFile)return;char hex[17]={};for(unsigned j=0;j<n&&j<8;j++)snprintf(hex+2*j,3,"%02X",b[j]);if(fprintf(logFile,"%lu,%s,%08lX,%lu,%u,%s\n",(unsigned long)millis(),dir,(unsigned long)id,(unsigned long)pgn(id),unsigned(id&255),hex)<0){fclose(logFile);logFile=nullptr;logError=true;}else logRows++;}
static void logToggle(lv_event_t*){if(logFile){fclose(logFile);logFile=nullptr;lv_label_set_text(logText,"RECORD");return;}if(!SD_IsMounted()){lv_label_set_text(logText,"NO SD");return;}for(unsigned i=0;i<10000;i++){snprintf(logPath,sizeof logPath,"/sdcard/diag%04u.csv",i);FILE* existing=fopen(logPath,"rb");if(existing){fclose(existing);continue;}logFile=fopen(logPath,"wb");break;}if(!logFile){lv_label_set_text(logText,"SD ERROR");return;}logRows=0;logError=false;fprintf(logFile,"millis,direction,can_id,pgn,source,hex\n");lv_label_set_text(logText,"STOP LOG");}
static void findLatestLog(){DIR* d=opendir("/sdcard");if(!d)return;int best=-1;while(auto* e=readdir(d)){unsigned n;char tail;if(sscanf(e->d_name,"diag%4u.csv%c",&n,&tail)==1&&strlen(e->d_name)==12&&int(n)>best)best=n;}closedir(d);if(best>=0)snprintf(logPath,sizeof logPath,"/sdcard/diag%04d.csv",best);}
static void serialLogs(){static String cmd;static FILE* transfer=nullptr;static unsigned long remaining=0;if(transfer){if(Serial.availableForWrite()>=64){uint8_t b[64];size_t n=fread(b,1,std::min<unsigned long>(64,remaining),transfer);if(n){Serial.write(b,n);remaining-=n;}if(!n||!remaining){fclose(transfer);transfer=nullptr;Serial.print("\nENDLOG\n");}}return;}while(Serial.available()){char c=Serial.read();if(c=='\n'){cmd.trim();if(cmd=="N2KLOG"&&!logFile)findLatestLog();if(cmd=="N2KLOG"&&!logFile&&logPath[0]){transfer=fopen(logPath,"rb");if(transfer){fseek(transfer,0,SEEK_END);remaining=ftell(transfer);rewind(transfer);Serial.printf("BEGINLOG %lu\n",remaining);}else Serial.println("NOLOG");}else if(cmd=="N2KLOG")Serial.println("NOLOG");cmd="";}else if(cmd.length()<40)cmd+=c;}}
static bool sendFrame(uint32_t id,const uint8_t* data,uint8_t n){twai_message_t m={};m.identifier=id;m.extd=1;m.data_length_code=n;m.ss=1;memcpy(m.data,data,n);bool ok=twai_transmit(&m,0)==ESP_OK;if(ok)logFrame("TX_QUEUED",id,data,n);return ok;}
static void activeToggle(lv_event_t*){if(active){active=false;setBusMode(false);lv_label_set_text(activeText,"TX OFF");return;}if(!ready||millis()<5000)return;int a=253;while(a>=128&&occupied[a])a--;if(a<128)return;ownAddress=a;uint64_t name=(ESP.getEfuseMac()&0x1fffffULL)|(2046ULL<<21)|(130ULL<<40)|(25ULL<<49)|(4ULL<<60)|(1ULL<<63);for(int j=0;j<8;j++)ownName[j]=name>>(8*j);if(!setBusMode(true))return;if(sendFrame(0x18eeff00|ownAddress,ownName,8)){active=true;claimAt=millis();lv_label_set_text(activeText,"TX ON");}else setBusMode(false);}
static lv_obj_t* requestText=nullptr;static void requestInfo(lv_event_t*){if(!active||millis()-claimAt<250||filter==ownAddress){lv_label_set_text(requestText,"Enable TX");return;}static uint32_t prev=0;if(prev&&millis()-prev<10000){lv_label_set_text(requestText,"Wait 10s");return;}prev=millis();unsigned queued=0;for(uint32_t p:{60928u,126996u,126464u,127250u,127258u,127251u,127245u,127237u,130306u,130577u,65359u,65306u}){uint8_t b[3]={uint8_t(p),uint8_t(p>>8),uint8_t(p>>16)};if(sendFrame(0x18ea0000|(uint32_t(filter<0?255:filter)<<8)|ownAddress,b,3))queued++;}char msg[32];snprintf(msg,sizeof msg,"%u queued",queued);lv_label_set_text(requestText,msg);}
static void inspectOpen(lv_event_t*){inspecting=true;lv_scr_load(inspect);last=0;}
static void inspectBack(lv_event_t*){if(active){active=false;setBusMode(false);lv_label_set_text(activeText,"TX OFF");}inspecting=false;lv_scr_load(list);}
static void nextSource(lv_event_t*){for(int k=filter+1;k<254;k++){for(auto& r:rawStreams)if(int(r.id&255)==k){filter=k;last=0;return;}}filter=-1;last=0;}
static void back(lv_event_t*){selected=-1;lv_scr_load(list);}
static void click(lv_event_t* e){selected=int(intptr_t(lv_event_get_user_data(e)));lv_scr_load(detail);last=0;}
static lv_obj_t* label(lv_obj_t* parent,const char* s){auto l=lv_label_create(parent);lv_label_set_text(l,s);return l;}
static lv_obj_t* devices=nullptr;
static void chooseDevice(lv_event_t* e){filter=int(intptr_t(lv_event_get_user_data(e)))-1;lv_scr_load(inspect);last=0;}
static void showDevices(lv_event_t*){if(devices)lv_obj_del(devices);devices=lv_obj_create(NULL);lv_obj_set_style_bg_color(devices,lv_color_black(),0);auto pane=lv_obj_create(devices);lv_obj_set_size(pane,480,480);lv_obj_set_flex_flow(pane,LV_FLEX_FLOW_COLUMN);lv_obj_set_style_bg_color(pane,lv_color_black(),0);for(int a=-1;a<254;a++){if(a>=0&&!occupied[a])continue;unsigned maker=0;bool ray=false;String model;for(auto& f:frames)if(f.src==a){if(f.p==60928&&f.n==8)maker=(f.b[2]>>5)|(f.b[3]<<3);if(f.p==65306&&f.n>=2&&((f.b[0]|(f.b[1]<<8))&2047)==1851)ray=true;if(f.p==126996&&f.n>=36){char m[33]={};memcpy(m,f.b+4,32);model=String(m);}}char t[100];if(a<0)snprintf(t,sizeof t,"ALL DEVICES");else snprintf(t,sizeof t,"SRC %d | %s %s",a,(maker==1851||ray)?"Raymarine":maker?"NAME received":"Unknown",model.c_str());auto b=lv_btn_create(pane);lv_obj_set_size(b,440,65);lv_obj_center(label(b,t));lv_obj_add_event_cb(b,chooseDevice,LV_EVENT_CLICKED,(void*)intptr_t(a+1));}lv_scr_load(devices);}
static void addrow(const char* name,int index){auto b=lv_btn_create(body);lv_obj_set_size(b,450,72);lv_obj_set_style_bg_color(b,lv_color_hex(0x202020),0);lv_obj_set_style_text_color(b,lv_color_hex(0xffffff),0);lv_obj_add_event_cb(b,click,LV_EVENT_CLICKED,(void*)intptr_t(index));auto n=label(b,name);lv_obj_set_width(n,255);lv_label_set_long_mode(n,LV_LABEL_LONG_WRAP);lv_obj_align(n,LV_ALIGN_LEFT_MID,0,0);auto v=label(b,"NO DATA");lv_obj_align(v,LV_ALIGN_RIGHT_MID,0,0);lv_obj_set_style_text_font(n,DIAG_FONT,0);lv_obj_set_style_text_font(v,DIAG_FONT,0);labels.push_back(v);}
static lv_obj_t* wifiText=nullptr;
static void wifiToggle(lv_event_t*) {
  if(WiFi.getMode()!=WIFI_OFF) {
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
  }
  lv_label_set_text(wifiText,WiFi.getMode()==WIFI_OFF?"Wi-Fi OFF":"Wi-Fi ON");
}
void diagnostic_begin(){WiFi.persistent(false);WiFi.softAPdisconnect(true);WiFi.disconnect(true);WiFi.mode(WIFI_OFF);frames.reserve(512); list=lv_obj_create(NULL);detail=lv_obj_create(NULL);lv_obj_set_style_bg_color(list,lv_color_black(),0);lv_obj_set_style_text_color(list,lv_color_white(),0);lv_obj_set_style_bg_color(detail,lv_color_black(),0);lv_obj_set_style_text_color(detail,lv_color_white(),0);status=label(list,"NMEA 2000 - starting");lv_obj_align(status,LV_ALIGN_TOP_MID,0,8);auto wifiButton=lv_btn_create(list);lv_obj_set_size(wifiButton,130,36);lv_obj_align(wifiButton,LV_ALIGN_TOP_RIGHT,-8,32);wifiText=label(wifiButton,"Wi-Fi OFF");lv_obj_center(wifiText);lv_obj_add_event_cb(wifiButton,wifiToggle,LV_EVENT_CLICKED,nullptr);auto lb=lv_btn_create(list);lv_obj_set_size(lb,135,36);lv_obj_align(lb,LV_ALIGN_TOP_MID,10,32);logText=label(lb,"RECORD");lv_obj_center(logText);lv_obj_add_event_cb(lb,logToggle,LV_EVENT_CLICKED,nullptr);auto ib=lv_btn_create(list);lv_obj_set_size(ib,145,36);lv_obj_align(ib,LV_ALIGN_TOP_LEFT,8,32);lv_obj_center(label(ib,"PGN INSPECTOR"));lv_obj_add_event_cb(ib,inspectOpen,LV_EVENT_CLICKED,nullptr);inspect=lv_obj_create(NULL);lv_obj_set_style_bg_color(inspect,lv_color_black(),0);lv_obj_set_style_text_color(inspect,lv_color_white(),0);auto bk=lv_btn_create(inspect);lv_obj_set_size(bk,100,40);lv_obj_align(bk,LV_ALIGN_TOP_LEFT,5,5);lv_obj_center(label(bk,"BACK"));lv_obj_add_event_cb(bk,inspectBack,LV_EVENT_CLICKED,nullptr);auto nx=lv_btn_create(inspect);lv_obj_set_size(nx,145,40);lv_obj_align(nx,LV_ALIGN_TOP_RIGHT,-5,5);lv_obj_center(label(nx,"DEVICES"));lv_obj_add_event_cb(nx,showDevices,LV_EVENT_CLICKED,nullptr);auto tx=lv_btn_create(inspect);lv_obj_set_size(tx,100,40);lv_obj_align(tx,LV_ALIGN_TOP_LEFT,110,5);activeText=label(tx,"TX OFF");lv_obj_center(activeText);lv_obj_add_event_cb(tx,activeToggle,LV_EVENT_CLICKED,nullptr);auto rq=lv_btn_create(inspect);lv_obj_set_size(rq,100,40);lv_obj_align(rq,LV_ALIGN_TOP_LEFT,215,5);requestText=label(rq,"REQUEST");lv_obj_center(requestText);lv_obj_add_event_cb(rq,requestInfo,LV_EVENT_CLICKED,nullptr);auto ip=lv_obj_create(inspect);lv_obj_set_size(ip,480,425);lv_obj_align(ip,LV_ALIGN_BOTTOM_MID,0,0);lv_obj_set_style_bg_color(ip,lv_color_black(),0);lv_obj_set_style_text_color(ip,lv_color_white(),0);inspectText=label(ip,"Waiting for frames");lv_obj_set_width(inspectText,440);lv_label_set_long_mode(inspectText,LV_LABEL_LONG_WRAP);lv_label_set_recolor(inspectText,true);rawStreams.reserve(512);body=lv_obj_create(list);lv_obj_set_style_bg_color(body,lv_color_black(),0);lv_obj_set_style_border_width(body,0,0);lv_obj_set_style_pad_all(body,8,0);lv_obj_set_size(body,480,400);lv_obj_align(body,LV_ALIGN_BOTTOM_MID,0,0);lv_obj_set_flex_flow(body,LV_FLEX_FLOW_COLUMN);for(unsigned i=0;i<sizeof(defs)/sizeof(*defs);i++)addrow(defs[i].name,i);auto b=lv_btn_create(detail);lv_obj_set_size(b,100,40);lv_obj_align(b,LV_ALIGN_TOP_LEFT,5,5);lv_obj_center(label(b,"BACK"));lv_obj_add_event_cb(b,back,LV_EVENT_CLICKED,NULL);lv_scr_load(list);twai_general_config_t g=TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)CAN_TX_PIN,(gpio_num_t)CAN_RX_PIN,TWAI_MODE_LISTEN_ONLY);g.tx_queue_len=0;g.rx_queue_len=512;twai_timing_config_t t=TWAI_TIMING_CONFIG_250KBITS();twai_filter_config_t a=TWAI_FILTER_CONFIG_ACCEPT_ALL();ready=twai_driver_install(&g,&t,&a)==ESP_OK&&twai_start()==ESP_OK;}
void diagnostic_poll(){serialLogs();if(logFile&&millis()-logFlush>2000){fflush(logFile);logFlush=millis();}if(logError)lv_label_set_text(logText,"SD ERROR");twai_message_t m;for(int k=0;ready&&k<128&&twai_receive(&m,0)==ESP_OK;k++){if(!m.extd||m.rtr||m.data_length_code>8)continue;Frame f={};f.id=m.identifier;f.p=pgn(f.id);f.src=f.id&255;f.dst=((f.id>>16)&255)<240?(f.id>>8)&255:255;f.n=m.data_length_code;f.at=millis();memcpy(f.b,m.data,f.n);if(f.src<254)occupied[f.src]=true;if(active&&f.src==ownAddress){active=false;setBusMode(false);lv_label_set_text(activeText,"TX OFF");}logFrame("RX",f.id,f.b,f.n);capture(f);if(!assemble(f))continue;f.ref=f.p==130306&&f.n>5?f.b[5]&7:f.p==127250&&f.n>7?f.b[7]&3:f.p==129026&&f.n>1?f.b[1]&3:255;f.instance=(f.p==127505||f.p==127488||f.p==127508||f.p==127489||f.p==127493)&&f.n?(f.p==127505?f.b[0]&15:f.b[0]):255;auto it=std::find_if(frames.begin(),frames.end(),[&](const Frame& x){return x.p==f.p&&x.src==f.src&&x.dst==f.dst&&x.ref==f.ref&&x.instance==f.instance;});if(it!=frames.end()){f.count=it->count+1;*it=f;}else if(frames.size()<512){f.count=1;frames.push_back(f);}else dropped++;}
if(millis()-last<500)return;last=millis();char s[128];twai_status_info_t st={};if(ready)twai_get_status_info(&st);snprintf(s,sizeof s,"%s | %u streams | lost %lu",ready?(active?"DIAG TX":"LISTEN ONLY"):"CAN FAILED",unsigned(frames.size()),(unsigned long)(dropped+st.rx_missed_count+st.rx_overrun_count));lv_label_set_text(status,s);const int N=sizeof(defs)/sizeof(*defs);for(auto& f:frames){bool known=false;for(auto& d:defs)if(d.p==f.p)known=true;if(!known&&std::find(unknown.begin(),unknown.end(),f.p)==unknown.end()&&unknown.size()<100){unknown.push_back(f.p);snprintf(s,sizeof s,"PGN %lu (raw)",(unsigned long)f.p);addrow(s,N+unknown.size()-1);}}
for(unsigned i=0;i<labels.size();i++){bool ok=false;bool seen=false;strcpy(s,"NO DATA");if(i<6){double v;if(calculated(i,v)){snprintf(s,sizeof s,"%.1f %s",v,defs[i].display);ok=true;}else strcpy(s,"NEED INPUT");}else for(auto& f:frames){if(i<N?match(defs[i],f):f.p==unknown[i-N]){seen=true;if(!fresh(f))continue;int64_t r;if(i>=N||!defs[i].len){strcpy(s,"RAW RX");ok=true;break;}if(i==6||i==7){double h;if(experimentalHeading(f,i==7,h)){snprintf(s,sizeof s,"%.1f %s",h,defs[i].display);ok=true;break;}continue;}if(value(defs[i],f,r)){auto& d=defs[i];snprintf(s,sizeof s,"%.3g %s",(r*d.scale+d.offset)*d.factor,d.display);ok=true;break;}}}if(!ok&&seen)strcpy(s,"LAST RX");lv_label_set_text(labels[i],s);lv_obj_set_style_text_color(labels[i],lv_color_hex(ok?(i==5||i==6||i==7?0xffcc44:0x44ee77):seen?0xffcc44:0xff5555),0);}
if(inspecting){String o="RAW CAN FRAMES | ";if(filter<0)o+="ALL SOURCES";else o+=String(filter);o+="\nGreen = changed since previous frame\n";snprintf(s,sizeof s,"Streams %u | overflow %lu\n",unsigned(rawStreams.size()),(unsigned long)rawDropped);o+=s;for(auto& r:rawStreams){if(filter>=0&&int(r.id&255)!=filter)continue;double hz=r.at==r.first?0:1000.0*(r.count-1)/(r.at-r.first);snprintf(s,sizeof s,"\nPGN %lu SRC %u | %.1f Hz avg\nID %08lX | count %lu | age %lu ms\nHEX ",(unsigned long)r.p,unsigned(r.id&255),hz,(unsigned long)r.id,(unsigned long)r.count,(unsigned long)(millis()-r.at));o+=s;for(int j=0;j<r.n;j++){snprintf(s,sizeof s,"%02X ",r.b[j]);if(r.changed&(1<<j))o+="#44ee77 ";o+=s;if(r.changed&(1<<j))o+="#";}o+="\nDEC ";for(int j=0;j<r.n;j++){o+=String(r.b[j]);o+=" ";}o+="\nMIN/MAX ";for(int j=0;j<r.n;j++){snprintf(s,sizeof s,"%02X/%02X ",r.lo[j],r.hi[j]);o+=s;}o+="\n";if(r.p==60928&&r.n==8){snprintf(s,sizeof s,"NAME manufacturer code %u\n",unsigned((r.b[2]>>5)|(r.b[3]<<3)));o+=s;}if(o.length()>14000){o+="\nDisplay limit: select a source";break;}}lv_label_set_text(inspectText,o.c_str());return;}if(selected<0)return;static lv_obj_t* pane=nullptr;if(!pane){pane=lv_obj_create(detail);lv_obj_set_style_bg_color(pane,lv_color_black(),0);lv_obj_set_style_text_color(pane,lv_color_white(),0);lv_obj_set_style_border_width(pane,0,0);lv_obj_set_size(pane,480,430);lv_obj_align(pane,LV_ALIGN_BOTTOM_MID,0,0);lv_obj_set_flex_flow(pane,LV_FLEX_FLOW_COLUMN);}static int prev=-2;static lv_obj_t* txt=nullptr;if(prev!=selected||!txt){lv_obj_clean(pane);txt=label(pane,"");lv_obj_set_width(txt,430);lv_obj_set_style_text_font(txt,DIAG_FONT,0);lv_label_set_long_mode(txt,LV_LABEL_LONG_WRAP);prev=selected;}String out=selected<N?defs[selected].name:"Unknown PGN";out+="\n";if(selected<6){double v;if(calculated(selected,v)){snprintf(s,sizeof s,"Calculated: %.2f %s\n",v,defs[selected].display);out+=s;}else out+="Required fresh inputs missing or invalid.\n";out+="Apparent wind is received directly. True wind uses apparent wind and speed through water, assuming negligible leeway. True wind direction adds true compass heading, using experimental Raymarine heading only if standard heading is unavailable. Experimental direction is not verified.\n";lv_label_set_text(txt,out.c_str());return;}for(auto& f:frames){if(!(selected<N?match(defs[selected],f):f.p==unknown[selected-N]))continue;snprintf(s,sizeof s,"\nPGN %lu  ID %08lX\nSource %u  Destination %u\nPriority %u  Payload bytes %u\nAge %lu ms  Count %lu\nHEX: ",(unsigned long)f.p,(unsigned long)f.id,f.src,f.dst,unsigned(f.id>>26)&7,f.n,(unsigned long)(millis()-f.at),(unsigned long)f.count);out+=s;if(f.p>=130816&&f.p<=131071&&f.n>=2){unsigned manufacturer=(f.b[0]|(f.b[1]<<8))&2047;snprintf(s,sizeof s,"Manufacturer code: %u\n",manufacturer);out+=s;}for(int j=0;j<f.n;j++){snprintf(s,sizeof s,"%02X ",f.b[j]);out+=s;}out+="\nBIN: ";for(int j=0;j<f.n;j++){for(int b=7;b>=0;b--)out+=((f.b[j]>>b)&1)?'1':'0';out+=' ';}out+='\n';if(f.p==65306){double h;out+="EXPERIMENTAL: unverified encoding, not used for navigation or wind calculations.\n";snprintf(s,sizeof s,"Raw integer %u\n",unsigned(f.b[2]|(f.b[3]<<8)));out+=s;if(experimentalHeading(f,false,h)){snprintf(s,sizeof s,"Candidate magnetic %.2f deg\n",h);out+=s;}if(experimentalHeading(f,true,h)){snprintf(s,sizeof s,"Candidate true %.2f deg\n",h);out+=s;}}for(auto& d:defs){int64_t r;if(d.p!=65306&&match(d,f)&&value(d,f,r)){snprintf(s,sizeof s,"%s\nRaw %lld | %.7g %s\n%.7g %s | bit %d len %d\n",d.name,(long long)r,r*d.scale+d.offset,d.unit,(r*d.scale+d.offset)*d.factor,d.display,d.bit,d.len);out+=s;}}if(out.length()>12000){out+="\nDisplay limit reached";break;}}if(out.indexOf("Source")<0)out+="No frames received";lv_label_set_text(txt,out.c_str());}
