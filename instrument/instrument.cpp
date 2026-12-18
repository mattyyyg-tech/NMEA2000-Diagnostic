// Six-page personal marine display. Bailey anchor/AIS modules are retained.
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <cmath>
#include "SD_Card.h"
#include <esp_system.h>
#include <esp_heap_caps.h>
#include "ui.h"
#include "ui_Settings.h"
#include "screen_config_c_api.h"
#include "nmea2000_config.h"
#include "SensorTx.h"
#include "WeatherRx.h"
extern void marine_weather_tx_stats(uint32_t& sent,uint32_t& failed);
#include "anchor_display.h"
#include "ais_display.h"
#include "MarineAisInfo.h"
#include "AisCpa.h"
#include <time.h>
#include "Display_ST7701.h"
#include "signalk_config.h"
#include <Wire.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <freertos/queue.h>
#include <ArduinoJson.h>
#include <Adafruit_BME280.h>
#include "CompassSwing.h"
#include "WindFields.h"
#include "WaypointRose.h"
#include "AttitudeRx.h"
#include "SolarTimes.h"
#include "LunarPhase.h"
#include "FactoryDefaults.h"
#include "StationaryWind.h"
#include "DepthHold.h"
#include "DisplayBuffer.h"
#include "apples_polar.h"
#include "android_palette.h"

extern void marine_attitude_tx_stats(uint32_t& ok,uint32_t& fail);
extern void marine_wifi_decode(uint32_t p,uint8_t src,uint8_t dst,uint8_t pri,const uint8_t* b,int len);
namespace {
constexpr float RAD=0.017453292519943295f, KNOTS=1.94384449f;
constexpr int C=240, W=480;
struct Sample { float a=NAN,b=NAN,c=NAN; uint32_t at=0; bool valid=false; float goodA=NAN,goodB=NAN,goodC=NAN; uint32_t goodAt=0; bool good=false; };
struct Nav { Sample wind,windTrueBoat,windTrueWater,gps,heading,variation,position,depth,lastGoodDepth,waterSpeed,attitude,waypoint,airTemp,airHumidity,baroPressure,dewPoint;uint32_t windPackets=0,apparentPackets=0,windLastAt=0;uint8_t windReference=255;float waypointLat=NAN,waypointLon=NAN;uint32_t waypointPackets=0,waypointId=0xffffffffu; WaypointDisplayCache wpCache; DisplayBuffer::DepthSource depthSource; Solar::Gps solarGps; };
Nav live,rawDisplayNav;
uint32_t lastEngineRun=0;bool engineRunSeen=false;
portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
constexpr int PAGE_COUNT=11;
lv_obj_t* pages[PAGE_COUNT]={};
struct Dial {lv_obj_t* needle=nullptr;lv_obj_t* speed=nullptr;lv_obj_t* note=nullptr;};
Dial dial[2]; lv_obj_t* aisMode=nullptr;
lv_obj_t *controls=nullptr,*wifiSwitch=nullptr,*wifiStatus=nullptr,*brightnessLabel=nullptr;
uint8_t brightness=100; bool brightnessDirty=false; uint32_t brightnessChanged=0;
lv_color_t* face=nullptr; static lv_color_t pointerPixels[28*58];
// Factory installation: +Y up, +X starboard, -Z bow. Saved orientation wins.
int mountYaw=DisplayBuffer::DefaultMount;
int paletteMode=0,noGo=35,dampingTenths=4;bool distanceMode=false;
uint32_t uiFrameUs=0,uiMaxUs=0;StationaryWind stationaryWind;bool trueWindEstimated=false;
// ORC reference: speed through water. GPS fallback is explicitly approximate.
double polarTarget=NAN,polarPct=NAN,polarActual=NAN,polarWind=NAN,polarAngle=NAN;
bool polarWaterBasis=false,polarAutoNoGo=true;
const char* polarReason="NO LIVE DATA";
double guidanceWind=NAN,guidanceAngle=NAN;
float polarLimit(bool apparent){return polarAutoNoGo?(apparent?ApplesPolar::apparentBeat(guidanceWind):ApplesPolar::beat(guidanceWind)):noGo;}
void polarPerformanceText(char* b,size_t size){
 if(!isfinite(polarPct)){snprintf(b,size,"--%%");return;}
 if(polarWaterBasis)snprintf(b,size,"%.0f%%",polarPct);
 else snprintf(b,size,"~%.0f%%",polarPct);
}
uint32_t tint(uint32_t c){unsigned r=c>>16&255,g=c>>8&255,b=c&255;if(!paletteMode)return c;if(paletteMode==1)return ((r*65/100)<<16)|((g*65/100)<<8)|(b*65/100);unsigned v=(r*30+g*59+b*11)/100;return ((v*85/100)<<16)|((v*53/100)<<8)|(v*15/100);}
struct Styled {lv_obj_t* o;uint32_t c;bool bg;};Styled* styled=nullptr;size_t styledCount=0;
// Non-DMA, long-lived buffers only. Never consume scarce internal heap for a large optional buffer.
template<class T> T* psArray(size_t count){return static_cast<T*>(heap_caps_calloc(count,sizeof(T),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));}
void themed(lv_obj_t* o,uint32_t c,bool bg=false){if(styled&&styledCount<1200)styled[styledCount++]={o,c,bg};if(bg)lv_obj_set_style_bg_color(o,lv_color_hex(tint(c)),0);else lv_obj_set_style_text_color(o,lv_color_hex(tint(c)),0);}
void recolor(){for(size_t i=0;i<styledCount;i++){auto e=styled[i];if(e.bg)lv_obj_set_style_bg_color(e.o,lv_color_hex(tint(e.c)),0);else lv_obj_set_style_text_color(e.o,lv_color_hex(tint(e.c)),0);}}
float smooth(float prev,float v,float dt,bool angle){if(!isfinite(v))return NAN;if(!isfinite(prev)||!dampingTenths)return v;float d=angle?remainderf(v-prev,360):v-prev;return prev+d*dt/(dt+dampingTenths*.1f);}

uint16_t u16(const uint8_t* d){return uint16_t(d[0])|(uint16_t(d[1])<<8);}
uint32_t u32(const uint8_t* d){return uint32_t(d[0])|(uint32_t(d[1])<<8)|(uint32_t(d[2])<<16)|(uint32_t(d[3])<<24);}
bool angleOK(uint16_t v){return v<=62832;}
float wrap(float a){a=fmodf(a,360.0f);return a<0?a+360:a;}
bool fresh(const Sample& s,uint32_t now){return s.valid&&uint32_t(now-s.at)<5000;}
void store(Sample& s,float a,float b,float c,bool valid){s.a=a;s.b=b;s.c=c;s.valid=valid;s.at=millis();if(valid){s.good=true;s.goodA=a;s.goodB=b;s.goodC=c;s.goodAt=s.at;}}
DisplayBuffer::RecoveryNotice depthNotice,headingNotice;
bool displayHeld=false,waypointHeld=false,headingHeld=false,selectedHeadingHeld=false,variationHeld=false,depthHeld=false,windHeld=false,speedHeld=false,waterSpeedHeld=false,weatherHeld=false,heelHeld=false,polarHeld=false;
Sample bufferedSample(const Sample& src,uint32_t now,uint32_t limit,bool& held){
 Sample r=src;
 if(!fresh(src,now)&&src.good&&DisplayBuffer::recent(now,src.goodAt,limit)){
  r.a=src.goodA;r.b=src.goodB;r.c=src.goodC;r.at=now;r.valid=true;held=true;
 }
 return r;
}
Nav displayNav(const Nav& raw,uint32_t now){
 Nav v=raw;displayHeld=waypointHeld=headingHeld=selectedHeadingHeld=variationHeld=depthHeld=windHeld=speedHeld=waterSpeedHeld=weatherHeld=heelHeld=polarHeld=false;
 auto b=[&](Sample& out,const Sample& in,uint32_t limit,bool& flag){out=bufferedSample(in,now,limit,flag);};
 b(v.wind,raw.wind,DisplayBuffer::FastHold,windHeld);if((!isfinite(v.wind.a)||!isfinite(v.wind.b))&&raw.wind.good&&isfinite(raw.wind.goodA)&&isfinite(raw.wind.goodB)&&DisplayBuffer::recent(now,raw.wind.goodAt,DisplayBuffer::FastHold)){v.wind.a=raw.wind.goodA;v.wind.b=raw.wind.goodB;v.wind.valid=true;v.wind.at=now;windHeld=true;}
 b(v.windTrueBoat,raw.windTrueBoat,DisplayBuffer::FastHold,windHeld);
 b(v.windTrueWater,raw.windTrueWater,DisplayBuffer::FastHold,windHeld);
 b(v.heading,raw.heading,DisplayBuffer::FastHold,headingHeld);
 b(v.variation,raw.variation,DisplayBuffer::FastHold,variationHeld);
 b(v.gps,raw.gps,DisplayBuffer::FastHold,speedHeld);
 b(v.waterSpeed,raw.waterSpeed,DisplayBuffer::FastHold,waterSpeedHeld);
 b(v.depth,raw.depth,DisplayBuffer::DepthHold,depthHeld);
 // Waypoint bearing and coordinates have separate clocks: an incomplete packet
 // must not overwrite a valid bearing. Only display uses this cache.
 if(raw.wpCache.active(now)){
  bool positionHeld=false;v.position=bufferedSample(raw.position,now,DisplayBuffer::FastHold,positionHeld);
  auto wp=raw.wpCache.view(now,fresh(v.position,now)?v.position.a:NAN,fresh(v.position,now)?v.position.b:NAN,positionHeld);
  v.waypoint=Sample{};v.waypoint.a=wp.bearing;v.waypoint.b=wp.ref;v.waypoint.at=now;v.waypoint.valid=wp.active;
  v.waypointLat=raw.wpCache.hasPosition(now,WaypointDisplayCache::holdMs)?raw.wpCache.lat:NAN;
  v.waypointLon=raw.wpCache.hasPosition(now,WaypointDisplayCache::holdMs)?raw.wpCache.lon:NAN;
  waypointHeld=wp.held||(!raw.wpCache.hasPosition(now,WaypointDisplayCache::freshMs)&&!raw.wpCache.hasBearing(now,WaypointDisplayCache::freshMs));
 }else{v.waypoint=Sample{};v.waypointLat=v.waypointLon=NAN;}
 v.waypointId=raw.wpCache.generation;
 b(v.airTemp,raw.airTemp,DisplayBuffer::WeatherHold,weatherHeld);
 b(v.airHumidity,raw.airHumidity,DisplayBuffer::WeatherHold,weatherHeld);
 b(v.baroPressure,raw.baroPressure,DisplayBuffer::WeatherHold,weatherHeld);
 b(v.dewPoint,raw.dewPoint,DisplayBuffer::WeatherHold,weatherHeld);
 displayHeld|=waypointHeld||headingHeld||variationHeld||depthHeld||windHeld||speedHeld||weatherHeld;
 return v;
}
float mix(float a,float b,float f){return a+(b-a)*f;}
uint8_t ch(float v){return uint8_t(fmaxf(0,fminf(255,v)));}
lv_obj_t* text(lv_obj_t* p,const char* t,const lv_font_t* f,int x,int y,uint32_t col=0xffffff){
 auto l=lv_label_create(p);lv_label_set_text(l,t);lv_obj_set_style_text_font(l,f,0);lv_obj_set_style_text_color(l,lv_color_hex(col),0);for(auto page:pages)if(p==page){themed(l,col);break;}lv_obj_update_layout(l);lv_obj_align(l,LV_ALIGN_TOP_LEFT,x-lv_obj_get_width(l)/2,y-lv_obj_get_height(l)/2);lv_obj_add_flag(l,LV_OBJ_FLAG_GESTURE_BUBBLE);return l;
}
lv_point_t windTick[2][72][2],windHead[2][4];lv_obj_t* windTicks[2][72]={},*windLabels[2][12]={},*windDots[2][7][16]={},*windAngles[2]={},*windArrows[2]={};
#include "WindArrow.h"
lv_point_t polarPt(float a,float r,int cy=240){return {(lv_coord_t)(240+r*sinf(a*RAD)),(lv_coord_t)(cy-r*cosf(a*RAD))};}
void lineStyle(lv_obj_t* o,uint32_t c,int w){lv_obj_set_style_line_color(o,lv_color_hex(tint(c)),0);lv_obj_set_style_line_width(o,w,0);}
lv_obj_t* lineObj(lv_obj_t* p,lv_point_t* pts,int n,uint32_t c,int w){auto o=lv_line_create(p);lv_obj_set_pos(o,0,0);lv_line_set_points(o,pts,n);lineStyle(o,c,w);lv_obj_clear_flag(o,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(o,LV_OBJ_FLAG_GESTURE_BUBBLE);return o;}
void makeFace(){}
void buildDial(int i){
 auto p=pages[i];auto ring=lv_obj_create(p);lv_obj_remove_style_all(ring);lv_obj_set_size(ring,446,446);lv_obj_set_pos(ring,17,17);lv_obj_set_style_radius(ring,LV_RADIUS_CIRCLE,0);lv_obj_set_style_border_width(ring,2,0);lv_obj_set_style_border_color(ring,lv_color_hex(AndroidPalette::rim),0);lv_obj_clear_flag(ring,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
 for(int r=0;r<7;r++)for(int j=0;j<16;j++){auto d=lv_obj_create(p);windDots[i][r][j]=d;lv_obj_remove_style_all(d);lv_obj_set_size(d,4,4);lv_obj_set_style_radius(d,LV_RADIUS_CIRCLE,0);lv_obj_set_style_bg_opa(d,LV_OPA_COVER,0);themed(d,0xff4a52,true);lv_obj_clear_flag(d,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);}
 for(int j=0;j<72;j++){windTick[i][j][0]=polarPt(j*5,j%6==0?200:j%2==0?207:213);windTick[i][j][1]=polarPt(j*5,221);windTicks[i][j]=lineObj(p,windTick[i][j],2,0xffffff,j%6==0?3:1);}
 for(int j=0;j<12;j++){int a=j*30;auto q=polarPt(a,180);char b[12];snprintf(b,sizeof b,"%d",a>180?360-a:a);windLabels[i][j]=text(p,b,&inter_24,q.x,q.y,a>180?0xff4a52:a>0&&a<180?0x55e47d:0xffffff);}
 auto titleLeft=text(p,i==0?"APPARENT":"TRUE",&inter_24,70,18);lv_obj_align(titleLeft,LV_ALIGN_TOP_LEFT,7,3);auto titleRight=text(p,"WIND",&inter_24,410,18);lv_obj_align(titleRight,LV_ALIGN_TOP_RIGHT,-7,3);dial[i].speed=text(p,"--",&inter_96,240,244);text(p,"kn",&inter_24,240,307);windAngles[i]=text(p,"--",&inter_24,240,335);dial[i].note=text(p,"NO DATA",&inter_16,240,368,0xffbb45);windArrows[i]=makeWindArrow(p,i);
}
void center(lv_obj_t* l,int y){lv_obj_update_layout(l);lv_obj_align(l,LV_ALIGN_TOP_LEFT,C-lv_obj_get_width(l)/2,y-lv_obj_get_height(l)/2);}
void show(int i,float speed,float angle,const char* reason){
 auto& d=dial[i];char b[32];if(isfinite(speed))snprintf(b,sizeof b,"%.1f",speed*KNOTS);else strcpy(b,"--");lv_label_set_text(d.speed,b);center(d.speed,244);lv_label_set_text(d.note,reason);center(d.note,368);
 float limit=polarLimit(i==0);
 for(int r=0;r<7;r++)for(int j=0;j<16;j++){auto o=windDots[i][r][j];if(isfinite(angle)&&isfinite(limit)){auto q=polarPt(-limit+2.f*limit*j/15,125+r*8);lv_obj_set_pos(o,q.x-2,q.y-2);lv_obj_clear_flag(o,LV_OBJ_FLAG_HIDDEN);}else lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);}
 if(polarAutoNoGo&&!isfinite(limit)&&!reason[0]){lv_label_set_text(d.note,"VMG LIMIT UNAVAILABLE");center(d.note,368);}
 for(int j=0;j<72;j++)lineStyle(windTicks[i][j],0xffffff,j%6==0?3:1);
 for(int j=0;j<12;j++){if(distanceMode&&j%3)lv_obj_add_flag(windLabels[i][j],LV_OBJ_FLAG_HIDDEN);else lv_obj_clear_flag(windLabels[i][j],LV_OBJ_FLAG_HIDDEN);}
 if(isfinite(angle)){float a=remainderf(angle,360);snprintf(b,sizeof b,"%.0f° %s",fabsf(a),a<0?"PORT":a>0?"STBD":"");drawWindArrow(i,a);lv_obj_clear_flag(windArrows[i],LV_OBJ_FLAG_HIDDEN);}else{strcpy(b,"--");lv_obj_add_flag(windArrows[i],LV_OBJ_FLAG_HIDDEN);}lv_label_set_text(windAngles[i],b);center(windAngles[i],335);
}
void gatewaySettings(lv_event_t*);
void openAlign(lv_event_t*);
void openSensorSettings(lv_event_t*);
void openMaster(lv_event_t*);
void gatewayBoot();
void gatewayPoll();
void gatewayPublish(uint32_t now,const Nav& n,float mag,float aws,float awa,float tws,float twa,float sog);
bool gatewayClient();
void closeControls(lv_event_t*){lv_obj_add_flag(controls,LV_OBJ_FLAG_HIDDEN);}
void controlGesture(lv_event_t*){auto in=lv_indev_get_act();if(in&&lv_indev_get_gesture_dir(in)==LV_DIR_TOP){lv_indev_wait_release(in);closeControls(nullptr);}}
void brightnessChangedEvent(lv_event_t* e){
 brightness=uint8_t(lv_slider_get_value(lv_event_get_target(e)));
 Set_Backlight(brightness);char b[32];snprintf(b,sizeof b,"BRIGHTNESS %u%%",unsigned(brightness));lv_label_set_text(brightnessLabel,b);center(brightnessLabel,153);
 brightnessDirty=true;brightnessChanged=millis();
}
void saveDisplay(){Preferences p;if(p.begin("v013display",false)){p.putUChar("palette",paletteMode);p.putBool("distance",distanceMode);p.putUChar("damping",dampingTenths);p.putUChar("nogo",noGo);p.putBool("autoVMG",polarAutoNoGo);p.putUChar("mount34",mountYaw);p.end();}}
void selectPalette(lv_event_t* e){paletteMode=lv_dropdown_get_selected(lv_event_get_target(e));recolor();saveDisplay();}
void selectDistance(lv_event_t* e){distanceMode=lv_obj_has_state(lv_event_get_target(e),LV_STATE_CHECKED);saveDisplay();}
lv_obj_t *dampText=nullptr,*noGoText=nullptr;
void dampingChange(lv_event_t* e){dampingTenths=lv_slider_get_value(lv_event_get_target(e));char b[32];snprintf(b,sizeof b,"DAMPING %.1f s",dampingTenths*.1f);lv_label_set_text(dampText,b);saveDisplay();}
void noGoChange(lv_event_t* e){
 unsigned selected=lv_dropdown_get_selected(lv_event_get_target(e));
 polarAutoNoGo=selected==0;
 if(selected>=1&&selected<=36)noGo=24+selected;
 saveDisplay();
}

void buildControls(){
 controls=lv_obj_create(lv_layer_top());lv_obj_set_size(controls,480,480);lv_obj_set_pos(controls,0,0);lv_obj_clear_flag(controls,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
 lv_obj_set_style_radius(controls,0,0);lv_obj_set_style_border_width(controls,0,0);lv_obj_set_style_pad_all(controls,0,0);lv_obj_set_style_bg_color(controls,lv_color_black(),0);lv_obj_set_style_bg_opa(controls,LV_OPA_COVER,0);lv_obj_add_event_cb(controls,controlGesture,LV_EVENT_GESTURE,nullptr);
 text(controls,"DISPLAY SETTINGS · V0.38",&inter_24,240,24);
 text(controls,"PALETTE",&inter_16,80,70);auto mode=lv_dropdown_create(controls);lv_dropdown_set_options(mode,"DAY\nDUSK\nNIGHT AMBER");lv_dropdown_set_selected(mode,paletteMode);lv_obj_set_size(mode,230,42);lv_obj_set_pos(mode,224,48);lv_obj_add_event_cb(mode,selectPalette,LV_EVENT_VALUE_CHANGED,nullptr);
 text(controls,"LONG DISTANCE",&inter_16,110,117);auto dist=lv_switch_create(controls);lv_obj_set_size(dist,82,38);lv_obj_set_pos(dist,372,99);if(distanceMode)lv_obj_add_state(dist,LV_STATE_CHECKED);lv_obj_add_event_cb(dist,selectDistance,LV_EVENT_VALUE_CHANGED,nullptr);
 char b[40];snprintf(b,sizeof b,"BRIGHTNESS %u%%",unsigned(brightness));brightnessLabel=text(controls,b,&inter_16,240,153);
 auto slider=lv_slider_create(controls);lv_obj_set_size(slider,400,12);lv_obj_set_pos(slider,40,177);lv_slider_set_range(slider,5,100);lv_slider_set_value(slider,brightness,LV_ANIM_OFF);lv_obj_add_event_cb(slider,brightnessChangedEvent,LV_EVENT_VALUE_CHANGED,nullptr);
 snprintf(b,sizeof b,"DAMPING %.1f s",dampingTenths*.1f);dampText=text(controls,b,&inter_16,240,216);auto d=lv_slider_create(controls);lv_obj_set_size(d,400,12);lv_obj_set_pos(d,40,239);lv_slider_set_range(d,0,20);lv_slider_set_value(d,dampingTenths,LV_ANIM_OFF);lv_obj_add_event_cb(d,dampingChange,LV_EVENT_RELEASED,nullptr);
 noGoText=text(controls,"NO-GO ZONE",&inter_16,92,288);auto n=lv_dropdown_create(controls);lv_dropdown_set_options(n,"AUTO POLAR / VMG\nMANUAL 25°\nMANUAL 26°\nMANUAL 27°\nMANUAL 28°\nMANUAL 29°\nMANUAL 30°\nMANUAL 31°\nMANUAL 32°\nMANUAL 33°\nMANUAL 34°\nMANUAL 35°\nMANUAL 36°\nMANUAL 37°\nMANUAL 38°\nMANUAL 39°\nMANUAL 40°\nMANUAL 41°\nMANUAL 42°\nMANUAL 43°\nMANUAL 44°\nMANUAL 45°\nMANUAL 46°\nMANUAL 47°\nMANUAL 48°\nMANUAL 49°\nMANUAL 50°\nMANUAL 51°\nMANUAL 52°\nMANUAL 53°\nMANUAL 54°\nMANUAL 55°\nMANUAL 56°\nMANUAL 57°\nMANUAL 58°\nMANUAL 59°\nMANUAL 60°");lv_obj_set_size(n,230,42);lv_obj_set_pos(n,224,267);lv_dropdown_set_selected(n,polarAutoNoGo?0:unsigned(noGo-24));lv_obj_add_event_cb(n,noGoChange,LV_EVENT_VALUE_CHANGED,nullptr);
 auto back=lv_btn_create(controls);lv_obj_set_size(back,440,65);lv_obj_set_pos(back,20,393);lv_obj_add_event_cb(back,closeControls,LV_EVENT_CLICKED,nullptr);auto l=lv_label_create(back);lv_label_set_text(l,"BACK TO SETUP");lv_obj_set_style_text_font(l,&inter_24,0);lv_obj_center(l);
 lv_obj_add_flag(controls,LV_OBJ_FLAG_HIDDEN);
}
// Depth history is stored in raw transducer metres, so changing calibration
// consistently reprojects the entire visible history. No network offset is added.
constexpr int GW=410, GH=122, HIST=1204;
struct DepthPoint {uint32_t at;float raw;};
DepthPoint* history=nullptr;unsigned histNext=0,histCount=0;
uint32_t lastDepthSample=0,lastGraphDraw=0;
int offsetTenths=FactoryDefaults::keelOffsetTenths,draftOffset=FactoryDefaults::keelOffsetTenths,historyMinutes=3,draftMinutes=3;
bool offsetSet=true; // factory starting preset; an existing saved calibration takes precedence
lv_obj_t *fourValues[4]={},*fourUnits[4]={},*fourPct=nullptr;
lv_obj_t *depthPanel=nullptr,*sogValue=nullptr,*depthValue=nullptr,*depthInfo=nullptr,*speedBar=nullptr,*graph=nullptr,*graphInfo=nullptr,*axis[4]={},*offsetLabel=nullptr,*saveStatus=nullptr,*minuteButtons[4]={};
lv_color_t* graphPixels=nullptr;
float latestRaw=NAN;
const int minutesOptions[]={1,2,3,10};
void updateDepthSettings(){
 char b[48];snprintf(b,sizeof b,"%+.1f m",draftOffset/10.0);lv_label_set_text(offsetLabel,b);center(offsetLabel,133);
 for(int i=0;i<4;i++)lv_obj_set_style_bg_color(minuteButtons[i],lv_color_hex(draftMinutes==minutesOptions[i]?0x078da7:0x263c50),0);
}
void closeDepth(lv_event_t*){lv_obj_add_flag(depthPanel,LV_OBJ_FLAG_HIDDEN);}
void openDepth(lv_event_t*){
 draftOffset=offsetTenths;draftMinutes=historyMinutes;updateDepthSettings();lv_label_set_text(saveStatus,"");
 lv_obj_clear_flag(depthPanel,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(depthPanel);
}
void adjustOffset(lv_event_t* e){draftOffset+=int(intptr_t(lv_event_get_user_data(e)));if(draftOffset< -100)draftOffset=-100;if(draftOffset>100)draftOffset=100;updateDepthSettings();}
void chooseMinutes(lv_event_t* e){draftMinutes=int(intptr_t(lv_event_get_user_data(e)));updateDepthSettings();}
void saveDepth(lv_event_t*){
 Preferences p;
 if(!p.begin("keeldepth",false)){lv_label_set_text(saveStatus,"SAVE FAILED");return;}
 // Single atomic value stores both settings (signed offset + 100, minutes).
 uint32_t packed=0x4b440000u|(uint32_t(draftMinutes)<<8)|uint32_t(draftOffset+100);
 bool ok=p.putUInt("config",packed)==sizeof(uint32_t);p.end();
 if(!ok){lv_label_set_text(saveStatus,"SAVE FAILED");return;}
 offsetTenths=draftOffset;historyMinutes=draftMinutes;offsetSet=true;lastGraphDraw=0;closeDepth(nullptr);
}
lv_obj_t* depthButton(lv_obj_t* p,const char* t,int x,int y,int w,int h,lv_event_cb_t cb,void* data=nullptr){
 auto b=lv_btn_create(p);lv_obj_set_size(b,w,h);lv_obj_set_pos(b,x,y);
 lv_obj_set_style_bg_color(b,lv_color_hex(0x263c50),0);
 auto l=lv_label_create(b);lv_label_set_text(l,t);lv_obj_set_style_text_font(l,&inter_24,0);lv_obj_center(l);
 lv_obj_add_event_cb(b,cb,LV_EVENT_CLICKED,data);return b;
}
void buildDepthPanel(){
 depthPanel=lv_obj_create(lv_layer_top());lv_obj_set_size(depthPanel,480,480);lv_obj_set_pos(depthPanel,0,0);
 lv_obj_clear_flag(depthPanel,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
 lv_obj_set_style_bg_color(depthPanel,lv_color_hex(AndroidPalette::settings),0);lv_obj_set_style_bg_opa(depthPanel,LV_OPA_COVER,0);lv_obj_set_style_pad_all(depthPanel,0,0);lv_obj_set_style_border_width(depthPanel,0,0);lv_obj_set_style_radius(depthPanel,0,0);
 text(depthPanel,"DEPTH SETTINGS",&inter_24,240,33);
 text(depthPanel,"TRANSDUCER TO KEEL OFFSET",&inter_24,240,78);
 offsetLabel=text(depthPanel,"+0.0 m",&inter_24,240,133);
 depthButton(depthPanel,"-",22,102,90,65,adjustOffset,(void*)intptr_t(-1));
 depthButton(depthPanel,"+",368,102,90,65,adjustOffset,(void*)intptr_t(1));
 text(depthPanel,"Negative if keel is below sensor",&inter_16,240,188,0xa1b5c9);
 text(depthPanel,"Clearance = raw depth + offset",&inter_16,240,212,0xa1b5c9);
 text(depthPanel,"GRAPH HISTORY (MINUTES)",&inter_24,240,252);
 for(int i=0;i<4;i++){char b[8];snprintf(b,sizeof b,"%d",minutesOptions[i]);minuteButtons[i]=depthButton(depthPanel,b,14+i*116,278,104,62,chooseMinutes,(void*)intptr_t(minutesOptions[i]));}
 text(depthPanel,"Auto depth scale | red at 1 m or less",&inter_16,240,361,0xa1b5c9);
 saveStatus=text(depthPanel,"",&inter_16,240,385,0xff5555);
 depthButton(depthPanel,"CANCEL",16,406,210,60,closeDepth);
 depthButton(depthPanel,"SAVE",254,406,210,60,saveDepth);
 lv_obj_add_flag(depthPanel,LV_OBJ_FLAG_HIDDEN);
}
void buildSpeedDepth(){
 auto p=pages[4];lv_obj_set_style_bg_color(p,lv_color_hex(AndroidPalette::depthBackground),0);
 lv_obj_set_style_border_color(p,lv_color_hex(AndroidPalette::cyan),0);lv_obj_set_style_border_width(p,2,0);lv_obj_set_style_border_post(p,true,0);lv_obj_set_style_radius(p,8,0);
 text(p,"SPEED OVER GROUND",&inter_24,240,25);
 sogValue=text(p,"--",&inter_72,240,91);
 text(p,"GPS / kn",&inter_16,240,139,AndroidPalette::muted);
 speedBar=lv_bar_create(p);lv_obj_set_size(speedBar,400,14);lv_obj_set_pos(speedBar,40,169);lv_bar_set_range(speedBar,0,120);lv_bar_set_value(speedBar,0,LV_ANIM_OFF);lv_obj_set_style_bg_color(speedBar,lv_color_hex(0x153448),LV_PART_MAIN);lv_obj_set_style_bg_color(speedBar,lv_color_hex(AndroidPalette::speed),LV_PART_INDICATOR);lv_obj_clear_flag(speedBar,LV_OBJ_FLAG_CLICKABLE);
 for(int i=0;i<=6;i++){char b[8];snprintf(b,sizeof b,"%d",i*2);text(p,b,&inter_16,40+i*400/6,154,0xabc4d5);}
 auto div=lv_obj_create(p);lv_obj_set_pos(div,4,200);lv_obj_set_size(div,472,2);lv_obj_set_style_bg_color(div,lv_color_hex(AndroidPalette::cyan),0);lv_obj_set_style_border_width(div,0,0);lv_obj_clear_flag(div,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
 text(p,"DEPTH BELOW KEEL",&inter_24,240,223,AndroidPalette::depth);
 depthValue=text(p,"--",&inter_72,240,282);
 depthInfo=text(p,"SET KEEL OFFSET",&inter_16,240,327,0xa1b5c9);
 graphPixels=(lv_color_t*)heap_caps_malloc(GW*GH*sizeof(lv_color_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(graphPixels){graph=lv_canvas_create(p);lv_canvas_set_buffer(graph,graphPixels,GW,GH,LV_IMG_CF_TRUE_COLOR);lv_obj_set_pos(graph,60,339);lv_canvas_fill_bg(graph,lv_color_hex(0x071722),LV_OPA_COVER);lv_obj_clear_flag(graph,LV_OBJ_FLAG_CLICKABLE);}
 for(int i=0;i<4;i++){int y=339+i*(GH-1)/3;if(y<345)y=345;if(y>455)y=455;axis[i]=text(p,"--",&inter_16,29,y,0xabc4d5);}
 graphInfo=text(p,"3 min | Auto range",&inter_16,240,470,0xa1b5c9);
}
void captureDepth(uint32_t now,float raw){
 if(!history||(histCount&&uint32_t(now-lastDepthSample)<500))return;
 lastDepthSample=now;history[histNext]={now,raw};histNext=(histNext+1)%HIST;if(histCount<HIST)histCount++;
}
void renderDepth(uint32_t now,float sog,float raw,bool held,uint32_t age){
 char b[72];
 if(isfinite(sog))snprintf(b,sizeof b,"%.1f",sog*KNOTS);else strcpy(b,"--");lv_label_set_text(sogValue,b);center(sogValue,91);
 lv_bar_set_value(speedBar,isfinite(sog)?int(fminf(120,sog*KNOTS*10)):0,LV_ANIM_OFF);
 float offset=offsetTenths*.1f,clearance=isfinite(raw)&&offsetSet?raw+offset:NAN;
 if(isfinite(clearance))snprintf(b,sizeof b,"%.1f m",clearance);else strcpy(b,"--");
 lv_label_set_text(depthValue,b);center(depthValue,282);
 // A short dropout is visually indistinguishable from the last live reading.
 // After five seconds, alternate amber with the normal colour at 1 Hz.
 bool stale=held;bool intermittent=depthNotice.update(held,now);
 uint32_t normalColor=isfinite(clearance)&&clearance<=1?AndroidPalette::shallow:AndroidPalette::depth;
 bool amberPhase=intermittent&&!(isfinite(clearance)&&clearance<=1);
 lv_obj_set_style_text_color(depthValue,lv_color_hex(amberPhase?0xffbb45:normalColor),0);
 if(!offsetSet)snprintf(b,sizeof b,"SET KEEL OFFSET%s",stale?" | LAST DATA":"");
 else if(!isfinite(raw))snprintf(b,sizeof b,"WAITING FOR DEPTH");
 else if(stale)snprintf(b,sizeof b,"LAST DEPTH | %lu s ago | %+.1f m",(unsigned long)(age/1000),offset);
 else if(intermittent)snprintf(b,sizeof b,"DEPTH RECOVERING | %+.1f m",offset);
 else snprintf(b,sizeof b,"Raw %.1f m | Offset %+.1f m",raw,offset);
 lv_obj_set_style_text_color(depthInfo,lv_color_hex(intermittent?0xffbb45:0xa1b5c9),0);
 lv_label_set_text(depthInfo,b);center(depthInfo,327);
 if(uint32_t(now-lastGraphDraw)<500&&lastGraphDraw)return;lastGraphDraw=now;
 uint32_t span=uint32_t(historyMinutes)*60000u;
 float bins[GW];bool gap[GW]={};for(int x=0;x<GW;x++)bins[x]=NAN;
 float deepest=isfinite(clearance)&&(!held||age<5000)?fmaxf(0,clearance):0;
 if(offsetSet)for(unsigned k=0;k<histCount;k++){
  auto q=history[(histNext+HIST-1-k)%HIST];uint32_t age=now-q.at;if(age>span)break;
  int x=GW-1-int(uint64_t(age)*(GW-1)/span);
  if(!isfinite(q.raw)){gap[x]=true;continue;}
  float z=q.raw+offset;deepest=fmaxf(deepest,z);
  if(!isfinite(bins[x])||z<bins[x])bins[x]=z; // retain the shallowest reading in each pixel bucket
 }
 // Join adjacent valid 500ms samples across pixels; never bridge a gap
 // wider than one second of history. This avoids fabricating lost depth data.
 int previous=-1;int maxGap=int(1000u*(GW-1)/span)+1;
 for(int x=0;x<GW;x++){if(gap[x]&&!isfinite(bins[x])){previous=-1;continue;}if(isfinite(bins[x])){if(previous>=0&&x-previous<=maxGap){float z0=bins[previous],z1=bins[x];for(int k=previous+1;k<x;k++)if(!gap[k])bins[k]=z0+(z1-z0)*float(k-previous)/float(x-previous);}previous=x;}}
 // Smallest five-metre range that contains all visible depth samples.
 float scale=fmaxf(5.0f,5.0f*ceilf(deepest/5.0f));
 for(int i=0;i<4;i++){snprintf(b,sizeof b,"%.1f",scale*i/3);lv_label_set_text(axis[i],b);}
 snprintf(b,sizeof b,"%d min | 0-%.0f m AUTO",historyMinutes,scale);lv_label_set_text(graphInfo,b);center(graphInfo,470);
 if(!graphPixels)return;
 // Fill under the seabed; the fill is red ONLY at <=1m clearance.
 // The vertical scale increases downward. Missing samples remain gaps.
 for(int x=0;x<GW;x++){
  float z=bins[x];int floorY=isfinite(z)?int(fmaxf(0,fminf(GH-1,z*(GH-1)/scale))):-1;
  bool shallow=isfinite(z)&&z<=1;
  for(int y=0;y<GH;y++){
   bool grid=y==0||y==GH-1||y==(GH-1)/3||y==2*(GH-1)/3||x%82==0||x==GW-1;
   lv_color_t col=lv_color_hex(grid?0x285166:0x071722);
   if(floorY>=0&&y>=floorY){
    col=lv_color_hex(shallow?(grid?0x9c292e:0x72151e):(grid?0x176075:0x075064));
    if(y==floorY||y==floorY+1)col=lv_color_hex(0x00d7f0);
   }
   graphPixels[y*GW+x]=col;
  }
 }
 lv_obj_invalidate(graph);
}
// Polar data is two separate observed-performance datasets, not a predicted target.
constexpr int PB=8, PA=36, PW=460, PH=306, PCX=230, PCY=153, PR=139;
struct PolarBin {uint32_t n;float mean;float best;};
struct PolarData {uint32_t magic;PolarBin bins[2][PB][PA];};
PolarData* polar=nullptr;
constexpr uint32_t POLAR_MAGIC=0x504f4c31;
const uint32_t polarColors[PB]={0x8bb5ff,0x00d7f0,0x45e58e,0xe7ed52,0xffad46,0xff737b,0xd9a0ff,0xffffff};
struct PolarWindow {float w=0,a=0,v=0,sumW=0,sumSin=0,sumCos=0,sumV=0;unsigned count=0;uint32_t since=0;};
PolarWindow windows[2];
bool polarRecord=false,polarDirty=false,polarSaveError=false,polarSdError=false;
int polarMode=0;uint32_t polarLastSample=0,polarLastSave=0,polarLastDraw=0,polarSession=0;
lv_obj_t *polarCanvas=nullptr,*polarStatus=nullptr,*polarModeLabel=nullptr,*polarRecordLabel=nullptr,*polarCount=nullptr,*polarScaleLabel=nullptr;
lv_color_t* polarPixels=nullptr;
// One active rig in RAM. Each rig is stored separately as compact centiknot bins.
struct CompactPolarBin {uint16_t n,mean,best;};
struct CompactPolar {uint32_t magic;CompactPolarBin bins[2][PB][PA];};
static CompactPolar* compactPolar=nullptr;
static PolarData* polarLoadScratch=nullptr;
constexpr uint32_t RIG_MAGIC=0x52494731;
int activeRig=-1,draftHead=0,draftMain=0;
const char* headsails[]={"No. 1","No. 2","No. 3","Asymmetric"};
const char* mainsails[]={"Full main","1 reef","2 reefs"};
lv_obj_t *wardrobe=nullptr,*wardrobeStatus=nullptr,*rigLabel=nullptr,*headButtons[4]={},*mainButtons[3]={};
bool wardrobeOpen=false;
void rigKey(char* b,int rig){snprintf(b,12,"rig%d",rig);}
void rigName(char* b,size_t len,int rig){
 if(rig<0)snprintf(b,len,"UNCLASSIFIED - SWIPE UP");
 else snprintf(b,len,"%s / %s",headsails[rig/3],mainsails[rig%3]);
}
// A verified SD archive is supplementary to the current flash copy.
// Keep the flash recovery copy until migration has been tested on the boat.
uint32_t polarChecksum(const void* p,size_t n){
 const uint8_t* b=static_cast<const uint8_t*>(p);uint32_t h=2166136261u;
 while(n--){h^=*b++;h*=16777619u;}return h;
}
bool readPolarSD(int rig,CompactPolar* data){
 if(!SD_IsMounted()||!data||rig<0||rig>=12)return false;
 char path[48];snprintf(path,sizeof path,"/sdcard/polar-rig-%d.bin",rig);
 FILE* f=fopen(path,"rb");if(!f)return false;
 uint32_t checksum=0;bool ok=fread(data,1,sizeof *data,f)==sizeof *data&&fread(&checksum,1,sizeof checksum,f)==sizeof checksum&&fgetc(f)==EOF;
 fclose(f);return ok&&data->magic==RIG_MAGIC&&checksum==polarChecksum(data,sizeof *data);
}
bool archivePolarSD(int rig,const CompactPolar* data){
 if(!SD_IsMounted()||!data||rig<0||rig>=12)return false;
 char path[48],tmp[48],bak[48];snprintf(path,sizeof path,"/sdcard/polar-rig-%d.bin",rig);snprintf(tmp,sizeof tmp,"/sdcard/polar-rig-%d.tmp",rig);snprintf(bak,sizeof bak,"/sdcard/polar-rig-%d.bak",rig);
 FILE* f=fopen(tmp,"wb");if(!f)return false;
 uint32_t checksum=polarChecksum(data,sizeof *data);
 bool ok=fwrite(data,1,sizeof *data,f)==sizeof *data&&fwrite(&checksum,1,sizeof checksum,f)==sizeof checksum;
 if(fclose(f)!=0)ok=false;if(!ok){remove(tmp);return false;}
 remove(bak);bool hadOld=rename(path,bak)==0;
 if(rename(tmp,path)!=0){if(hadOld)rename(bak,path);remove(tmp);return false;}
 // Flash is still authoritative; retain prior SD snapshot for recovery.
 return true;
}
bool persistPolar(){
 if(!polarDirty)return true;
 if(!polar||!compactPolar)return false;
 Preferences p;if(!p.begin("sailpolar",false)){polarSaveError=true;return false;}
 bool ok=false;
 if(activeRig>=0){
  compactPolar->magic=RIG_MAGIC;
  for(int m=0;m<2;m++)for(int w=0;w<PB;w++)for(int j=0;j<PA;j++){
   auto z=polar->bins[m][w][j];auto& q=compactPolar->bins[m][w][j];
   q.n=uint16_t(z.n>65535u?65535u:z.n);
   q.mean=uint16_t(lroundf(z.mean*100));q.best=uint16_t(lroundf(z.best*100));
  }
  char key[12];rigKey(key,activeRig);
  ok=p.putBytes(key,compactPolar,sizeof *compactPolar)==sizeof *compactPolar;
  if(ok&&SD_IsMounted()&&!archivePolarSD(activeRig,compactPolar))polarSdError=true;
 }
 p.end();
 polarSaveError=!ok;if(ok)polarDirty=false;return ok;
}
bool loadRig(int rig){
 if(!polar||!compactPolar||!polarLoadScratch)return false;
 auto& next=*polarLoadScratch;next={};next.magic=POLAR_MAGIC;Preferences p;
 if(!p.begin("sailpolar",false))return false;
 bool ok=true;
 if(rig<0){
  // Existing unclassified data remains available, but is never tagged retroactively.
  size_t len=p.getBytesLength("bins1");
  if(len)ok=len==sizeof next&&p.getBytes("bins1",&next,sizeof next)==sizeof next&&next.magic==POLAR_MAGIC;
 }else{
  char key[12];rigKey(key,rig);size_t len=p.getBytesLength(key);
  bool loaded=false;
  if(len){loaded=len==sizeof *compactPolar&&p.getBytes(key,compactPolar,sizeof *compactPolar)==sizeof *compactPolar&&compactPolar->magic==RIG_MAGIC;ok=loaded;}
  else if(SD_IsMounted()){char path[48];snprintf(path,sizeof path,"/sdcard/polar-rig-%d.bin",rig);FILE* probe=fopen(path,"rb");if(probe){fclose(probe);loaded=readPolarSD(rig,compactPolar);ok=loaded;}}
  if(loaded){
   for(int m=0;m<2;m++)for(int w=0;w<PB;w++)for(int j=0;j<PA;j++){
    auto q=compactPolar->bins[m][w][j];auto& z=next.bins[m][w][j];
    if(q.n&&q.mean<=q.best&&q.best<=4000){z.n=q.n;z.mean=q.mean*.01f;z.best=q.best*.01f;}
   }
  }
 }
 p.end();if(!ok)return false;
 for(auto& mode:next.bins)for(auto& band:mode)for(auto& z:band)if(z.n>100000000u||!isfinite(z.mean)||!isfinite(z.best)||z.mean<0||z.best<z.mean||z.best>40)z={};
 *polar=next;activeRig=rig;polarDirty=false;polarSaveError=false;return true;
}
void loadPolar(){
 // Require explicit sail selection after boot: yesterday's sail plan may differ.
 if(!loadRig(-1)){if(polar){*polar={};polar->magic=POLAR_MAGIC;}polarSaveError=true;}
}
void updateWardrobe(){
 for(int i=0;i<4;i++)lv_obj_set_style_bg_color(headButtons[i],lv_color_hex(i==draftHead?0x078da7:0x263c50),0);
 for(int i=0;i<3;i++)lv_obj_set_style_bg_color(mainButtons[i],lv_color_hex(i==draftMain?0x078da7:0x263c50),0);
}
void wardrobeHead(lv_event_t* e){draftHead=int(intptr_t(lv_event_get_user_data(e)));updateWardrobe();}
void wardrobeMain(lv_event_t* e){draftMain=int(intptr_t(lv_event_get_user_data(e)));updateWardrobe();}
void closeWardrobe(lv_event_t*){wardrobeOpen=false;windows[0]={};windows[1]={};lv_obj_add_flag(wardrobe,LV_OBJ_FLAG_HIDDEN);polarLastDraw=0;}
void openWardrobe(lv_event_t*){
 wardrobeOpen=true;windows[0]={};windows[1]={};
 draftHead=activeRig>=0?activeRig/3:0;draftMain=activeRig>=0?activeRig%3:0;
 updateWardrobe();lv_label_set_text(wardrobeStatus,"");
 lv_obj_clear_flag(wardrobe,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(wardrobe);
}
void applyRig(int rig){
 if(!persistPolar()){lv_label_set_text(wardrobeStatus,"SAVE FAILED - PREVIOUS RIG RETAINED");return;}
 if(rig!=activeRig&&!loadRig(rig)){lv_label_set_text(wardrobeStatus,"LOAD FAILED - PREVIOUS RIG RETAINED");return;}
 if(rig<0){polarRecord=false;lv_label_set_text(polarRecordLabel,"START SAILING");}
 char b[60];rigName(b,sizeof b,activeRig);lv_label_set_text(rigLabel,b);center(rigLabel,18);
 closeWardrobe(nullptr);
}
void saveWardrobe(lv_event_t*){applyRig(draftHead*3+draftMain);}
void legacyWardrobe(lv_event_t*){applyRig(-1);}
void buildWardrobe(){
 wardrobe=lv_obj_create(lv_layer_top());lv_obj_set_size(wardrobe,480,480);lv_obj_set_pos(wardrobe,0,0);
 lv_obj_clear_flag(wardrobe,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
 lv_obj_set_style_bg_color(wardrobe,lv_color_hex(AndroidPalette::settings),0);lv_obj_set_style_bg_opa(wardrobe,LV_OPA_COVER,0);lv_obj_set_style_pad_all(wardrobe,0,0);lv_obj_set_style_border_width(wardrobe,0,0);lv_obj_set_style_radius(wardrobe,0,0);
 text(wardrobe,"SAIL WARDROBE",&inter_24,240,27);
 text(wardrobe,"HEADSAIL",&inter_24,240,67);
 for(int i=0;i<4;i++)headButtons[i]=depthButton(wardrobe,headsails[i],14+(i%2)*232,86+(i/2)*62,220,54,wardrobeHead,(void*)intptr_t(i));
 text(wardrobe,"MAINSAIL",&inter_24,240,226);
 for(int i=0;i<3;i++)mainButtons[i]=depthButton(wardrobe,mainsails[i],12+i*154,249,148,62,wardrobeMain,(void*)intptr_t(i));
 auto old=depthButton(wardrobe,"VIEW OLD UNCLASSIFIED DATA",20,326,440,40,legacyWardrobe);
 auto l=lv_obj_get_child(old,0);lv_obj_set_style_text_font(l,&inter_16,0);
 wardrobeStatus=text(wardrobe,"",&inter_16,240,386,0xff5555);
 depthButton(wardrobe,"CANCEL",14,410,220,56,closeWardrobe);
 depthButton(wardrobe,"APPLY SAILS",246,410,220,56,saveWardrobe);
 lv_obj_add_flag(wardrobe,LV_OBJ_FLAG_HIDDEN);
}
void polarLog(uint32_t now,int mode,float w,float a,float v){
 // CSV is supplementary; learned bins also live in flash and work without SD.
 if(!SD_IsMounted())return;
 FILE* f=fopen("/sdcard/sailpolar_rigs.csv","a+");if(!f){polarSdError=true;return;}
 fseek(f,0,SEEK_END);
 if(ftell(f)==0)fprintf(f,"session,uptime_ms,headsail,main,reference,true_wind_kn,true_wind_angle_deg,boat_speed_kn\n");
 bool ok=fprintf(f,"%08lx,%lu,%s,%s,%s,%.3f,%.2f,%.3f\n",(unsigned long)polarSession,(unsigned long)now,headsails[activeRig/3],mainsails[activeRig%3],mode==0?"water":"ground",w,a,v)>0;
 if(fclose(f)!=0)ok=false;polarSdError=!ok;
}
void acceptPolar(uint32_t now,int mode,float w,float a,float v){
 if(!polar||activeRig<0)return;
 int band=int(lroundf(w/4))-1;if(band<0||band>=PB)return;
 int sector=int(lroundf(wrap(a)/10))%PA;
 auto& z=polar->bins[mode][band][sector];
 if(z.n<65535u)z.n++;z.mean+=(v-z.mean)/float(z.n);z.best=fmaxf(z.best,v);polarDirty=true;
 polarLog(now,mode,w,a,v);
}
void samplePolar(uint32_t now,int mode,float w,float a,float v){
 auto& p=windows[mode];
 if(!isfinite(w)||!isfinite(a)||!isfinite(v)||w<2||w>=34||v<1||v>40){p={};return;}
 float change=fabsf(remainderf(a-p.a,360));
 if(!p.count||change>8||fabsf(w-p.w)>2||fabsf(v-p.v)>1.5f){
  p={};p.w=w;p.a=a;p.v=v;p.since=now;
 }
 p.count++;p.sumW+=w;p.sumSin+=sinf(a*RAD);p.sumCos+=cosf(a*RAD);p.sumV+=v;
 if(now-p.since>=20000&&p.count>=10){
  float angle=wrap(atan2f(p.sumSin,p.sumCos)/RAD);
  acceptPolar(now,mode,p.sumW/p.count,angle,p.sumV/p.count);p={};
 }
}
void polarToggle(lv_event_t*){
 if(polarRecord){polarRecord=false;persistPolar();}
 else{if(activeRig<0){openWardrobe(nullptr);return;}polarRecord=true;polarSession=esp_random();polarLastSave=millis();}
 windows[0]={};windows[1]={};polarLastDraw=0;
 lv_label_set_text(polarRecordLabel,polarRecord?"STOP / SAVE":"START SAILING");
}
void polarModeToggle(lv_event_t*){polarMode=1-polarMode;polarLastDraw=0;lv_label_set_text(polarModeLabel,polarMode==0?"WATER / STW":"GROUND / GPS");}
void pixel(int x,int y,lv_color_t c){if(x>=0&&x<PW&&y>=0&&y<PH)polarPixels[y*PW+x]=c;}
void polarLine(int x0,int y0,int x1,int y1,lv_color_t c){
 int dx=abs(x1-x0),sx=x0<x1?1:-1,dy=-abs(y1-y0),sy=y0<y1?1:-1,err=dx+dy;
 while(true){pixel(x0,y0,c);if(x0==x1&&y0==y1)break;int e=2*err;if(e>=dy){err+=dy;x0+=sx;}if(e<=dx){err+=dx;y0+=sy;}}
}
void buildPolar(){
 auto p=pages[5];lv_obj_set_style_bg_color(p,lv_color_hex(AndroidPalette::depthBackground),0);
 rigLabel=text(p,"UNCLASSIFIED - SWIPE UP",&inter_24,240,18);
 polarStatus=text(p,"PAUSED - START WHEN SAILING",&inter_16,240,42,0xa1b5c9);
 polarPixels=(lv_color_t*)heap_caps_malloc(PW*PH*sizeof(lv_color_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(polarPixels){polarCanvas=lv_canvas_create(p);lv_canvas_set_buffer(polarCanvas,polarPixels,PW,PH,LV_IMG_CF_TRUE_COLOR);lv_obj_set_pos(polarCanvas,10,56);lv_canvas_fill_bg(polarCanvas,lv_color_hex(0x071722),LV_OPA_COVER);lv_obj_clear_flag(polarCanvas,LV_OBJ_FLAG_CLICKABLE);}
 else text(p,"GRAPH MEMORY UNAVAILABLE",&inter_16,240,200,0xff5555);
 text(p,"0°",&inter_16,240,62);
 text(p,"180°",&inter_16,240,354);
 text(p,"90° P",&inter_16,55,209);text(p,"90° S",&inter_16,425,209);
 polarScaleLabel=text(p,"Rings: 2 kn",&inter_16,240,367,0xa1b5c9);
 for(int i=0;i<7;i++){char b[12];snprintf(b,sizeof b,"%d kn",int(ApplesPolar::rows[i][0]));text(p,b,&inter_16,65+(i%4)*116,384+(i/4)*18,polarColors[i]);}
 text(p,"Samples",&inter_16,413,402,0xffffff);
 polarCount=text(p,"0 stable samples",&inter_16,240,421,0xa1b5c9);
 auto m=depthButton(p,"WATER / STW",8,435,228,40,polarModeToggle);polarModeLabel=lv_obj_get_child(m,0);lv_obj_set_style_text_font(polarModeLabel,&inter_16,0);
 auto r=depthButton(p,"START SAILING",244,435,228,40,polarToggle);polarRecordLabel=lv_obj_get_child(r,0);lv_obj_set_style_text_font(polarRecordLabel,&inter_16,0);
}
void drawPolar(uint32_t now,const char* status){
 if(polarLastDraw&&now-polarLastDraw<1000)return;polarLastDraw=now;
 lv_label_set_text(polarStatus,status);center(polarStatus,42);
 float maximum=0;uint64_t count=0;
 if(polar)for(auto& band:polar->bins[polarMode])for(auto& z:band){count+=z.n;if(z.n)maximum=fmaxf(maximum,z.mean);}
 float scale=fmaxf(12,ceilf(maximum/4)*4);float step=scale/4;
 char b[64];snprintf(b,sizeof b,"Apples II ORC STW | Rings %.0f kn",step);lv_label_set_text(polarScaleLabel,b);center(polarScaleLabel,367);
 snprintf(b,sizeof b,"%llu samples | %s",(unsigned long long)count,polarSaveError?"SAVE ERROR":!SD_IsMounted()?"flash only":polarSdError?"SD ERROR":"SD + flash");lv_label_set_text(polarCount,b);center(polarCount,421);
 if(!polarPixels)return;
 auto bg=lv_color_hex(0x071722),grid=lv_color_hex(0x234653);
 for(int y=0;y<PH;y++)for(int x=0;x<PW;x++){
  float r=hypotf(x-PCX,y-PCY);bool ring=false;
  for(int i=1;i<=4;i++)if(fabsf(r-PR*i/4.f)<.65f)ring=true;
  polarPixels[y*PW+x]=ring?grid:bg;
 }
 for(int a=0;a<360;a+=30)polarLine(PCX,PCY,PCX+int(PR*sinf(a*RAD)),PCY-int(PR*cosf(a*RAD)),grid);
 // Draw the actual seven ORC target curves before any observed samples.
 for(int w=0;w<7;w++){
   auto col=lv_color_hex(tint(polarColors[w]));
   const auto& row=ApplesPolar::rows[w];
   for(int side=-1;side<=1;side+=2){
     for(int j=1;j<19;j+=2){
       float a=side*row[j]*RAD,aa=side*row[j+2]*RAD;
       float r=row[j+1]*PR/scale,rr=row[j+3]*PR/scale;
       int x=PCX+int(r*sinf(a)),y=PCY-int(r*cosf(a));
       int xx=PCX+int(rr*sinf(aa)),yy=PCY-int(rr*cosf(aa));
       polarLine(x,y,xx,yy,col);polarLine(x+1,y,xx+1,yy,col);
     }
   }
 }
 if(polar)for(int w=0;w<PB;w++){
   auto col=lv_color_hex(tint(0xffffff));
  for(int a=0;a<PA;a++){
   auto z=polar->bins[polarMode][w][a];if(!z.n)continue;
   float angle=a*10*RAD,r=z.mean*PR/scale;
   int x=PCX+int(r*sinf(angle)),y=PCY-int(r*cosf(angle));
   // Only connect adjacent measured sectors; never invent missing angles.
   // White observed dots are visually distinct from reference curves.
   // No invented connections between observed samples.
   int dot=z.n>=3?2:1;for(int dy=-dot;dy<=dot;dy++)for(int dx=-dot;dx<=dot;dx++)if(dx*dx+dy*dy<=dot*dot)pixel(x+dx,y+dy,col);
  }
 }
 // A crosshair marks current observed speed only on the matching data basis.
 if(isfinite(polarWind)&&isfinite(polarAngle)&&isfinite(polarActual)&&polarActual<=scale&&((polarMode==0)==polarWaterBasis)){
   float a=polarAngle*RAD,r=polarActual*PR/scale;
   int x=PCX+int(r*sinf(a)),y=PCY-int(r*cosf(a));
   auto col=lv_color_hex(tint(polarHeld?0xffbb45:0xffffff));
   polarLine(x-5,y,x+5,y,col);polarLine(x,y-5,x,y+5,col);
 }
 lv_obj_invalidate(polarCanvas);
}
void pollPolar(uint32_t now,const Nav& n,float tws,float twa,float sog,bool motor){
 float stw=fresh(n.waterSpeed,now)?n.waterSpeed.a:NAN;
 float ww=NAN,wa=NAN;
 if(fresh(n.wind,now)&&isfinite(n.wind.a)&&isfinite(n.wind.b)&&isfinite(stw)){
  float x=n.wind.a*cosf(n.wind.b*RAD)-stw,y=n.wind.a*sinf(n.wind.b*RAD);
  ww=hypotf(x,y);if(ww>=.01f)wa=wrap(atan2f(y,x)/RAD);
 }
 if(polarRecord&&!wardrobeOpen&&activeRig>=0&&now-polarLastSample>=2000){
  polarLastSample=now;
  if(motor){windows[0]={};windows[1]={};}
  else{samplePolar(now,0,ww*KNOTS,wa,stw*KNOTS);samplePolar(now,1,tws*KNOTS,twa,sog*KNOTS);}
 }
 if(polarDirty&&now-polarLastSave>=120000){polarLastSave=now;persistPolar();}
 const char* status=activeRig<0?"ORC REFERENCE - SWIPE UP FOR SAILS":!polarRecord?"ORC REFERENCE - RECORDING PAUSED":motor?"PAUSED - ENGINE RUNNING":
   polarMode==0?(!isfinite(stw)?"WAITING FOR WATER SPEED":!isfinite(wa)?"WAITING FOR WIND":"RECORDING STABLE SAILING"):
   (!isfinite(twa)?"WAITING FOR GPS / HEADING":"RECORDING STABLE SAILING");
 if(lv_scr_act()==pages[5])drawPolar(now,polarHeld?"HELD LIVE MARKER - RECORDING REQUIRES REAL DATA":status);
}
#include "marine_extra.h"
#include "marine_gateway.h"
#include "marine_v013.h"
#include "marine_ais_ui.h"
#include "MasterMenu.h"
void gesture(lv_event_t* e){
 auto in=lv_indev_get_act();if(!in)return;
 auto dir=lv_indev_get_gesture_dir(in);if(lv_scr_act()==pages[3]&&dir==LV_DIR_TOP){lv_indev_wait_release(in);aisOpenList(nullptr);return;}if(calPage&&lv_scr_act()==calPage)return;if(dir==LV_DIR_BOTTOM){lv_indev_wait_release(in);openMaster(nullptr);return;}if(dir==LV_DIR_TOP&&lv_scr_act()==pages[5]){lv_indev_wait_release(in);openWardrobe(nullptr);return;}if(dir!=LV_DIR_LEFT&&dir!=LV_DIR_RIGHT)return;
 int i=0;while(i<PAGE_COUNT-1&&pages[i]!=lv_scr_act())i++;
 const int order[]={6,10,0,1,4,3,2,7,5,8,9};int pos=0;while(pos<PAGE_COUNT-1&&order[pos]!=i)pos++;int n=order[(pos+(dir==LV_DIR_LEFT?1:PAGE_COUNT-1))%PAGE_COUNT];
 lv_indev_wait_release(in);lv_obj_invalidate(pages[n]);lv_scr_load_anim(pages[n],dir==LV_DIR_LEFT?LV_SCR_LOAD_ANIM_MOVE_LEFT:LV_SCR_LOAD_ANIM_MOVE_RIGHT,240,0,false);
}
void bubble(lv_obj_t* p){for(uint32_t i=0;i<lv_obj_get_child_cnt(p);i++){auto c=lv_obj_get_child(p,i);lv_obj_add_flag(c,LV_OBJ_FLAG_GESTURE_BUBBLE);bubble(c);}}
float trueHeading(const Nav& n,uint32_t now){
 if(!fresh(n.heading,now))return NAN;
 if(n.heading.b==0)return n.heading.a;
 if(n.heading.b!=1)return NAN;
 float v=isfinite(n.heading.c)?n.heading.c:fresh(n.variation,now)?n.variation.a:NAN;
 return isfinite(v)?wrap(n.heading.a+v):NAN;
}
float trueCog(const Nav& n,uint32_t now){
 if(!fresh(n.gps,now)||!isfinite(n.gps.a))return NAN;
 if(n.gps.c==0)return n.gps.a;
 if(n.gps.c==1&&fresh(n.variation,now))return wrap(n.gps.a+n.variation.a);
 return NAN;
}
}
bool marine_sensor_snapshot(SensorTx::Sample& out){portENTER_CRITICAL(&sensorMux);out=sensorSnapshot;portEXIT_CRITICAL(&sensorMux);return out.enabled;}
bool marine_wifi_client(){return gatewayClient();}
void marine_wifi_forward(uint32_t p,uint8_t src,uint8_t dst,uint8_t pri,const uint8_t* b,int len){gatewayQueue(p,src,dst,pri,b,len);}
// The Bailey library supplies fully reassembled PGNs to this receive hook.
// A single snapshot protects paired angles/speeds and timestamps across cores.
void instrument_receive(uint32_t p,const uint8_t* b,int len,uint8_t source){
 portENTER_CRITICAL(&mux);
 live.solarGps.receive(p,b,len,millis());
 if(p==130306){auto w=decodeWind130306(b,len);live.windPackets++;live.windReference=w.reference;live.windLastAt=millis();if(w.apparent){live.apparentPackets++;auto previous=live.wind;store(live.wind,w.speed,w.angle,0,isfinite(w.speed)||isfinite(w.angle));if(previous.good&&isfinite(previous.goodA)&&isfinite(previous.goodB)&&(!isfinite(w.speed)||!isfinite(w.angle))){live.wind.goodA=previous.goodA;live.wind.goodB=previous.goodB;live.wind.goodC=previous.goodC;live.wind.goodAt=previous.goodAt;live.wind.good=true;}}
 else if(w.reference==3||w.reference==4){auto t=decodeRelativeTrueWind130306(b,len);auto& dst=t.reference==4?live.windTrueWater:live.windTrueBoat;store(dst,t.speed,t.angle,0,isfinite(t.speed)&&isfinite(t.angle));}}
 else if(p==129284){auto w=decode129284(b,len);live.waypointPackets++;live.wpCache.accept(w,source,millis());if(w.id<0xfffffffdU&&w.id!=live.waypointId){live.waypoint=Sample{};live.waypointLat=live.waypointLon=NAN;live.waypointId=w.id;}if(w.valid){if(isfinite(w.lat)&&isfinite(w.lon)){live.waypointLat=w.lat;live.waypointLon=w.lon;}else if(!isfinite(w.bearing)){live.waypointLat=live.waypointLon=NAN;}}store(live.waypoint,w.bearing,w.ref,0,w.valid);}
 else if(p==129283&&len>=2&&((b[1]>>6)&3)==1){live.wpCache.terminate(source);live.waypoint=Sample{};live.waypointId=0xffffffffu;live.waypointLat=live.waypointLon=NAN;}
 else if(p==127250&&len>=8){auto h=u16(b+1);int16_t v=int16_t(u16(b+5));unsigned ref=b[7]&3;store(live.heading,h*.0001f/RAD,ref,v>=-31416&&v<=31416? v*.0001f/RAD:NAN,angleOK(h)&&ref<=1);}
 else if(p>=130310&&p<=130316){auto w=WeatherRx::decode(p,b,len);
  if(isfinite(w.temp))store(live.airTemp,w.temp,0,0,true);
  if(isfinite(w.rh))store(live.airHumidity,w.rh,0,0,true);
  if(isfinite(w.pressure))store(live.baroPressure,w.pressure,0,0,true);
  if(isfinite(w.dew))store(live.dewPoint,w.dew,0,0,true);
 }
 else if(p==127258&&len>=6){int16_t v=int16_t(u16(b+4));store(live.variation,v*.0001f/RAD,0,0,v>=-31416&&v<=31416);}
 else if(p==129026&&len>=6){auto c=u16(b+2),s=u16(b+4);store(live.gps,angleOK(c)?c*.0001f/RAD:NAN,s*.01f,b[1]&3,s<65534);}
 else if(p==129025&&len>=8){double lat=int32_t(u32(b))*1e-7,lon=int32_t(u32(b+4))*1e-7;store(live.position,lat,lon,0,fabs(lat)<=90&&fabs(lon)<=180);}
 else if(p==128259&&len>=3){auto v=u16(b+1);store(live.waterSpeed,v*.01f,0,0,v<65534);}
 else if(p==127488&&len>=3){auto rpm=u16(b+1);if(rpm<65534&&rpm>400){engineRunSeen=true;lastEngineRun=millis();}}
 else if(p==128267&&len>=5){auto d=u32(b+1);bool valid=d<0xfffffffdu;if(live.depthSource.accept(source,valid,millis())){store(live.depth,valid?d*.01f:NAN,0,0,valid);if(valid)live.lastGoodDepth=live.depth;}}
 else if(p==127257&&len>=7){auto a=decodeAttitude127257(b,len);if(isfinite(a.roll))store(live.attitude,a.roll,a.pitch,0,true);}
 portEXIT_CRITICAL(&mux);
}
bool save_instrument_range(int s){Preferences p;if(!p.begin("windradar",false))return false;bool ok=p.putUChar("range",screen_configs[s].graph_time_range)==1;p.end();return ok;}
// Dedicated high-contrast four-quadrant dashboard. No graphs or compass decorations.
void fourPosition(lv_obj_t* o,int x,int y){
 lv_obj_update_layout(o);lv_obj_set_pos(o,x-lv_obj_get_width(o)/2,y-lv_obj_get_height(o)/2);
}
void fourSet(lv_obj_t* o,const char* s,int x,int y,const lv_font_t* largest,int maxWidth){
 lv_label_set_text(o,s);lv_obj_set_style_text_font(o,largest,0);lv_obj_update_layout(o);
 if(lv_obj_get_width(o)>maxWidth){lv_obj_set_style_text_font(o,&inter_48,0);lv_obj_update_layout(o);}
 if(lv_obj_get_width(o)>maxWidth){lv_obj_set_style_text_font(o,&lv_font_montserrat_36,0);}
 fourPosition(o,x,y);
}
void buildFourMetrics(){
 auto p=pages[10];lv_obj_set_style_bg_color(p,lv_color_hex(AndroidPalette::background),0);
 const char* names[]={"SPEED OVER GROUND","APPARENT WIND","HEADING","DEPTH BELOW KEEL"};
 const char* units[]={"knots","knots","--","metres"};
 const uint32_t colors[]={AndroidPalette::speed,AndroidPalette::apparent,AndroidPalette::heading,AndroidPalette::depth};
 for(int i=0;i<4;i++){
   int x=120+240*(i%2),y=240*(i/2);
   text(p,names[i],&inter_16,x,y+27,colors[i]);
   fourValues[i]=text(p,"--",&inter_72,x,y+(i==0?94:115),colors[i]);
   fourUnits[i]=text(p,units[i],&inter_16,x,y+208,colors[i]);
 }
 // percentage gets its own line of pixels in the speed tile, not over the other readings.
 fourPct=text(p,"--%",&inter_24,120,165,AndroidPalette::speed);
 for(int i=0;i<2;i++){auto d=lv_obj_create(p);lv_obj_remove_style_all(d);lv_obj_set_pos(d,i?8:239,i?239:8);lv_obj_set_size(d,i?464:2,i?2:464);lv_obj_set_style_bg_opa(d,LV_OPA_COVER,0);themed(d,0x404040,true);lv_obj_clear_flag(d,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);}
}
void renderFourMetrics(float sog,float aws,float heading,bool magnetic,bool local,bool aligned,bool held,float raw){
 char b[48];
 if(isfinite(sog))snprintf(b,sizeof b,"%.1f",sog*KNOTS);else strcpy(b,"--");
 // Give speed and performance completely separate vertical areas.
 fourSet(fourValues[0],b,120,94,&inter_72,226);
 char pct[32];polarPerformanceText(pct,sizeof pct);
 fourSet(fourPct,pct,120,165,&inter_24,226);
 if(isfinite(aws))snprintf(b,sizeof b,"%.1f",aws*KNOTS);else strcpy(b,"--");fourSet(fourValues[1],b,360,115,&inter_72,226);
 if(isfinite(heading))snprintf(b,sizeof b,"%03d",int(lroundf(wrap(heading)))%360);else strcpy(b,"--");fourSet(fourValues[2],b,120,355,&inter_72,226);
 float clearance=isfinite(raw)&&offsetSet?raw+offsetTenths*.1f:NAN;
 if(isfinite(clearance))snprintf(b,sizeof b,"%.1f",clearance);else strcpy(b,"--");fourSet(fourValues[3],b,360,355,&inter_72,226);
 lv_obj_set_style_text_color(fourValues[3],lv_color_hex(tint(isfinite(clearance)&&clearance<=1?AndroidPalette::shallow:AndroidPalette::depth)),0);
 
 lv_label_set_text(fourUnits[0],polarHeld?"kn | HELD POLAR":isfinite(polarPct)?(polarWaterBasis?"kn | STW POLAR":"kn | GPS EST."):polarReason);fourPosition(fourUnits[0],120,208);
 lv_label_set_text(fourUnits[2],!isfinite(heading)?"HEADING LOST":held?(magnetic?"MAG / HELD":"TRUE / HELD"):local?(aligned?"MAG / LOCAL":"MAG / UNALIGNED"):magnetic?"MAGNETIC / deg":"TRUE / deg");lv_obj_set_style_text_color(fourValues[2],lv_color_hex(tint(held?0xffbb45:AndroidPalette::heading)),0);fourPosition(fourUnits[2],120,448);
 lv_label_set_text(fourUnits[3],!offsetSet?"SET KEEL OFFSET":isfinite(clearance)&&clearance<=1?"SHALLOW / m":"metres");fourPosition(fourUnits[3],360,448);
}
void instrument_begin(){
 styled=psArray<Styled>(1200);history=psArray<DepthPoint>(HIST);polar=psArray<PolarData>(1);compactPolar=psArray<CompactPolar>(1);polarLoadScratch=psArray<PolarData>(1);
 WiFi.persistent(false);WiFi.softAPdisconnect(true);WiFi.disconnect(true);WiFi.mode(WIFI_OFF);
 {Preferences p;if(p.begin("winddisplay",true)){brightness=p.getUChar("brightness",100);p.end();}if(brightness<5||brightness>100)brightness=100;}Set_Backlight(brightness);buzzer_mode=1;{Preferences p;if(p.begin("v013display",true)){paletteMode=p.getUChar("palette",0);distanceMode=p.getBool("distance",false);dampingTenths=p.getUChar("damping",4);noGo=p.getUChar("nogo",35);polarAutoNoGo=p.getBool("autoVMG",true);mountYaw=p.getUChar("mount34",DisplayBuffer::DefaultMount);if(mountYaw>=24)mountYaw=DisplayBuffer::DefaultMount;p.end();}if(paletteMode>2)paletteMode=0;if(noGo<25||noGo>60)noGo=35;if(dampingTenths>20)dampingTenths=4;}
 for(int i=0;i<PAGE_COUNT;i++){pages[i]=lv_obj_create(NULL);lv_obj_clear_flag(pages[i],LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);lv_obj_add_flag(pages[i],LV_OBJ_FLAG_CLICKABLE);lv_obj_set_style_bg_color(pages[i],lv_color_black(),0);lv_obj_set_style_bg_opa(pages[i],LV_OPA_COVER,0);lv_obj_set_style_pad_all(pages[i],0,0);lv_obj_add_event_cb(pages[i],gesture,LV_EVENT_GESTURE,nullptr);}
 ui_Screen1=pages[0];ui_Screen2=pages[1];ui_Screen3=pages[2];ui_Screen4=pages[3];
 screen_configs[2].display_type=DISPLAY_TYPE_ANCHOR;screen_configs[3].display_type=DISPLAY_TYPE_AIS;
 screen_configs[3].graph_time_range=AIS_RANGE_2NM;{Preferences p;if(p.begin("windradar",true)){uint8_t r=p.getUChar("range",AIS_RANGE_2NM);if(r<=AIS_RANGE_20NM)screen_configs[3].graph_time_range=r;p.end();}}strcpy(screen_configs[3].number_bg_color,"#001020");
 makeFace();buildDial(0);buildDial(1);
 anchor_display_create(2);ais_display_create(3);
 aisMode=text(pages[3],"NORTH UP - NO HEADING",&inter_16,240,12,0xffbb45);
 {Preferences p;if(p.begin("keeldepth",true)){uint32_t k=p.getUInt("config",0);p.end();int m=(k>>8)&255,o=int(k&255)-100;if((k&0xffff0000u)==0x4b440000u&&o>=-100&&o<=100&&(m==1||m==2||m==3||m==10)){offsetTenths=o;historyMinutes=m;offsetSet=true;}}}
 marine_ais_allocate();buildSpeedDepth();loadPolar();buildPolar();buildExtras();buildV013();buildFourMetrics();
 for(auto p:pages)bubble(p);
 buildControls();buildDepthPanel();buildWardrobe();aisBuildList();
 loadCompassAlignment();loadSensorSettings();loadTimeZoneSettings();lv_scr_load(pages[6]);gatewayBoot();enable_nmea2000();if(!gatewayClient())initSensors();
}
void instrument_poll(){
 gatewayPoll();if(!gatewayClient()){pollSensors();updateSensorSnapshot();}ais_display_poll();
 static uint32_t last=0,lastAnchor=0;
 uint32_t now=millis();if(brightnessDirty&&now-brightnessChanged>=1200){Preferences p;if(p.begin("winddisplay",false)){p.putUChar("brightness",brightness);p.end();}brightnessDirty=false;}if(now-last<80)return;float dt=last?fminf(1,(now-last)*.001f):.08f;last=now;refreshAlign();if(sensorPanel&&!lv_obj_has_flag(sensorPanel,LV_OBJ_FLAG_HIDDEN))refreshSensorSettings();
 Nav n;bool motor;portENTER_CRITICAL(&mux);n=live;motor=engineRunSeen&&uint32_t(now-lastEngineRun)<10000;portEXIT_CRITICAL(&mux);
 now=millis(); // sample timestamp cannot be newer than snapshot clock
 float h=trueHeading(n,now),c=trueCog(n,now),s=fresh(n.gps,now)?n.gps.b:NAN;
 float mag=magneticHeading(n,now);if(localHeadingValid(now)&&swing.phase==CompassSwing::Idle){mag=imuHeading;float v=variation(n,now);h=isfinite(v)?wrap(mag+v):NAN;}
 bool wind=fresh(n.wind,now);float aws=wind?n.wind.a:NAN,awa=wind?n.wind.b:NAN;bool windPair=isfinite(aws)&&isfinite(awa);
 float tws=NAN,twa=NAN;const char* why="";bool stationary=stationaryWind.update(now,isfinite(s)?s*KNOTS:NAN);trueWindEstimated=false;
 if(!windPair)why="NO WIND DATA";
 else if(stationary){tws=aws;twa=awa;trueWindEstimated=true;why="STATIONARY ESTIMATE";}
 else if(!isfinite(h)&&!(isfinite(mag)&&fresh(n.gps,now)&&n.gps.c==1&&isfinite(n.gps.a)))why="NO HEADING REFERENCE";
 else if(!isfinite(s)||(!isfinite(c)&&!(isfinite(mag)&&fresh(n.gps,now)&&n.gps.c==1&&isfinite(n.gps.a))&&s>=.05f))why="NO GPS COURSE";
 else {
  // If true heading/COG cannot be formed, use matching magnetic references only.
  float hh=h,cc=c;
  if((!isfinite(hh)||!isfinite(cc))&&isfinite(mag)&&fresh(n.gps,now)&&n.gps.c==1&&isfinite(n.gps.a)){hh=mag;cc=n.gps.a;}
  float gx=s>=.05f?s*cosf(cc*RAD):0,gy=s>=.05f?s*sinf(cc*RAD):0;
  float x=aws*cosf((hh+awa)*RAD)-gx,y=aws*sinf((hh+awa)*RAD)-gy;
  tws=hypotf(x,y);if(tws>=.01f)twa=wrap(atan2f(y,x)/RAD-hh);
 }
 // Use received true wind when GPS-derived true wind is unavailable.
 if((!isfinite(tws)||!isfinite(twa)||trueWindEstimated)&&fresh(n.windTrueWater,now)){
  tws=n.windTrueWater.a;twa=n.windTrueWater.b;why="";trueWindEstimated=false;
 }else if((!isfinite(tws)||!isfinite(twa)||trueWindEstimated)&&fresh(n.windTrueBoat,now)){
  tws=n.windTrueBoat.a;twa=n.windTrueBoat.b;why="";trueWindEstimated=false;
 }
 gatewayPublish(now,n,mag,aws,awa,tws,twa,s);
 polarTarget=polarPct=polarActual=polarWind=polarAngle=guidanceWind=guidanceAngle=NAN;polarWaterBasis=false;
 polarReason="NO LIVE WIND / SPEED";
 if(swing.phase==CompassSwing::Idle){
   double pw=tws*KNOTS,pa=twa,actual=s*KNOTS;
   if(fresh(n.windTrueWater,now)&&fresh(n.waterSpeed,now)&&isfinite(n.waterSpeed.a)&&n.waterSpeed.a>=0){
     pw=n.windTrueWater.a*KNOTS;pa=n.windTrueWater.b;actual=n.waterSpeed.a*KNOTS;polarWaterBasis=true;
   }else if(windPair&&fresh(n.waterSpeed,now)&&isfinite(n.waterSpeed.a)&&n.waterSpeed.a>=0){
     double stw=n.waterSpeed.a,wx=aws*cosf(awa*RAD)-stw,wy=aws*sinf(awa*RAD);
     pw=hypot(wx,wy)*KNOTS;pa=atan2(wy,wx)/RAD;actual=stw*KNOTS;polarWaterBasis=true;
   }
   polarActual=actual;polarWind=pw;polarAngle=pa;
   guidanceWind=pw;guidanceAngle=pa;
   // A network-supplied relative true-wind pair is sufficient for steering advice even without speed data.
   if(!polarWaterBasis&&fresh(n.windTrueWater,now)){guidanceWind=n.windTrueWater.a*KNOTS;guidanceAngle=n.windTrueWater.b;}
   else if(!polarWaterBasis&&fresh(n.windTrueBoat,now)){guidanceWind=n.windTrueBoat.a*KNOTS;guidanceAngle=n.windTrueBoat.b;}
   if(!isfinite(guidanceWind)&&windPair&&isfinite(s)&&s*KNOTS<.7){guidanceWind=aws*KNOTS;guidanceAngle=awa;}
   polarTarget=ApplesPolar::speed(pw,pa);
   if(motor)polarReason="ENGINE RUNNING";
   else if(trueWindEstimated&&!polarWaterBasis)polarReason="STATIONARY WIND EST.";
   else if(!isfinite(pw)||!isfinite(pa)||!isfinite(actual))polarReason="NEED WIND / BOAT SPEED";
   else if(ApplesPolar::bracket(pw)<0)polarReason="TWS OUTSIDE 6-20 KN";
   else if(!isfinite(polarTarget))polarReason="ANGLE OUTSIDE POLAR";
   else {polarPct=ApplesPolar::percent(pw,pa,actual);polarReason=polarWaterBasis?"STW POLAR":"GPS EST.";}
 }else {polarReason="COMPASS CALIBRATING";
 }
 uint32_t frameStart=micros();
 float lat=fresh(n.position,now)?n.position.a:NAN,lon=fresh(n.position,now)?n.position.b:NAN;
 float depth=fresh(n.depth,now)?n.depth.a:NAN;
 rawDisplayNav=n;auto view=displayNav(n,now);
 static DisplayBuffer::Hold trueSpeed,trueAngle;
 static DisplayBuffer::Filter smoothSog,smoothAws,smoothAwa,smoothTws,smoothTwa,smoothMag,smoothTrue,waypointFilter;
 static uint32_t previousWaypoint=0xffffffffu;static float previousWpRef=NAN;
 if(previousWaypoint!=view.waypointId||previousWpRef!=view.waypoint.b){waypointFilter.clear();previousWaypoint=view.waypointId;previousWpRef=view.waypoint.b;}
 if(fresh(view.waypoint,now))view.waypoint.a=waypointFilter.step(view.waypoint.a,dt,dampingTenths*.1f,true);else waypointFilter.clear();
 trueSpeed.set(tws,now);trueAngle.set(twa,now);
 float vs=smoothSog.step(fresh(view.gps,now)?view.gps.b:NAN,dt,dampingTenths*.1f);
 float va=smoothAws.step(fresh(view.wind,now)?view.wind.a:NAN,dt,dampingTenths*.1f);
 float vang=smoothAwa.step(fresh(view.wind,now)?view.wind.b:NAN,dt,dampingTenths*.1f,true);
 float vt=smoothTws.step(trueSpeed.get(now,DisplayBuffer::FastHold),dt,dampingTenths*.1f);
 float vta=smoothTwa.step(trueAngle.get(now,DisplayBuffer::FastHold),dt,dampingTenths*.1f,true);
 if((!isfinite(tws)&&isfinite(vt))||(!isfinite(twa)&&isfinite(vta)))displayHeld=windHeld=true;
 float vm=smoothMag.step(magneticHeading(view,now),dt,dampingTenths*.1f,true);
 float vh=smoothTrue.step(trueHeading(view,now),dt,dampingTenths*.1f,true);
 if(fresh(view.heading,now)&&view.heading.b==0)view.heading.a=vh;
 // Retain the last complete performance tuple for display only. Never retain an
 // old performance percentage across an engine start, calibration or invalid polar envelope.
 static DisplayBuffer::Hold perf[4];static DisplayBuffer::Filter perfFilter[4];
 static bool perfBasis=false;static bool hadPerf=false;
 bool complete=isfinite(polarActual)&&isfinite(polarWind)&&isfinite(polarAngle)&&isfinite(polarPct);
 bool canHold=!motor&&swing.phase==CompassSwing::Idle&&(!isfinite(polarActual)||!isfinite(polarWind)||!isfinite(polarAngle));
 if((complete&&hadPerf&&perfBasis!=polarWaterBasis)||(!complete&&!canHold)){
  for(int i=0;i<4;i++){perf[i].clear();perfFilter[i].clear();}hadPerf=false;
 }
 if(complete){perfBasis=polarWaterBasis;hadPerf=true;perf[0].set(polarActual,now);perf[1].set(polarWind,now);perf[2].set(polarAngle,now);perf[3].set(polarPct,now);}
 if(hadPerf&&(complete||canHold)){
  float values[4];for(int i=0;i<4;i++)values[i]=perfFilter[i].step(perf[i].get(now,DisplayBuffer::FastHold),dt,dampingTenths*.1f,i==2);
  if(isfinite(values[3])){polarActual=values[0];polarWind=values[1];polarAngle=values[2];polarPct=values[3];polarWaterBasis=perfBasis;polarHeld=!complete;if(polarHeld)polarReason="HELD POLAR";}
 }
 static DisplayBuffer::Hold guidance[2];
 if(isfinite(guidanceWind)&&isfinite(guidanceAngle)){guidance[0].set(guidanceWind,now);guidance[1].set(guidanceAngle,now);}
 else if(swing.phase==CompassSwing::Idle&&!motor){
  guidanceWind=guidance[0].get(now,DisplayBuffer::FastHold);guidanceAngle=guidance[1].get(now,DisplayBuffer::FastHold);
  if(isfinite(guidanceWind)&&isfinite(guidanceAngle))windHeld=true;
 }else{guidance[0].clear();guidance[1].clear();}
 // Keep recording, graph history, AIS/anchor and the Wi-Fi stream on real measurements.
 captureDepth(now,depth);
 pollPolar(now,n,tws,twa,s,motor);
 updateV013(now,view,vm,va,vang,vt,vta,vs);
 if(lv_scr_act()==pages[0])show(0,va,displayAwa,windHeld?"HELD WIND":isfinite(va)&&isfinite(vang)?"":"NO WIND DATA");
 if(lv_scr_act()==pages[1])show(1,vt,displayTwa,windHeld?"HELD WIND":why);
 static DisplayBuffer::Filter depthFilter;float rawShown=fresh(view.depth,now)?view.depth.a:NAN;
 // Never damp a shallowing seabed; only smooth recovery toward deeper values.
 if(isfinite(rawShown)&&isfinite(depthFilter.value)&&rawShown<depthFilter.value)depthFilter.value=rawShown;
 float shown=depthFilter.step(rawShown,dt,dampingTenths*.1f);
 depthNotice.update(depthHeld,now);
 if(lv_scr_act()==pages[4])renderDepth(now,vs,shown,depthHeld,depthHeld?uint32_t(now-n.depth.goodAt):0);
 if(lv_scr_act()==pages[10]){auto cs=selectCompassHeading(now,view,vm);auto choice=cs.choice;selectedHeadingHeld=choice.mode.headingUp&&(choice.local?localHeadingHeld:headingHeld);renderFourMetrics(vs,va,swing.phase==CompassSwing::Idle&&choice.mode.headingUp?choice.mode.rotation:NAN,choice.mode.ref==1,choice.local,isfinite(activeAlignment()),selectedHeadingHeld,shown);}
 updateHoldNotice();
 // Keep anchor monitoring running even when another page is displayed.
 if(now-lastAnchor>=1000){lastAnchor=now;anchor_display_update(2,lat,lon,c,s,depth);}
 if(lv_scr_act()==pages[3]){
  lv_label_set_text(aisMode,!isfinite(lat)?"NO GPS POSITION":isfinite(h)?"HEAD UP":"NORTH UP - NO HEADING");
  ais_display_update(3,lat,lon,c,isfinite(s)?s*KNOTS:NAN,h);
 }
aisTick(now,lat,lon,c,isfinite(s)?s*KNOTS:NAN);
uiFrameUs=micros()-frameStart;if(uiFrameUs>uiMaxUs)uiMaxUs=uiFrameUs;
}
