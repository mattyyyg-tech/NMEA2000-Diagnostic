// Five-page personal marine display. Bailey anchor/AIS modules are retained.
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <cmath>
#include <esp_heap_caps.h>
#include "ui.h"
#include "ui_Settings.h"
#include "screen_config_c_api.h"
#include "nmea2000_config.h"
#include "anchor_display.h"
#include "ais_display.h"
#include "Display_ST7701.h"
#include "signalk_config.h"

namespace {
constexpr float RAD=0.017453292519943295f, KNOTS=1.94384449f;
constexpr int C=240, W=480;
struct Sample { float a=NAN,b=NAN,c=NAN; uint32_t at=0; bool valid=false; };
struct Nav { Sample wind,gps,heading,variation,position,depth; };
Nav live;
portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
constexpr int PAGE_COUNT=5;
lv_obj_t* pages[PAGE_COUNT]={};
struct Dial {lv_obj_t* needle=nullptr;lv_obj_t* speed=nullptr;lv_obj_t* note=nullptr;};
Dial dial[2]; lv_obj_t* aisMode=nullptr;
lv_obj_t *controls=nullptr,*wifiSwitch=nullptr,*wifiStatus=nullptr,*brightnessLabel=nullptr;
uint8_t brightness=100; bool brightnessDirty=false; uint32_t brightnessChanged=0;
lv_color_t* face=nullptr; static lv_color_t pointerPixels[28*58];
uint16_t u16(const uint8_t* d){return uint16_t(d[0])|(uint16_t(d[1])<<8);}
uint32_t u32(const uint8_t* d){return uint32_t(d[0])|(uint32_t(d[1])<<8)|(uint32_t(d[2])<<16)|(uint32_t(d[3])<<24);}
bool angleOK(uint16_t v){return v<=62832;}
float wrap(float a){a=fmodf(a,360.0f);return a<0?a+360:a;}
bool fresh(const Sample& s,uint32_t now){return s.valid&&uint32_t(now-s.at)<5000;}
void store(Sample& s,float a,float b,float c,bool valid){s.a=a;s.b=b;s.c=c;s.valid=valid;s.at=millis();}
float mix(float a,float b,float f){return a+(b-a)*f;}
uint8_t ch(float v){return uint8_t(fmaxf(0,fminf(255,v)));}
lv_obj_t* text(lv_obj_t* p,const char* t,const lv_font_t* f,int x,int y,uint32_t col=0xffffff){
 auto l=lv_label_create(p);lv_label_set_text(l,t);lv_obj_set_style_text_font(l,f,0);lv_obj_set_style_text_color(l,lv_color_hex(col),0);lv_obj_update_layout(l);lv_obj_align(l,LV_ALIGN_TOP_LEFT,x-lv_obj_get_width(l)/2,y-lv_obj_get_height(l)/2);lv_obj_add_flag(l,LV_OBJ_FLAG_GESTURE_BUBBLE);return l;
}
void makeFace(){
 face=(lv_color_t*)heap_caps_malloc(W*W*sizeof(lv_color_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(!face)return;
 for(int y=0;y<W;y++)for(int x=0;x<W;x++){
  float dx=x-C,dy=y-C,r=sqrtf(dx*dx+dy*dy),a=atan2f(dx,-dy)/RAD,ab=fabsf(a);
  float rr=3,gg=5,bb=8;
  if(r>232&&r<239){float shine=0.5f+0.5f*cosf((a+40)*RAD);rr=25+100*shine;gg=35+115*shine;bb=45+130*shine;}
  else if(r>226&&r<=232){rr=19;gg=29;bb=40;}
  else if(r>=118&&r<=225){
   float glow=expf(-powf((r-208)/31,2));
   if(ab>35){
    float fade=fminf(1,(ab-35)/120);
    float intensity=glow*(1-0.35f*fade);
    rr=5+intensity*(a<0?mix(240,185,fade):mix(0,185,fade));
    gg=5+intensity*(a>0?mix(220,185,fade):mix(0,185,fade));
    bb=8+intensity*mix(0,200,fade);
   }else if(r<182){
    rr=30;gg=2;bb=3;
    int px=(x+(y/8%2)*4)%8-4,py=y%8-4;
    if(px*px+py*py<=4){rr=235;gg=5;bb=6;}
   }
   if(ab>=34.65f&&ab<=35.35f&&r<=182){rr=245;gg=12;bb=12;}
  } else if(r>113&&r<119){float z=1-fabsf(r-116)/3;rr=10+35*z;gg=25+145*z;bb=32+190*z;}
  if(r>180&&r<203){
    float nearest=roundf(a/10)*10,delta=fabsf(a-nearest);
    bool major=int(fabsf(nearest)+.5f)%30==0;
    if(delta<(major?.75f:.40f)&&r>(major?180:194)){rr=gg=bb=246;}
    if(fabsf(ab-35)<.6f&&r>180){rr=gg=bb=246;}
  }
  face[y*W+x]=lv_color_make(ch(rr),ch(gg),ch(bb));
 }
 for(int y=0;y<58;y++)for(int x=0;x<28;x++){
  bool in=y>=2&&y<=55&&fabsf(x-13.5f)<=(y-2)*13.5f/53;
  pointerPixels[y*28+x]=in?lv_color_hex(0xffe600):LV_COLOR_CHROMA_KEY;
 }
}
void buildDial(int i){
 auto p=pages[i]; if(face){auto c=lv_canvas_create(p);lv_canvas_set_buffer(c,face,W,W,LV_IMG_CF_TRUE_COLOR);lv_obj_set_pos(c,0,0);lv_obj_clear_flag(c,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(c,LV_OBJ_FLAG_GESTURE_BUBBLE);}
 for(int a:{0,30,60,90,120,150,180,210,240,270,300,330}){
  char t[12];snprintf(t,sizeof t,"%d°",a>180?360-a:a);
  text(p,t,&inter_24,C+int(210*sinf(a*RAD)),C-int(210*cosf(a*RAD)));
 }
 text(p,i==0?"APPARENT":"TRUE",&inter_24,C,167);
 text(p,"WIND",&inter_24,C,192);
 dial[i].speed=text(p,"--",&inter_72,C,252);
 text(p,"kn",&inter_24,C,305);
 dial[i].note=text(p,"NO DATA",&inter_16,C,335,0xffbb45);
 auto n=lv_canvas_create(p);dial[i].needle=n;
 lv_canvas_set_buffer(n,pointerPixels,28,58,LV_IMG_CF_TRUE_COLOR_CHROMA_KEYED);
 lv_img_set_pivot(n,14,29);lv_obj_clear_flag(n,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(n,LV_OBJ_FLAG_GESTURE_BUBBLE);lv_obj_add_flag(n,LV_OBJ_FLAG_HIDDEN);
 text(p,i==0?"1 / 5":"2 / 5",&inter_16,240,460,0x91a5bd);
}
void center(lv_obj_t* l,int y){lv_obj_update_layout(l);lv_obj_align(l,LV_ALIGN_TOP_LEFT,C-lv_obj_get_width(l)/2,y-lv_obj_get_height(l)/2);}
void show(int i,float speed,float angle,const char* reason){
 auto& d=dial[i];char b[20];if(isfinite(speed))snprintf(b,sizeof b,"%.1f",speed*KNOTS);else strcpy(b,"--");
 lv_label_set_text(d.speed,b);center(d.speed,252);
 lv_label_set_text(d.note,reason);center(d.note,335);
 if(isfinite(angle)){
  angle=wrap(angle);lv_obj_set_pos(d.needle,C+int(147*sinf(angle*RAD))-14,C-int(147*cosf(angle*RAD))-29);lv_img_set_angle(d.needle,int16_t(lroundf(angle*10))%3600);lv_obj_clear_flag(d.needle,LV_OBJ_FLAG_HIDDEN);
 }else lv_obj_add_flag(d.needle,LV_OBJ_FLAG_HIDDEN);
}
void closeControls(lv_event_t*){lv_obj_add_flag(controls,LV_OBJ_FLAG_HIDDEN);}
void controlGesture(lv_event_t*){auto in=lv_indev_get_act();if(in&&lv_indev_get_gesture_dir(in)==LV_DIR_TOP){lv_indev_wait_release(in);closeControls(nullptr);}}
void wifiChanged(lv_event_t*){
 bool on=lv_obj_has_state(wifiSwitch,LV_STATE_CHECKED);
 if(on){WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(false);}
 else{WiFi.softAPdisconnect(true);WiFi.disconnect(true);WiFi.mode(WIFI_OFF);}
 bool enabled=WiFi.getMode()!=WIFI_OFF;
 if(enabled)lv_obj_add_state(wifiSwitch,LV_STATE_CHECKED);else lv_obj_clear_state(wifiSwitch,LV_STATE_CHECKED);
 lv_label_set_text(wifiStatus,enabled?"ON - radio enabled":"OFF - radio disabled");
}
void brightnessChangedEvent(lv_event_t* e){
 brightness=uint8_t(lv_slider_get_value(lv_event_get_target(e)));
 Set_Backlight(brightness);char b[16];snprintf(b,sizeof b,"%u%%",unsigned(brightness));lv_label_set_text(brightnessLabel,b);center(brightnessLabel,241);
 brightnessDirty=true;brightnessChanged=millis();
}
void buildControls(){
 controls=lv_obj_create(lv_layer_top());lv_obj_set_size(controls,480,480);lv_obj_set_pos(controls,0,0);
 lv_obj_clear_flag(controls,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
 lv_obj_set_style_radius(controls,0,0);lv_obj_set_style_border_width(controls,0,0);lv_obj_set_style_pad_all(controls,0,0);lv_obj_set_style_bg_color(controls,lv_color_hex(0x0b141f),0);lv_obj_set_style_bg_opa(controls,LV_OPA_COVER,0);
 lv_obj_add_event_cb(controls,controlGesture,LV_EVENT_GESTURE,nullptr);
 text(controls,"DISPLAY CONTROLS",&inter_24,240,39);
 text(controls,"Wi-Fi",&inter_24,100,112);
 wifiStatus=text(controls,"OFF - radio disabled",&inter_16,240,158,0xa1b5c9);
 wifiSwitch=lv_switch_create(controls);lv_obj_set_size(wifiSwitch,96,48);lv_obj_set_pos(wifiSwitch,328,88);lv_obj_add_flag(wifiSwitch,LV_OBJ_FLAG_GESTURE_BUBBLE);lv_obj_add_event_cb(wifiSwitch,wifiChanged,LV_EVENT_VALUE_CHANGED,nullptr);
 text(controls,"SCREEN BRIGHTNESS",&inter_24,240,204);
 char b[16];snprintf(b,sizeof b,"%u%%",unsigned(brightness));brightnessLabel=text(controls,b,&inter_24,240,241);
 auto slider=lv_slider_create(controls);lv_obj_set_size(slider,368,18);lv_obj_set_pos(slider,56,284);lv_slider_set_range(slider,5,100);lv_slider_set_value(slider,brightness,LV_ANIM_OFF);lv_obj_add_event_cb(slider,brightnessChangedEvent,LV_EVENT_VALUE_CHANGED,nullptr);lv_obj_add_flag(slider,LV_OBJ_FLAG_GESTURE_BUBBLE);
 text(controls,"DIM",&inter_16,67,322,0xa1b5c9);text(controls,"BRIGHT",&inter_16,405,322,0xa1b5c9);
 auto back=lv_btn_create(controls);lv_obj_set_size(back,360,64);lv_obj_set_pos(back,60,363);lv_obj_add_event_cb(back,closeControls,LV_EVENT_CLICKED,nullptr);lv_obj_add_flag(back,LV_OBJ_FLAG_GESTURE_BUBBLE);
 auto l=lv_label_create(back);lv_label_set_text(l,"RETURN TO INSTRUMENT");lv_obj_set_style_text_font(l,&inter_24,0);lv_obj_center(l);lv_obj_add_flag(l,LV_OBJ_FLAG_GESTURE_BUBBLE);
 text(controls,"Swipe up to close",&inter_16,240,451,0xa1b5c9);
 lv_obj_add_flag(controls,LV_OBJ_FLAG_HIDDEN);
}
// Depth history is stored in raw transducer metres, so changing calibration
// consistently reprojects the entire visible history. No network offset is added.
constexpr int GW=410, GH=104, HIST=1204;
struct DepthPoint {uint32_t at;float raw;};
DepthPoint history[HIST]={};unsigned histNext=0,histCount=0;
uint32_t lastDepthSample=0,lastGraphDraw=0;
int offsetTenths=0,draftOffset=0,historyMinutes=3,draftMinutes=3;
bool offsetSet=false;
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
 lv_obj_set_style_bg_color(depthPanel,lv_color_hex(0x0b141f),0);lv_obj_set_style_bg_opa(depthPanel,LV_OPA_COVER,0);lv_obj_set_style_pad_all(depthPanel,0,0);lv_obj_set_style_border_width(depthPanel,0,0);lv_obj_set_style_radius(depthPanel,0,0);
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
 auto p=pages[4];lv_obj_set_style_bg_color(p,lv_color_hex(0x050d16),0);
 lv_obj_set_style_border_color(p,lv_color_hex(0x00cfe8),0);lv_obj_set_style_border_width(p,2,0);lv_obj_set_style_border_post(p,true,0);lv_obj_set_style_radius(p,8,0);
 text(p,"SPEED OVER GROUND",&inter_24,240,25);
 sogValue=text(p,"--",&inter_72,240,91);
 text(p,"GPS / kn",&inter_16,240,139,0xa1b5c9);
 speedBar=lv_bar_create(p);lv_obj_set_size(speedBar,400,14);lv_obj_set_pos(speedBar,40,169);lv_bar_set_range(speedBar,0,120);lv_bar_set_value(speedBar,0,LV_ANIM_OFF);lv_obj_set_style_bg_color(speedBar,lv_color_hex(0x153448),LV_PART_MAIN);lv_obj_set_style_bg_color(speedBar,lv_color_hex(0x00d7f0),LV_PART_INDICATOR);lv_obj_clear_flag(speedBar,LV_OBJ_FLAG_CLICKABLE);
 for(int i=0;i<=6;i++){char b[8];snprintf(b,sizeof b,"%d",i*2);text(p,b,&inter_16,40+i*400/6,154,0xabc4d5);}
 auto div=lv_obj_create(p);lv_obj_set_pos(div,4,200);lv_obj_set_size(div,472,2);lv_obj_set_style_bg_color(div,lv_color_hex(0x00cfe8),0);lv_obj_set_style_border_width(div,0,0);lv_obj_clear_flag(div,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
 text(p,"DEPTH BELOW KEEL",&inter_24,240,223);
 depthValue=text(p,"--",&inter_72,240,282);
 depthInfo=text(p,"SET KEEL OFFSET",&inter_16,240,327,0xa1b5c9);
 graphPixels=(lv_color_t*)heap_caps_malloc(GW*GH*sizeof(lv_color_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(graphPixels){graph=lv_canvas_create(p);lv_canvas_set_buffer(graph,graphPixels,GW,GH,LV_IMG_CF_TRUE_COLOR);lv_obj_set_pos(graph,60,339);lv_canvas_fill_bg(graph,lv_color_hex(0x071722),LV_OPA_COVER);lv_obj_clear_flag(graph,LV_OBJ_FLAG_CLICKABLE);}
 for(int i=0;i<4;i++)axis[i]=text(p,"--",&inter_16,29,344+i*33,0xabc4d5);
 graphInfo=text(p,"3 min | Auto range",&inter_16,240,450,0xa1b5c9);
 auto b=depthButton(p,"^  DEPTH SETTINGS",36,461,408,18,openDepth);lv_obj_set_height(b,18);
 // Use a compact text label rather than a clipped 24px button at the edge.
 auto l=lv_obj_get_child(b,0);lv_obj_set_style_text_font(l,&inter_16,0);lv_obj_center(l);
}
void captureDepth(uint32_t now,float raw){
 if(histCount&&uint32_t(now-lastDepthSample)<500)return;
 lastDepthSample=now;history[histNext]={now,raw};histNext=(histNext+1)%HIST;if(histCount<HIST)histCount++;
}
void renderDepth(uint32_t now,float sog,float raw){
 char b[72];
 if(isfinite(sog))snprintf(b,sizeof b,"%.1f",sog*KNOTS);else strcpy(b,"--");lv_label_set_text(sogValue,b);center(sogValue,91);
 lv_bar_set_value(speedBar,isfinite(sog)?int(fminf(120,sog*KNOTS*10)):0,LV_ANIM_OFF);
 float offset=offsetTenths*.1f,clearance=isfinite(raw)&&offsetSet?raw+offset:NAN;
 if(isfinite(clearance))snprintf(b,sizeof b,"%.1f m",clearance);else strcpy(b,"--");
 lv_label_set_text(depthValue,b);center(depthValue,282);
 lv_obj_set_style_text_color(depthValue,lv_color_hex(isfinite(clearance)&&clearance<=1?0xff3838:0xffffff),0);
 if(!offsetSet)snprintf(b,sizeof b,"SET KEEL OFFSET | Raw %.1f m",raw);
 else if(!isfinite(raw))snprintf(b,sizeof b,"NO DEPTH / OUT OF RANGE");
 else snprintf(b,sizeof b,"Raw %.1f m | Offset %+.1f m",raw,offset);
 lv_label_set_text(depthInfo,b);center(depthInfo,327);
 if(uint32_t(now-lastGraphDraw)<500&&lastGraphDraw)return;lastGraphDraw=now;
 uint32_t span=uint32_t(historyMinutes)*60000u;
 float bins[GW];for(int x=0;x<GW;x++)bins[x]=NAN;
 float deepest=isfinite(clearance)?fmaxf(0,clearance):0;
 if(offsetSet)for(unsigned k=0;k<histCount;k++){
  auto q=history[(histNext+HIST-1-k)%HIST];uint32_t age=now-q.at;if(age>span)break;if(!isfinite(q.raw))continue;
  float z=q.raw+offset;deepest=fmaxf(deepest,z);
  int x=GW-1-int(uint64_t(age)*(GW-1)/span);
  if(!isfinite(bins[x])||z<bins[x])bins[x]=z; // retain the shallowest reading in each pixel bucket
 }
 // Join adjacent valid 500ms samples across pixels; never bridge a gap
 // wider than one second of history. This avoids fabricating lost depth data.
 int previous=-1;int maxGap=int(1000u*(GW-1)/span)+1;
 for(int x=0;x<GW;x++)if(isfinite(bins[x])){if(previous>=0&&x-previous<=maxGap){float z0=bins[previous],z1=bins[x];for(int k=previous+1;k<x;k++)bins[k]=z0+(z1-z0)*float(k-previous)/float(x-previous);}previous=x;}
 // Strict next 5m boundary; keep the whole visible history in range.
 float scale=fmaxf(10,5*(floorf(deepest/5)+1));
 for(int i=0;i<4;i++){snprintf(b,sizeof b,"%.1f",scale*i/3);lv_label_set_text(axis[i],b);}
 snprintf(b,sizeof b,"%d min | 0-%.0f m AUTO",historyMinutes,scale);lv_label_set_text(graphInfo,b);center(graphInfo,450);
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
void gesture(lv_event_t* e){
 auto in=lv_indev_get_act();if(!in)return;
 auto dir=lv_indev_get_gesture_dir(in);if(dir==LV_DIR_BOTTOM&&controls){lv_indev_wait_release(in);lv_obj_clear_flag(controls,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(controls);return;}if(dir==LV_DIR_TOP&&lv_scr_act()==pages[4]){lv_indev_wait_release(in);openDepth(nullptr);return;}if(dir!=LV_DIR_LEFT&&dir!=LV_DIR_RIGHT)return;
 int i=0;while(i<PAGE_COUNT-1&&pages[i]!=lv_scr_act())i++;
 int n=(i+(dir==LV_DIR_LEFT?1:PAGE_COUNT-1))%PAGE_COUNT;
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
// The Bailey library supplies fully reassembled PGNs to this receive hook.
// A single snapshot protects paired angles/speeds and timestamps across cores.
void instrument_receive(uint32_t p,const uint8_t* b,int len){
 portENTER_CRITICAL(&mux);
 if(p==130306&&len>=6&&(b[5]&7)==2){auto w=u16(b+1),a=u16(b+3);store(live.wind,w*.01f,a*.0001f/RAD,0,w<65534&&angleOK(a));}
 else if(p==127250&&len>=8){auto h=u16(b+1);int16_t v=int16_t(u16(b+5));unsigned ref=b[7]&3;store(live.heading,h*.0001f/RAD,ref,v<32766? v*.0001f/RAD:NAN,angleOK(h)&&ref<=1);}
 else if(p==127258&&len>=6){int16_t v=int16_t(u16(b+4));store(live.variation,v*.0001f/RAD,0,0,v<32766);}
 else if(p==129026&&len>=6){auto c=u16(b+2),s=u16(b+4);store(live.gps,angleOK(c)?c*.0001f/RAD:NAN,s*.01f,b[1]&3,s<65534);}
 else if(p==129025&&len>=8){double lat=int32_t(u32(b))*1e-7,lon=int32_t(u32(b+4))*1e-7;store(live.position,lat,lon,0,fabs(lat)<=90&&fabs(lon)<=180);}
 else if(p==128267&&len>=5){auto d=u32(b+1);store(live.depth,d*.01f,0,0,d<0xfffffffeu);}
 portEXIT_CRITICAL(&mux);
}
bool save_instrument_range(int s){Preferences p;if(!p.begin("windradar",false))return false;bool ok=p.putUChar("range",screen_configs[s].graph_time_range)==1;p.end();return ok;}
void instrument_begin(){
 WiFi.persistent(false);WiFi.softAPdisconnect(true);WiFi.disconnect(true);WiFi.mode(WIFI_OFF);
 {Preferences p;if(p.begin("winddisplay",true)){brightness=p.getUChar("brightness",100);p.end();}if(brightness<5||brightness>100)brightness=100;}Set_Backlight(brightness);buzzer_mode=1;
 for(int i=0;i<PAGE_COUNT;i++){pages[i]=lv_obj_create(NULL);lv_obj_clear_flag(pages[i],LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);lv_obj_add_flag(pages[i],LV_OBJ_FLAG_CLICKABLE);lv_obj_set_style_bg_color(pages[i],lv_color_black(),0);lv_obj_set_style_bg_opa(pages[i],LV_OPA_COVER,0);lv_obj_set_style_pad_all(pages[i],0,0);lv_obj_add_event_cb(pages[i],gesture,LV_EVENT_GESTURE,nullptr);}
 ui_Screen1=pages[0];ui_Screen2=pages[1];ui_Screen3=pages[2];ui_Screen4=pages[3];
 screen_configs[2].display_type=DISPLAY_TYPE_ANCHOR;screen_configs[3].display_type=DISPLAY_TYPE_AIS;
 screen_configs[3].graph_time_range=AIS_RANGE_2NM;{Preferences p;if(p.begin("windradar",true)){uint8_t r=p.getUChar("range",AIS_RANGE_2NM);if(r<=AIS_RANGE_20NM)screen_configs[3].graph_time_range=r;p.end();}}strcpy(screen_configs[3].number_bg_color,"#001020");
 makeFace();buildDial(0);buildDial(1);
 anchor_display_create(2);ais_display_create(3);
 aisMode=text(pages[3],"NORTH UP - NO HEADING",&inter_16,240,12,0xffbb45);
 {Preferences p;if(p.begin("keeldepth",true)){uint32_t k=p.getUInt("config",0);p.end();int m=(k>>8)&255,o=int(k&255)-100;if((k&0xffff0000u)==0x4b440000u&&o>=-100&&o<=100&&(m==1||m==2||m==3||m==10)){offsetTenths=o;historyMinutes=m;offsetSet=true;}}}
 buildSpeedDepth();
 for(auto p:pages)bubble(p);
 buildControls();buildDepthPanel();
 lv_scr_load(pages[0]);enable_nmea2000();
}
void instrument_poll(){
 ais_display_poll();
 static uint32_t last=0,lastAnchor=0;
 uint32_t now=millis();if(brightnessDirty&&now-brightnessChanged>=1200){Preferences p;if(p.begin("winddisplay",false)){p.putUChar("brightness",brightness);p.end();}brightnessDirty=false;}if(now-last<150)return;last=now;
 Nav n;portENTER_CRITICAL(&mux);n=live;portEXIT_CRITICAL(&mux);
 float h=trueHeading(n,now),c=trueCog(n,now),s=fresh(n.gps,now)?n.gps.b:NAN;
 bool wind=fresh(n.wind,now);float aws=wind?n.wind.a:NAN,awa=wind?n.wind.b:NAN;
 float tws=NAN,twa=NAN;const char* why="";
 if(!wind)why="NO WIND";
 else if(!isfinite(h))why="NO HEADING";
 else if(!isfinite(s)||(!isfinite(c)&&s>=.05f))why="NO GPS COURSE";
 else {
  float gx=s>=.05f?s*cosf(c*RAD):0,gy=s>=.05f?s*sinf(c*RAD):0;
  float x=aws*cosf((h+awa)*RAD)-gx,y=aws*sinf((h+awa)*RAD)-gy;
  tws=hypotf(x,y);if(tws>=.01f)twa=wrap(atan2f(y,x)/RAD-h);
 }
 if(lv_scr_act()==pages[0])show(0,aws,awa,wind?"":"NO WIND");
 if(lv_scr_act()==pages[1])show(1,tws,twa,why);
 float lat=fresh(n.position,now)?n.position.a:NAN,lon=fresh(n.position,now)?n.position.b:NAN;
 float depth=fresh(n.depth,now)?n.depth.a:NAN;
 captureDepth(now,depth);if(lv_scr_act()==pages[4])renderDepth(now,s,depth);
 // Keep anchor monitoring running even when another page is displayed.
 if(now-lastAnchor>=1000){lastAnchor=now;anchor_display_update(2,lat,lon,c,s,depth);}
 if(lv_scr_act()==pages[3]){
  lv_label_set_text(aisMode,!isfinite(lat)?"NO GPS POSITION":isfinite(h)?"HEAD UP":"NORTH UP - NO HEADING");
  ais_display_update(3,lat,lon,c,isfinite(s)?s*KNOTS:NAN,h);
 }
}
