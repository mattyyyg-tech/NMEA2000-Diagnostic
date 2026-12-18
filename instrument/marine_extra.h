// V0.31: optional local sensor PGNs; never transmit autopilot commands.
// ST 9-DoF prototype; +Y forward, +X starboard, +Z up subject to bench verification.
Adafruit_BME280 env;
int temperatureOffsetTenths=FactoryDefaults::temperatureOffsetTenths;float rawTemperature=NAN;
bool sensorTxEnabled=false,weatherOutside=false;
// Weather display only: factory Melbourne standard UTC+10 with automatic DST.
int timeZoneBase=600;bool timeZoneVicDst=true;
void loadTimeZoneSettings(){Preferences p;if(p.begin("timeZone35",true)){uint32_t v=p.getUInt("config",0);p.end();int offset=int(v&2047)-720;if((v&0xffff0000u)==0x35000000u&&offset>=-720&&offset<=840&&offset%15==0){timeZoneBase=offset;timeZoneVicDst=offset==600&&(v&2048u);}}}
portMUX_TYPE sensorMux=portMUX_INITIALIZER_UNLOCKED;
SensorTx::Sample sensorSnapshot={};
bool imuOK=false,envOK=false;float imuHeading=NAN,heel=NAN,pitch=NAN,rot=NAN,pressure=NAN,temp=NAN,humidity=NAN;
uint32_t imuStamp=0,gyroStamp=0,envStamp=0,lastEnv=0;uint8_t imuQuality=0;
bool imuSeen=false,gyroSeen=false,envSeen=false;
CompassSwing swing;
lv_obj_t *calPage=nullptr,*calButton=nullptr,*calStatus=nullptr,*calProgress=nullptr,*calEta=nullptr,*calAction=nullptr;
lv_obj_t *headingLabel=nullptr,*heelLabel=nullptr,*awsLabel=nullptr,*twsLabel=nullptr,*headingNote=nullptr;
lv_obj_t *roseLabels[2][12]={},*roseTicks[2][72]={},*marks[2][3]={},*redDots[8][13]={};
lv_obj_t *calHeading=nullptr,*weatherP=nullptr,*weatherT=nullptr,*weatherH=nullptr,*weatherD=nullptr,*weatherChart=nullptr,*weatherSourceLabel=nullptr,*solarRise=nullptr,*solarSet=nullptr,*solarZone=nullptr,*moonCanvas=nullptr,*moonName=nullptr,*moonIllum=nullptr;
constexpr int MoonSize=50;static lv_color_t moonPixels[MoonSize*MoonSize];
lv_chart_series_t *pressureSeries=nullptr;
lv_coord_t* pressureHistory=nullptr;lv_obj_t *diagLabel=nullptr;
lv_obj_t* diagRows[7]={};lv_obj_t* imuDiag=nullptr,*attDiag=nullptr,*windDiag=nullptr;lv_obj_t *heelBall=nullptr,*heelMarks[19]={};lv_obj_t* heelTrack=nullptr;lv_point_t heelTrackPts[91];lv_obj_t* roseLine[2][72]={};lv_point_t rosePts[2][72][2];lv_obj_t* compassArrow[2]={};lv_point_t compassArrowPts[2][4];
uint32_t pressureLog=0;float displayAwa=NAN,displayTwa=NAN,displayHeel=NAN;uint32_t lastSmooth=0;
float magneticHeading(const Nav& n,uint32_t now);
struct Axis3{float x,y,z;};
Axis3 forwardAxis(){auto a=DisplayBuffer::mounting(mountYaw).forward;return {a.x,a.y,a.z};}
Axis3 upAxis(){auto a=DisplayBuffer::mounting(mountYaw).up;return {a.x,a.y,a.z};}
Axis3 crossAxis(Axis3 a,Axis3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
Axis3 rotateAxis(Axis3 a,float x,float y,float z,float w){return {(1-2*(y*y+z*z))*a.x+2*(x*y-z*w)*a.y+2*(x*z+y*w)*a.z,2*(x*y+z*w)*a.x+(1-2*(x*x+z*z))*a.y+2*(y*z-x*w)*a.z,2*(x*z-y*w)*a.x+2*(y*z+x*w)*a.y+(1-2*(x*x+y*y))*a.z};}

float variation(const Nav& n,uint32_t now){if(fresh(n.variation,now))return n.variation.a;if(fresh(n.heading,now)&&isfinite(n.heading.c))return n.heading.c;return NAN;}
float magneticHeading(const Nav& n,uint32_t now){if(!fresh(n.heading,now))return NAN;if(n.heading.b==1)return n.heading.a;float v=variation(n,now);return n.heading.b==0&&isfinite(v)?wrap(n.heading.a-v):NAN;}
bool localHeadingValid(uint32_t now){return imuSeen&&now-imuStamp<350&&imuQuality>0&&isfinite(imuHeading);}
bool probe(uint8_t a){Wire.beginTransmission(a);return Wire.endTransmission()==0;}
// Adafruit 4517: LSM6DSOX + LIS3MDL, shared Wire, no additional libraries.
// Bring-up only: gravity-vector gyro/accel fusion; raw magnetic data for calibration.
// Never provide uncalibrated local magnetic heading to navigation or steering.
namespace STBringup {
uint8_t ag=0,mg=0; bool gravityValid=false; Axis3 gravity={0,0,1};
uint32_t lastSample=0,lastPrint=0,magStamp=0,readErrors=0;
Axis3 magRaw={0,0,0};
bool readReg(uint8_t addr,uint8_t reg,uint8_t* data,uint8_t len){
 Wire.beginTransmission(addr);Wire.write(reg);
 if(Wire.endTransmission(false)!=0)return false;
 if(Wire.requestFrom(addr,len)!=len){while(Wire.available())Wire.read();return false;}
 for(uint8_t i=0;i<len;i++)data[i]=Wire.read();return true;
}
bool writeReg(uint8_t addr,uint8_t reg,uint8_t value){
 Wire.beginTransmission(addr);Wire.write(reg);Wire.write(value);return Wire.endTransmission()==0;
}
uint8_t findChip(uint8_t a,uint8_t b,uint8_t id){
 uint8_t got=0; if(readReg(a,0x0f,&got,1)&&got==id)return a;
 if(readReg(b,0x0f,&got,1)&&got==id)return b;return 0;
}
int16_t raw(const uint8_t* b){return int16_t(uint16_t(b[0])|(uint16_t(b[1])<<8));}
float dot(Axis3 a,Axis3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
float length(Axis3 a){return sqrtf(dot(a,a));}
Axis3 scale(Axis3 a,float k){return {a.x*k,a.y*k,a.z*k};}
Axis3 add(Axis3 a,Axis3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
bool begin(){
 ag=findChip(0x6a,0x6b,0x6c);mg=findChip(0x1c,0x1e,0x3d);
 gravityValid=false;lastSample=0;magStamp=0;
 if(!ag||!mg)return false;
 // 104 Hz, +/-2 g, +/-250 dps, block data update and auto-increment.
 if(!writeReg(ag,0x12,0x44)||!writeReg(ag,0x10,0x40)||!writeReg(ag,0x11,0x40))return false;
 // +/-4 gauss, 80 Hz, high performance XY/Z, BDU, continuous conversion.
 return writeReg(mg,0x20,0x7c)&&writeReg(mg,0x21,0x00)&&writeReg(mg,0x23,0x0c)&&writeReg(mg,0x24,0x40)&&writeReg(mg,0x22,0x00);
}
void accelReadFailed(uint32_t now){++readErrors;if(!imuStamp||uint32_t(now-imuStamp)>=350){imuSeen=false;gravityValid=false;}if(!gyroStamp||uint32_t(now-gyroStamp)>=350)gyroSeen=false;}
void poll(uint32_t now){
 uint8_t status=0,b[12];
 if(!readReg(ag,0x1e,&status,1)){accelReadFailed(now);return;}
 if((status&3)==3){
  if(!readReg(ag,0x22,b,12)){accelReadFailed(now);return;}
  const float dps=0.00875f, acc=0.000061f;
  Axis3 g={raw(b)*dps,raw(b+2)*dps,raw(b+4)*dps};
  Axis3 a={raw(b+6)*acc,raw(b+8)*acc,raw(b+10)*acc};
  float norm=length(a),dt=(now-lastSample)*0.001f;lastSample=now;
  bool accOK=isfinite(norm)&&norm>0.85f&&norm<1.15f;
  if(dt<=0||dt>0.15f)gravityValid=false;
  if(!gravityValid&&accOK){gravity=scale(a,1/norm);gravityValid=true;}
  else if(gravityValid){
   Axis3 predicted=add(gravity,scale(crossAxis(g,gravity),-dt*RAD));
   if(accOK){float k=dt/(0.8f+dt);predicted=add(scale(predicted,1-k),scale(a,k/norm));}
   float n=length(predicted);if(n>0.01f&&isfinite(n))gravity=scale(predicted,1/n);else gravityValid=false;
  }
  Axis3 f=forwardAxis(),u=upAxis(),rt=crossAxis(f,u);
  rot=-dot(g,u);gyroSeen=isfinite(rot);gyroStamp=now;
  if(gravityValid){
   pitch=asinf(fmaxf(-1,fminf(1,dot(f,gravity))))/RAD;
   heel=atan2f(-dot(rt,gravity),dot(u,gravity))/RAD;
   imuSeen=isfinite(pitch)&&isfinite(heel);imuStamp=now;
  }else imuSeen=false;
 }
 if(readReg(mg,0x27,&status,1)&&(status&8)&&readReg(mg,0x28|0x80,b,6)){
  const float ut=100.0f/6842.0f;
  magRaw={raw(b)*ut,raw(b+2)*ut,raw(b+4)*ut};magStamp=now;
 }
 if(now-lastPrint>=1000){lastPrint=now;
  Serial.printf("ST IMU: heel %.2f pitch %.2f rot %.2f MAG uT %.2f %.2f %.2f age %lu ms (UNCALIBRATED)\n",heel,pitch,rot,magRaw.x,magRaw.y,magRaw.z,(unsigned long)(now-magStamp));
 }
 // No local heading until sensor axis mapping and hard/soft iron calibration verified.
 imuHeading=NAN;imuQuality=0;
}
}

uint32_t imuInitAt=0,lastImuPoll=0,imuMaxGap=0;
bool imuInitPending=false;
void initSensors(){
 // Existing Bailey I2C_Init already opened Wire on GPIO15/7. Do not call Wire.begin again.
 // No INT/RST pin is assigned until hardware availability is established.
 Wire.setClock(100000);
 Wire.setTimeOut(25);
 envOK=probe(0x77)?env.begin(0x77,&Wire):probe(0x76)?env.begin(0x76,&Wire):false;
 imuInitAt=millis();imuInitPending=true;
}
void tryInitImu(){
 if(!imuInitPending||millis()-imuInitAt<2000)return;
 imuInitPending=false;
 if(!digitalRead(7)||!digitalRead(15)){Serial.println("IMU skipped: I2C line held low");return;}
 imuOK=STBringup::begin();
 Serial.printf("ST IMU init: %s (AG 0x%02x MAG 0x%02x)\n",imuOK?"OK":"failed",STBringup::ag,STBringup::mg);
}
void pollSensors(){
 tryInitImu();
 if(imuOK&&millis()-lastImuPoll>=20){
  uint32_t t=millis();if(lastImuPoll&&uint32_t(t-lastImuPoll)>imuMaxGap)imuMaxGap=uint32_t(t-lastImuPoll);lastImuPoll=t;
  STBringup::poll(lastImuPoll);
 }
 uint32_t now=millis();if(envOK&&now-lastEnv>=1000){lastEnv=now;rawTemperature=env.readTemperature();temp=SensorTx::temperature(rawTemperature,temperatureOffsetTenths);humidity=env.readHumidity();pressure=env.readPressure()/100;envSeen=isfinite(temp)&&isfinite(humidity)&&isfinite(pressure)&&temp>=-40&&temp<=85&&humidity>=0&&humidity<=100&&pressure>=300&&pressure<=1100;envStamp=now;}
}

// Experimental magnetic heading for main display only; not a calibrated navigation source.
#include "STHeading.h"
lv_obj_t *alignPanel=nullptr,*alignRefLabel=nullptr,*alignLiveLabel=nullptr,*alignOffsetLabel=nullptr,*alignStatus=nullptr;
int alignRef=0;float alignOffset=NAN;int alignMount=-1;
void loadCompassAlignment(){
 alignOffset=NAN;alignMount=mountYaw;Preferences p;
 if(p.begin("stcompass",true)){uint32_t v=p.getUInt("align",0);p.end();alignOffset=STHeading::offset(v,unsigned(mountYaw));}
}
float activeAlignment(){return alignMount==mountYaw?alignOffset:NAN;}
float experimentalMag(uint32_t now){
 using namespace STBringup;
 if(!imuOK||!gravityValid||!imuSeen||!STHeading::fresh(now,imuStamp)||!STHeading::fresh(now,magStamp))return NAN;
 // Axis mapping is provisional until physical rotation/tilt checks.
 return STHeading::heading(magRaw,gravity,forwardAxis());
}
float displayIMUHeading(uint32_t now){return STHeading::aligned(experimentalMag(now),activeAlignment());}
DisplayBuffer::Hold localHeadingHold,localHeelHold;
DisplayBuffer::Filter localHeadingFilter,localHeelFilter;
float viewLocalHeading=NAN;bool localHeadingHeld=false;
bool displayingNetworkHeel=false;
void updateLocalView(uint32_t now,float dt,const Nav& n){
 static int previousMount=-1;static float previousAlignment=NAN;
 float offset=activeAlignment();
 if(previousMount!=mountYaw||isfinite(previousAlignment)!=isfinite(offset)||(isfinite(offset)&&offset!=previousAlignment)){
  localHeadingHold.clear();localHeelHold.clear();localHeadingFilter.clear();localHeelFilter.clear();previousMount=mountYaw;previousAlignment=offset;
 }
 float raw=displayIMUHeading(now);localHeadingHold.set(raw,now);
 float rh=imuSeen&&uint32_t(now-imuStamp)<350?heel:NAN;bool net=!isfinite(rh)&&fresh(n.attitude,now)&&isfinite(n.attitude.a);if(net)rh=n.attitude.a;if(net!=displayingNetworkHeel&&isfinite(rh)){localHeelHold.clear();localHeelFilter.clear();displayingNetworkHeel=net;}localHeelHold.set(rh,now);
 viewLocalHeading=localHeadingFilter.step(localHeadingHold.get(now,DisplayBuffer::FastHold),dt,dampingTenths*.1f,true);
 displayHeel=localHeelFilter.step(localHeelHold.get(now,DisplayBuffer::FastHold),dt,dampingTenths*.1f);
 localHeadingHeld=!isfinite(raw)&&isfinite(viewLocalHeading);
 heelHeld=!isfinite(rh)&&isfinite(displayHeel);if(localHeadingHeld||heelHeld)displayHeld=true;
}
void loadSensorSettings(){
 Preferences p;if(p.begin("sensortx31",true)){uint32_t v=p.getUInt("config",0);p.end();if((v&0xffff0000u)==0x31000000u&&(v&511u)<=300u){temperatureOffsetTenths=int(v&511u)-150;sensorTxEnabled=v&512u;weatherOutside=v&1024u;}}
}
void updateSensorSnapshot(){
 uint32_t now=millis();SensorTx::Sample s={};s.enabled=sensorTxEnabled;s.outside=weatherOutside;
 s.heading=isfinite(activeAlignment())?displayIMUHeading(now):NAN;s.headingAt=isfinite(s.heading)?STBringup::magStamp:0;s.attAt=imuSeen?imuStamp:0;s.rotAt=gyroSeen?gyroStamp:0;s.envAt=envStamp;
 s.pitch=pitch;s.heel=heel;s.rot=rot;s.temp=temp;s.rh=humidity;s.pressure=pressure;
 if(swing.phase!=CompassSwing::Idle){s.headingAt=s.attAt=s.rotAt=0;}
 portENTER_CRITICAL(&sensorMux);sensorSnapshot=s;portEXIT_CRITICAL(&sensorMux);
}
lv_obj_t *sensorPanel=nullptr,*sensorValue=nullptr,*sensorPreview=nullptr,*sensorSwitch=nullptr,*sensorSource=nullptr,*sensorStatus=nullptr,*weatherTxLabel=nullptr;
int draftTemp=0;
void refreshSensorSettings(){
 char b[64];snprintf(b,sizeof b,"OFFSET %+.1f C",draftTemp/10.0);lv_label_set_text(sensorValue,b);center(sensorValue,94);
 if(isfinite(rawTemperature)&&envStamp&&millis()-envStamp<5000)snprintf(b,sizeof b,"RAW %.1f / CORRECTED %.1f C",rawTemperature,SensorTx::temperature(rawTemperature,draftTemp));else strcpy(b,"NO FRESH LOCAL TEMPERATURE");
 lv_label_set_text(sensorPreview,b);center(sensorPreview,126);
 uint32_t sent=0,failed=0;marine_weather_tx_stats(sent,failed);snprintf(b,sizeof b,"WEATHER TX: %lu OK / %lu FAIL",(unsigned long)sent,(unsigned long)failed);lv_label_set_text(weatherTxLabel,b);center(weatherTxLabel,360);
}
void adjustSensorTemp(lv_event_t* e){draftTemp=SensorTx::clampOffset(draftTemp+int(intptr_t(lv_event_get_user_data(e))));refreshSensorSettings();}
void closeSensorSettings(lv_event_t*){lv_obj_add_flag(sensorPanel,LV_OBJ_FLAG_HIDDEN);}
void saveSensorSettings(lv_event_t*){
 bool enabled=lv_obj_has_state(sensorSwitch,LV_STATE_CHECKED),outside=lv_dropdown_get_selected(sensorSource)==1;
 uint32_t v=0x31000000u|uint32_t(draftTemp+150)|(enabled?512u:0u)|(outside?1024u:0u);
 Preferences p;bool ok=false;if(p.begin("sensortx31",false)){ok=p.putUInt("config",v)==sizeof(uint32_t);p.end();}
 if(ok){temperatureOffsetTenths=draftTemp;sensorTxEnabled=enabled;weatherOutside=outside;if(!gatewayClient()){temp=SensorTx::temperature(rawTemperature,temperatureOffsetTenths);updateSensorSnapshot();}}
 lv_label_set_text(sensorStatus,ok?(enabled?"SAVED - TX ENABLED":"SAVED - TX OFF"):"SAVE FAILED");center(sensorStatus,385);refreshSensorSettings();
}
void openSensorSettings(lv_event_t*){
 if(!sensorPanel){
  sensorPanel=lv_obj_create(lv_layer_top());lv_obj_set_size(sensorPanel,480,480);lv_obj_set_pos(sensorPanel,0,0);lv_obj_clear_flag(sensorPanel,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_style_bg_color(sensorPanel,lv_color_hex(AndroidPalette::settings),0);lv_obj_set_style_bg_opa(sensorPanel,LV_OPA_COVER,0);lv_obj_set_style_pad_all(sensorPanel,0,0);lv_obj_set_style_border_width(sensorPanel,0,0);lv_obj_set_style_radius(sensorPanel,0,0);
  text(sensorPanel,"SENSORS / NMEA 2000",&inter_24,240,25);text(sensorPanel,"AIR TEMPERATURE CORRECTION",&inter_16,240,57);
  sensorValue=text(sensorPanel,"",&inter_24,240,94);sensorPreview=text(sensorPanel,"",&inter_16,240,126);
  depthButton(sensorPanel,"-1.0",12,151,110,53,adjustSensorTemp,(void*)intptr_t(-10));depthButton(sensorPanel,"-0.1",128,151,110,53,adjustSensorTemp,(void*)intptr_t(-1));depthButton(sensorPanel,"+0.1",244,151,110,53,adjustSensorTemp,(void*)intptr_t(1));depthButton(sensorPanel,"+1.0",360,151,108,53,adjustSensorTemp,(void*)intptr_t(10));
  text(sensorPanel,"AIR SENSOR LOCATION",&inter_16,110,242);sensorSource=lv_dropdown_create(sensorPanel);lv_dropdown_set_options(sensorSource,"INSIDE\nOUTSIDE");lv_obj_set_size(sensorSource,190,43);lv_obj_set_pos(sensorSource,275,221);
  text(sensorPanel,"BROADCAST SENSOR DATA",&inter_16,150,300);sensorSwitch=lv_switch_create(sensorPanel);lv_obj_set_size(sensorSwitch,82,38);lv_obj_set_pos(sensorSwitch,372,281);
  text(sensorPanel,"VERIFY COMPASS BEFORE ENABLING",&inter_16,240,337,0xffbb45);weatherTxLabel=text(sensorPanel,"WEATHER TX: 0 OK / 0 FAIL",&inter_16,240,360);
  sensorStatus=text(sensorPanel,"",&inter_16,240,385);
  depthButton(sensorPanel,"SAVE",12,411,220,55,saveSensorSettings);depthButton(sensorPanel,"BACK",248,411,220,55,closeSensorSettings);
 }
 draftTemp=temperatureOffsetTenths;lv_dropdown_set_selected(sensorSource,weatherOutside?1:0);if(sensorTxEnabled)lv_obj_add_state(sensorSwitch,LV_STATE_CHECKED);else lv_obj_clear_state(sensorSwitch,LV_STATE_CHECKED);
 lv_obj_clear_flag(sensorPanel,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(sensorPanel);lv_label_set_text(sensorStatus,gatewayClient()?"SET ON WIRED MASTER":"");refreshSensorSettings();
}
void refreshAlign(){
 if(!alignPanel||lv_obj_has_flag(alignPanel,LV_OBJ_FLAG_HIDDEN))return;
 float raw=experimentalMag(millis());
 char b[64];snprintf(b,sizeof b,"%03d° M",alignRef);lv_label_set_text(alignRefLabel,b);center(alignRefLabel,92);
 if(isfinite(raw))snprintf(b,sizeof b,"RAW %03d° / MATCH %03d°",int(lroundf(raw))%360,int(lroundf(wrap(raw+(isfinite(alignOffset)?alignOffset:0))))%360);
 else strcpy(b,"IMU HEADING UNAVAILABLE");
 lv_label_set_text(alignLiveLabel,b);center(alignLiveLabel,240);
 if(isfinite(alignOffset))snprintf(b,sizeof b,"SAVED OFFSET %+.1f°",alignOffset);else strcpy(b,"NO ALIGNMENT SAVED");
 lv_label_set_text(alignOffsetLabel,b);center(alignOffsetLabel,270);
}
void alignAdjust(lv_event_t* e){alignRef=(alignRef+360+int(intptr_t(lv_event_get_user_data(e))))%360;refreshAlign();}
void closeAlign(lv_event_t*){if(alignPanel)lv_obj_add_flag(alignPanel,LV_OBJ_FLAG_HIDDEN);}
void saveAlign(lv_event_t*){
 uint32_t now=millis();float raw=experimentalMag(now);
 if(!isfinite(raw)||!gyroSeen||now-gyroStamp>=350||!isfinite(rot)||fabsf(rot)>3){lv_label_set_text(alignStatus,"HOLD BOAT STEADY / CHECK SENSOR");center(alignStatus,342);return;}
 float offset=remainderf(alignRef-raw,360);
 int q=int(lroundf(offset*10))+1800;
 uint32_t packed=0x29000000u|(uint32_t(mountYaw)<<16)|uint32_t(q);
 Preferences p;bool ok=false;
 if(p.begin("stcompass",false)){ok=p.putUInt("align",packed)==sizeof(uint32_t);p.end();}
 if(ok){alignOffset=(q-1800)*0.1f;alignMount=mountYaw;}
 lv_label_set_text(alignStatus,ok?"SAVED - DISPLAY ALIGNED":"SAVE FAILED");center(alignStatus,342);refreshAlign();
}
void resetAlign(lv_event_t*){
 Preferences p;bool ok=false;if(p.begin("stcompass",false)){ok=p.putUInt("align",0)==sizeof(uint32_t);p.end();}
 if(ok)alignOffset=NAN;
 lv_label_set_text(alignStatus,ok?"ALIGNMENT CLEARED":"RESET FAILED");center(alignStatus,342);refreshAlign();
}
void openAlign(lv_event_t*){
 if(!alignPanel){
  alignPanel=lv_obj_create(lv_layer_top());lv_obj_set_size(alignPanel,480,480);lv_obj_set_pos(alignPanel,0,0);
  lv_obj_clear_flag(alignPanel,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_style_bg_color(alignPanel,lv_color_hex(AndroidPalette::settings),0);lv_obj_set_style_bg_opa(alignPanel,LV_OPA_COVER,0);lv_obj_set_style_pad_all(alignPanel,0,0);lv_obj_set_style_border_width(alignPanel,0,0);lv_obj_set_style_radius(alignPanel,0,0);
  text(alignPanel,"COMPASS ALIGNMENT",&inter_24,240,26);
  text(alignPanel,"ENTER BOAT'S MAGNETIC COMPASS",&inter_16,240,55);
  alignRefLabel=text(alignPanel,"000° M",&inter_48,240,92);
  depthButton(alignPanel,"-10°",12,130,110,66,alignAdjust,(void*)intptr_t(-10));
  depthButton(alignPanel,"-1°",128,130,110,66,alignAdjust,(void*)intptr_t(-1));
  depthButton(alignPanel,"+1°",244,130,110,66,alignAdjust,(void*)intptr_t(1));
  depthButton(alignPanel,"+10°",360,130,108,66,alignAdjust,(void*)intptr_t(10));
  alignLiveLabel=text(alignPanel,"--",&inter_24,240,240);
  alignOffsetLabel=text(alignPanel,"--",&inter_16,240,270);
  text(alignPanel,"ONE-POINT ALIGNMENT / NOT A FULL SWING",&inter_16,240,305,0xffbb45);
  alignStatus=text(alignPanel,"",&inter_16,240,342);
  depthButton(alignPanel,"SAVE",12,365,150,90,saveAlign);
  depthButton(alignPanel,"RESET",168,365,144,90,resetAlign);
  depthButton(alignPanel,"BACK",318,365,150,90,closeAlign);
 }
 loadCompassAlignment();
 float raw=experimentalMag(millis());
 if(isfinite(raw))alignRef=int(lroundf(wrap(raw+(isfinite(alignOffset)?alignOffset:0))))%360;
 lv_label_set_text(alignStatus,"KEEP BOAT STEADY WHEN SAVING");center(alignStatus,342);
 lv_obj_clear_flag(alignPanel,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(alignPanel);refreshAlign();
}

void hide(lv_obj_t* o,bool h){if(h)lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);else lv_obj_clear_flag(o,LV_OBJ_FLAG_HIDDEN);}
lv_obj_t* shape(lv_obj_t* p,int w,int h,uint32_t c,bool round=true){
 auto o=lv_obj_create(p);lv_obj_remove_style_all(o);lv_obj_set_size(o,w,h);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);themed(o,c,true);lv_obj_set_style_radius(o,round?LV_RADIUS_CIRCLE:2,0);lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(o,LV_OBJ_FLAG_GESTURE_BUBBLE);return o;
}
void place(lv_obj_t* o,float a,float r,int cy=210){lv_obj_update_layout(o);lv_obj_set_pos(o,240+int(r*sinf(a*RAD))-lv_obj_get_width(o)/2,cy-int(r*cosf(a*RAD))-lv_obj_get_height(o)/2);}
void labelValue(lv_obj_t* o,int y,const char* fmt,float v){char b[40];if(isfinite(v))snprintf(b,sizeof b,fmt,v);else strcpy(b,"--");lv_label_set_text(o,b);center(o,y);}
void buildRose(lv_obj_t* p,int k){
 auto ring=shape(p,404,404,0x050607);lv_obj_set_style_bg_opa(ring,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(ring,2,0);lv_obj_set_style_border_color(ring,lv_color_hex(0x8a949c),0);lv_obj_set_pos(ring,38,8);
 if(k==0)for(int r=0;r<8;r++)for(int j=0;j<13;j++)redDots[r][j]=shape(p,4,4,0xf04449);
 for(int i=0;i<72;i++){roseLine[k][i]=lineObj(p,rosePts[k][i],2,0xffffff,i%6==0?3:1);}
 const char* n[]={"N","30","60","E","120","150","S","210","240","W","300","330"};
 for(int i=0;i<12;i++){roseLabels[k][i]=text(p,n[i],&inter_24,240,210);lv_obj_set_style_bg_color(roseLabels[k][i],lv_color_black(),0);lv_obj_set_style_bg_opa(roseLabels[k][i],LV_OPA_COVER,0);}
 marks[k][0]=shape(p,22,22,0xffdf00);
 if(k==0){for(int j=0;j<2;j++)compassArrow[j]=lineObj(p,compassArrowPts[j],4,j?0x55e47d:0x42b4ff,j?3:7);}
 text(p,"V",&inter_24,240,12);
}
void drawRose(int k,float h){
 bool ok=isfinite(h);
 for(int i=0;i<72;i++){hide(roseLine[k][i],!ok);if(ok){rosePts[k][i][0]=polarPt(i*5-h,i%6==0?181:i%2==0?190:197,210);rosePts[k][i][1]=polarPt(i*5-h,201,210);lv_line_set_points(roseLine[k][i],rosePts[k][i],2);lineStyle(roseLine[k][i],0xffffff,i%6==0?3:1);}}
 for(int i=0;i<12;i++){hide(roseLabels[k][i],!ok||(distanceMode&&i%3));if(ok)place(roseLabels[k][i],i*30-h,162);}
}
lv_obj_t* extraButton(lv_obj_t* p,const char* t,int y,lv_event_cb_t cb){auto o=lv_btn_create(p);lv_obj_set_size(o,420,50);lv_obj_set_pos(o,30,y);lv_obj_add_event_cb(o,cb,LV_EVENT_CLICKED,nullptr);auto l=lv_label_create(o);lv_label_set_text(l,t);lv_obj_set_style_text_font(l,&inter_24,0);lv_obj_center(l);return o;}
void openCal(lv_event_t*){swing.cancel();lv_scr_load(calPage);}
void closeCal(lv_event_t*){swing.cancel();lv_scr_load(pages[6]);}
float lastSog=NAN;
bool gatewayClient();
void calPress(lv_event_t*){
 if(gatewayClient()){lv_label_set_text(calStatus,"CALIBRATE ON MASTER UNIT");return;}
 swing.cancel();lv_label_set_text(calStatus,"ST MAG CALIBRATION NOT READY");
}
#include "compass_original.h"
void buildExtras(){
 auto p=pages[6];buildMainCompass(p);
 // Weather screen, real data only; history stores one sample/minute in RAM.
 p=pages[7];text(p,"BAROMETRIC PRESSURE",&inter_24,240,24);weatherP=text(p,"--",&inter_72,240,78);text(p,"hPa",&inter_24,240,124);
 weatherChart=lv_chart_create(p);lv_obj_set_size(weatherChart,430,115);lv_obj_set_pos(weatherChart,25,140);lv_chart_set_type(weatherChart,LV_CHART_TYPE_LINE);lv_chart_set_point_count(weatherChart,1440);lv_chart_set_range(weatherChart,LV_CHART_AXIS_PRIMARY_Y,9800,10400);lv_chart_set_update_mode(weatherChart,LV_CHART_UPDATE_MODE_SHIFT);pressureSeries=lv_chart_add_series(weatherChart,lv_color_hex(0xffdf00),LV_CHART_AXIS_PRIMARY_Y);pressureHistory=psArray<lv_coord_t>(1440);if(pressureHistory)lv_chart_set_ext_y_array(weatherChart,pressureSeries,pressureHistory);lv_chart_set_all_value(weatherChart,pressureSeries,LV_CHART_POINT_NONE);lv_obj_set_style_bg_color(weatherChart,lv_color_black(),0);lv_obj_set_style_line_width(weatherChart,2,LV_PART_ITEMS);
 weatherSourceLabel=text(p,"24h · WEATHER SOURCE --",&inter_16,240,267);weatherT=text(p,"--",&inter_24,80,316);weatherH=text(p,"--",&inter_24,240,316);weatherD=text(p,"--",&inter_24,400,316);text(p,"AIR TEMP",&inter_16,80,290);text(p,"HUMIDITY",&inter_16,240,290);text(p,"DEW POINT",&inter_16,400,290);
  text(p,"SUNRISE",&inter_16,120,350,0xffdf00);text(p,"SUNSET",&inter_16,360,350,0xffdf00);solarRise=text(p,"--:--",&inter_24,120,375);solarSet=text(p,"--:--",&inter_24,360,375);solarZone=text(p,"GPS DATE / POSITION REQUIRED",&inter_16,240,402,0xaebbc7);
  moonCanvas=lv_canvas_create(p);lv_canvas_set_buffer(moonCanvas,moonPixels,MoonSize,MoonSize,LV_IMG_CF_TRUE_COLOR);lv_obj_set_pos(moonCanvas,32,423);lv_obj_clear_flag(moonCanvas,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(moonCanvas,LV_OBJ_FLAG_GESTURE_BUBBLE);lv_canvas_fill_bg(moonCanvas,lv_color_black(),LV_OPA_COVER);
  moonName=text(p,"MOON PHASE --",&inter_16,270,434,0xffdf00);moonIllum=text(p,"WAITING FOR GPS DATE",&inter_16,270,456,0xaebbc7);
 p=pages[8];text(p,"SENSOR DIAGNOSTICS",&inter_24,240,35);
 const char* names[]={"ST IMU ATTITUDE","WEATHER SOURCE","NMEA WIND · 130306","GPS · 129026","DEPTH · 128267","WAYPOINT · 129284","MAG HEADING"};
 for(int i=0;i<7;i++){int y=88+i*51;auto l=text(p,names[i],&inter_16,240,y);lv_obj_align(l,LV_ALIGN_TOP_LEFT,20,y-10);diagRows[i]=text(p,"--",&inter_24,240,y);lv_obj_align(diagRows[i],LV_ALIGN_TOP_RIGHT,-20,y-13);}
 imuDiag=text(p,"IMU TIMING --",&inter_16,240,411,0xaebbc7);attDiag=text(p,"ATTITUDE --",&inter_16,240,430,0xaebbc7);windDiag=text(p,"WIND RX: --",&inter_16,240,450,0xaebbc7);text(p,"READ-ONLY - NO STEERING OUTPUT",&inter_16,240,472,0xaebbc7);
 calPage=lv_obj_create(NULL);lv_obj_clear_flag(calPage,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_bg_color(calPage,lv_color_black(),0);lv_obj_set_style_bg_opa(calPage,LV_OPA_COVER,0);lv_obj_set_style_pad_all(calPage,0,0);
 buildRose(calPage,1);calHeading=text(calPage,"--",&inter_72,240,154);
 calProgress=lv_arc_create(calPage);lv_obj_set_size(calProgress,154,154);lv_obj_set_pos(calProgress,163,185);lv_arc_set_rotation(calProgress,270);lv_arc_set_bg_angles(calProgress,0,360);lv_arc_set_range(calProgress,0,100);lv_arc_set_value(calProgress,0);lv_obj_remove_style(calProgress,NULL,LV_PART_KNOB);lv_obj_clear_flag(calProgress,LV_OBJ_FLAG_CLICKABLE);lv_obj_set_style_arc_color(calProgress,lv_color_hex(0x48df70),LV_PART_INDICATOR);lv_obj_set_style_arc_width(calProgress,10,LV_PART_INDICATOR);
 calEta=text(calPage,"0%",&inter_24,240,255);calStatus=text(calPage,"MAG CALIBRATION PENDING",&inter_16,240,358);calButton=extraButton(calPage,"START / REVERSE / SAVE",380,calPress);extraButton(calPage,"CANCEL / RETURN",432,closeCal);
}
// Network and local sensor values are separate: received data must never enter CAN TX snapshot.
struct WeatherView{float p,t,rh,dew;bool local,network;};
WeatherView weatherView(uint32_t now,const Nav& n){
 bool localFresh=envStamp&&uint32_t(now-envStamp)<5000&&(envOK||(gatewayClient()&&envSeen));
 float lp=localFresh&&isfinite(pressure)&&pressure>=300&&pressure<=1100?pressure:NAN;
 float lt=localFresh&&isfinite(temp)&&temp>=-55&&temp<=100?temp:NAN;
 float lr=localFresh&&isfinite(humidity)&&humidity>=0&&humidity<=100?humidity:NAN;
 float ld=SensorTx::dewPoint(lt,lr);
 auto net=[&](const Sample&s){return fresh(s,now)?s.a:NAN;};
 WeatherView v={WeatherRx::choose(lp,net(n.baroPressure)),WeatherRx::choose(lt,net(n.airTemp)),WeatherRx::choose(lr,net(n.airHumidity)),WeatherRx::choose(ld,net(n.dewPoint)),false,false};
 v.local=isfinite(lp)||isfinite(lt)||isfinite(lr)||isfinite(ld);
 v.network=(!isfinite(lp)&&isfinite(v.p))||(!isfinite(lt)&&isfinite(v.t))||(!isfinite(lr)&&isfinite(v.rh))||(!isfinite(ld)&&isfinite(v.dew));
 return v;
}
void renderMoon(uint32_t now,const Solar::Gps& gps){
 static int64_t lastMinute=-1;static bool lastValid=false;
 bool valid=gps.clockSeen&&Solar::recent(now,gps.clockAt,Solar::clockLimit);
 int64_t minute=valid?gps.utcNow(now)/60:-1;
 if(lastMinute==minute&&lastValid==valid)return;lastMinute=minute;lastValid=valid;
 if(!valid){lv_canvas_fill_bg(moonCanvas,lv_color_black(),LV_OPA_COVER);lv_label_set_text(moonName,"MOON PHASE --");lv_label_set_text(moonIllum,"WAITING FOR GPS DATE");}
 else{
  auto m=Lunar::calculate(gps.utcNow(now));char b[40];snprintf(b,sizeof b,"MOON · %s",m.name);lv_label_set_text(moonName,b);
  snprintf(b,sizeof b,"~%d%% ILLUMINATED",int(lround(m.illumination*100)));lv_label_set_text(moonIllum,b);
  // Schematic southern-hemisphere view (Melbourne); phase is globally the same.
  auto bg=lv_color_black(),light=lv_color_hex(tint(0xf6e3b5)),dark=lv_color_hex(tint(0x283545)),edge=lv_color_hex(tint(0x77889a));
  for(int y=0;y<MoonSize;y++)for(int x=0;x<MoonSize;x++){
   double xx=(x-24.5)/22.,yy=(y-24.5)/22.;double rr=xx*xx+yy*yy;
   moonPixels[y*MoonSize+x]=rr>1?bg:rr>.90?edge:Lunar::lit(xx,yy,m.phase,true)?light:dark;
  }
  lv_obj_invalidate(moonCanvas);
 }
 lv_obj_update_layout(moonName);lv_obj_set_pos(moonName,270-lv_obj_get_width(moonName)/2,434-lv_obj_get_height(moonName)/2);
 lv_obj_update_layout(moonIllum);lv_obj_set_pos(moonIllum,270-lv_obj_get_width(moonIllum)/2,456-lv_obj_get_height(moonIllum)/2);
}
void renderSolar(uint32_t now,const Solar::Gps& gps){
 static int lastDay=-1,lastZone=9999;static double lastLat=NAN,lastLon=NAN;static Solar::Events events;
 static uint32_t lastCheck=0;
 if(lastCheck&&uint32_t(now-lastCheck)<1000)return;lastCheck=now;renderMoon(now,gps);
 if(!gps.ready(now)){
  lv_label_set_text(solarRise,"--:--");lv_label_set_text(solarSet,"--:--");
  lv_label_set_text(solarZone,"GPS DATE / POSITION REQUIRED");
 }else{
  int day=gps.localDay(now,timeZoneBase,timeZoneVicDst),zone=gps.zone(now,timeZoneBase,timeZoneVicDst);
  if(day!=lastDay||zone!=lastZone||!isfinite(lastLat)||fabs(gps.lat-lastLat)>.01||fabs(gps.lon-lastLon)>.01){
   events=Solar::calculate(day,gps.lat,gps.lon,zone);
   lastDay=day;lastZone=zone;lastLat=gps.lat;lastLon=gps.lon;
  }
  auto fmt=[](lv_obj_t* label,int minutes){char b[16];if(minutes>=0)snprintf(b,sizeof b,"%02d:%02d",minutes/60,minutes%60);else strcpy(b,"NONE");lv_label_set_text(label,b);};
  fmt(solarRise,events.rise);fmt(solarSet,events.set);
  char b[48];bool held=uint32_t(now-gps.positionAt)>=5000||uint32_t(now-gps.clockAt)>=5000;
  if(timeZoneVicDst&&timeZoneBase==600)snprintf(b,sizeof b,"TODAY · %s (UTC+%d)%s",zone==660?"AEDT":"AEST",zone/60,held?" / GPS HELD":"");
  else snprintf(b,sizeof b,"TODAY · UTC%c%02d:%02d%s",zone<0?'-':'+',abs(zone)/60,abs(zone)%60,held?" / GPS HELD":"");
  lv_label_set_text(solarZone,b);
 }
 lv_obj_update_layout(solarRise);lv_obj_update_layout(solarSet);lv_obj_set_pos(solarRise,120-lv_obj_get_width(solarRise)/2,375-lv_obj_get_height(solarRise)/2);lv_obj_set_pos(solarSet,360-lv_obj_get_width(solarSet)/2,375-lv_obj_get_height(solarSet)/2);center(solarZone,402);
}
void updateExtras(uint32_t now,const Nav& n,float mag,float aws,float awa,float tws,float twa,float sog){
 lastSog=isfinite(sog)?sog*KNOTS:NAN;bool local=localHeadingValid(now),att=isfinite(displayHeel);
 auto w=weatherView(now,rawDisplayNav);
 if(now-pressureLog>=60000){pressureLog=now;bool valid=isfinite(w.p);lv_chart_set_next_value(weatherChart,pressureSeries,valid?int(w.p*10):LV_CHART_POINT_NONE);if((valid||isfinite(w.t)||isfinite(w.rh))&&SD_IsMounted()){File f=SD_MMC.open("/weather-v013.csv",FILE_APPEND);if(f){f.printf("%lu,%.2f,%.2f,%.2f\n",(unsigned long)(now/1000),w.p,w.t,w.rh);f.close();}}}
 static DisplayBuffer::Hold weatherHolds[4];static DisplayBuffer::Filter weatherFilters[4];static uint32_t lastWeatherDisplay=0;
 float dt=lastWeatherDisplay?fminf(1,(now-lastWeatherDisplay)*.001f):.08f;lastWeatherDisplay=now;
 float* fields[]={&w.p,&w.t,&w.rh,&w.dew};
 for(int i=0;i<4;i++){float raw=*fields[i];weatherHolds[i].set(raw,now);*fields[i]=weatherFilters[i].step(weatherHolds[i].get(now,DisplayBuffer::WeatherHold),dt,dampingTenths*.1f);if(!isfinite(raw)&&isfinite(*fields[i]))weatherHeld=displayHeld=true;}
 auto p=lv_scr_act();
 if(p==pages[6]){drawMainCompass(now,n,mag,aws,awa,tws,twa,att);
 }else if(p==pages[7]){
 labelValue(weatherP,78,"%.1f",w.p);char b[24];snprintf(b,sizeof b,isfinite(w.t)?"%.1f C":"--",w.t);lv_label_set_text(weatherT,b);snprintf(b,sizeof b,isfinite(w.rh)?"%.0f %%":"--",w.rh);lv_label_set_text(weatherH,b);snprintf(b,sizeof b,isfinite(w.dew)?"%.1f C":"--",w.dew);lv_label_set_text(weatherD,b);lv_obj_update_layout(weatherT);lv_obj_update_layout(weatherH);lv_obj_update_layout(weatherD);lv_obj_align(weatherT,LV_ALIGN_TOP_LEFT,80-lv_obj_get_width(weatherT)/2,304);lv_obj_align(weatherH,LV_ALIGN_TOP_LEFT,240-lv_obj_get_width(weatherH)/2,304);lv_obj_align(weatherD,LV_ALIGN_TOP_LEFT,400-lv_obj_get_width(weatherD)/2,304);
 lv_label_set_text(weatherSourceLabel,w.local&&w.network?"24h · LOCAL + NMEA 2000":w.network?"24h · NMEA 2000":w.local?(gatewayClient()?"24h · WI-FI":"24h · LOCAL SENSOR"):"24h · WEATHER DATA LOST");center(weatherSourceLabel,267);renderSolar(now,rawDisplayNav.solarGps);
 }else if(p==pages[8]){
 auto& r=rawDisplayNav;auto rw=weatherView(now,r);bool valid[]={imuSeen&&now-imuStamp<350,isfinite(rw.p)||isfinite(rw.t)||isfinite(rw.rh),fresh(r.wind,now)&&isfinite(r.wind.a)&&isfinite(r.wind.b),fresh(r.gps,now),fresh(r.depth,now),fresh(r.waypoint,now)};
 for(int i=0;i<6;i++){lv_label_set_text(diagRows[i],valid[i]?"VALID":"LOST");lv_obj_set_style_text_color(diagRows[i],lv_color_hex(tint(valid[i]?0x55e47d:0xff4a52)),0);lv_obj_align(diagRows[i],LV_ALIGN_TOP_RIGHT,-20,75+i*51);}
 lv_label_set_text(diagRows[1],w.local&&w.network?"MIXED":w.network?"NMEA 2000":w.local?(gatewayClient()?"WI-FI":"LOCAL"):"LOST");lv_obj_align(diagRows[1],LV_ALIGN_TOP_RIGHT,-20,126);
 char wd[80];snprintf(wd,sizeof wd,"130306: %lu / APP: %lu / REF: %u",(unsigned long)n.windPackets,(unsigned long)n.apparentPackets,unsigned(n.windReference));lv_label_set_text(windDiag,wd);center(windDiag,450);if(isfinite(aws)!=isfinite(awa)){lv_label_set_text(diagRows[2],isfinite(aws)?"SPEED ONLY":"ANGLE ONLY");lv_obj_set_style_text_color(diagRows[2],lv_color_hex(tint(0xffbb45)),0);lv_obj_align(diagRows[2],LV_ALIGN_TOP_RIGHT,-20,177);}lv_label_set_text(diagRows[6],!isfinite(displayIMUHeading(now))?"LOST":isfinite(activeAlignment())?"ALIGNED 1 PT":"UNALIGNED");lv_obj_align(diagRows[6],LV_ALIGN_TOP_RIGHT,-20,381);
 char info[96];snprintf(info,sizeof info,"IMU MAX GAP %lu ms | MAG AGE %lu ms | ERR %lu",(unsigned long)imuMaxGap,(unsigned long)(STBringup::magStamp?now-STBringup::magStamp:0),(unsigned long)STBringup::readErrors);lv_label_set_text(imuDiag,info);center(imuDiag,411);
 uint32_t ok=0,fail=0;marine_attitude_tx_stats(ok,fail);snprintf(info,sizeof info,"ROLL %s | TX %lu OK / %lu FAIL",displayingNetworkHeel?"NMEA":isfinite(displayHeel)?"LOCAL":"LOST",(unsigned long)ok,(unsigned long)fail);lv_label_set_text(attDiag,info);center(attDiag,430);
 }
 else if(p==calPage){
 drawRose(1,local?imuHeading:NAN);labelValue(calHeading,154,"%03.0f°",local?fmodf(roundf(imuHeading),360):NAN);
 swing.update(imuHeading,rot,lastSog,local&&gyroSeen&&now-gyroStamp<350&&isfinite(lastSog),now);
 hide(marks[1][0],!swing.targetValid);if(swing.targetValid)place(marks[1][0],swing.target-imuHeading,190);
 lv_arc_set_value(calProgress,swing.percent());if(swing.phase==CompassSwing::Turning&&swing.targetValid)lv_label_set_text_fmt(calEta,"%d%%\n~%d s",swing.percent(),swing.eta());else lv_label_set_text_fmt(calEta,"%d%%",swing.percent());center(calEta,255);
 if(swing.phase!=CompassSwing::Idle){lv_label_set_text(calStatus,swing.phase==CompassSwing::Verify?(imuQuality==3?"QUALITY HIGH - VERIFY":"QUALITY LOW - DO NOT SAVE"):swing.status);center(calStatus,358);}
 auto l=lv_obj_get_child(calButton,0);lv_label_set_text(l,swing.phase==CompassSwing::Reverse?"START REVERSE":swing.phase==CompassSwing::Verify?"SAVE AFTER VERIFICATION":swing.phase==CompassSwing::Turning?"FOLLOW YELLOW DOT":"START CALIBRATION");lv_obj_center(l);
 }
}
