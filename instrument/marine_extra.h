// Experimental sensor integration: no heading or autopilot PGNs transmitted.
// BNO086 +Y forward, +X starboard, +Z up. Validate on bench before navigation.
BNO08x imu; Adafruit_BME280 env;
bool imuOK=false,envOK=false;float imuHeading=NAN,heel=NAN,pitch=NAN,rot=NAN,pressure=NAN,temp=NAN,humidity=NAN;
uint32_t imuStamp=0,gyroStamp=0,envStamp=0,lastEnv=0;uint8_t imuQuality=0;
bool imuSeen=false,gyroSeen=false,envSeen=false;
CompassSwing swing;
lv_obj_t *calPage=nullptr,*calButton=nullptr,*calStatus=nullptr,*calProgress=nullptr,*calEta=nullptr,*calAction=nullptr;
lv_obj_t *headingLabel=nullptr,*heelLabel=nullptr,*awsLabel=nullptr,*twsLabel=nullptr,*headingNote=nullptr;
lv_obj_t *roseLabels[2][12]={},*roseTicks[2][72]={},*marks[2][3]={},*redDots[8][13]={};
lv_obj_t *calHeading=nullptr,*weatherP=nullptr,*weatherT=nullptr,*weatherH=nullptr,*weatherD=nullptr,*weatherChart=nullptr;
lv_chart_series_t *pressureSeries=nullptr;lv_obj_t *attHeel=nullptr,*attPitch=nullptr,*attRot=nullptr,*diagLabel=nullptr;
lv_color_t *horizonPixels=nullptr;lv_obj_t* horizonCanvas=nullptr;lv_obj_t* diagRows[7]={};lv_obj_t *heelBall=nullptr,*heelMarks[19]={};lv_obj_t* heelTrack=nullptr;lv_point_t heelTrackPts[91];lv_obj_t* roseLine[2][72]={};lv_point_t rosePts[2][72][2];lv_obj_t* compassArrow[2]={};lv_point_t compassArrowPts[2][4];
uint32_t pressureLog=0;float displayAwa=NAN,displayTwa=NAN,displayHeel=NAN;uint32_t lastSmooth=0;
float magneticHeading(const Nav& n,uint32_t now);
struct Axis3{float x,y,z;};
Axis3 forwardAxis(){static const Axis3 f[]={{0,1,0},{1,0,0},{0,-1,0},{-1,0,0},{0,0,1},{0,0,-1},{0,0,1},{0,0,-1}};return f[mountYaw];}
Axis3 upAxis(){static const Axis3 u[]={{0,0,1},{0,0,1},{0,0,1},{0,0,1},{0,1,0},{0,1,0},{0,-1,0},{0,-1,0}};return u[mountYaw];}
Axis3 crossAxis(Axis3 a,Axis3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
Axis3 rotateAxis(Axis3 a,float x,float y,float z,float w){return {(1-2*(y*y+z*z))*a.x+2*(x*y-z*w)*a.y+2*(x*z+y*w)*a.z,2*(x*y+z*w)*a.x+(1-2*(x*x+z*z))*a.y+2*(y*z-x*w)*a.z,2*(x*z-y*w)*a.x+2*(y*z+x*w)*a.y+(1-2*(x*x+y*y))*a.z};}

float variation(const Nav& n,uint32_t now){if(fresh(n.variation,now))return n.variation.a;if(fresh(n.heading,now)&&isfinite(n.heading.c))return n.heading.c;return NAN;}
float magneticHeading(const Nav& n,uint32_t now){if(!fresh(n.heading,now))return NAN;if(n.heading.b==1)return n.heading.a;float v=variation(n,now);return n.heading.b==0&&isfinite(v)?wrap(n.heading.a-v):NAN;}
bool localHeadingValid(uint32_t now){return imuSeen&&now-imuStamp<350&&imuQuality>0&&isfinite(imuHeading);}
bool probe(uint8_t a){Wire.beginTransmission(a);return Wire.endTransmission()==0;}
bool reports(){return imu.enableRotationVector(50)&&imu.enableGyro(50);}
void initSensors(){
 // Existing Bailey I2C_Init already opened Wire on GPIO15/7. Do not call Wire.begin again.
 // No INT/RST pin is assigned until hardware availability is established.
 envOK=probe(0x77)?env.begin(0x77,&Wire):probe(0x76)?env.begin(0x76,&Wire):false;
 if(probe(0x4b))imuOK=imu.begin(0x4b,Wire,-1,-1);
 else if(probe(0x4a))imuOK=imu.begin(0x4a,Wire,-1,-1);
 if(imuOK)imuOK=reports();
}
void pollSensors(){
 if(imuOK){
 if(imu.wasReset()){imuSeen=gyroSeen=false;imuOK=reports();}
 if(imuOK&&imu.getSensorEvent()){
 uint32_t now=millis();
 if(imu.getSensorEventID()==SH2_ROTATION_VECTOR){
 float x,y,z,w,e;imu.getQuat(x,y,z,w,e,imuQuality);float norm=sqrtf(x*x+y*y+z*z+w*w);
 if(isfinite(norm)&&norm>.8f&&norm<1.2f){x/=norm;y/=norm;z/=norm;w/=norm;float east=2*(x*y-z*w),north=1-2*(x*x+z*z),up=2*(y*z+x*w);Axis3 f=forwardAxis(),u=upAxis();auto fw=rotateAxis(f,x,y,z,w),rt=rotateAxis(crossAxis(f,u),x,y,z,w),upw=rotateAxis(u,x,y,z,w);imuHeading=wrap(atan2f(fw.x,fw.y)/RAD);pitch=asinf(fmaxf(-1,fminf(1,fw.z)))/RAD;heel=atan2f(-rt.z,upw.z)/RAD;imuStamp=now;imuSeen=true;}else imuSeen=false;
 }else if(imu.getSensorEventID()==SH2_GYROSCOPE_CALIBRATED){float x,y,z;uint8_t q;imu.getGyro(x,y,z,q);auto up=upAxis();rot=-(x*up.x+y*up.y+z*up.z)/RAD;gyroStamp=now;gyroSeen=isfinite(rot);}
 }}
 uint32_t now=millis();if(envOK&&now-lastEnv>=1000){lastEnv=now;temp=env.readTemperature();humidity=env.readHumidity();pressure=env.readPressure()/100;envSeen=isfinite(temp)&&isfinite(humidity)&&isfinite(pressure)&&temp>=-40&&temp<=85&&humidity>=0&&humidity<=100&&pressure>=300&&pressure<=1100;if(envSeen)envStamp=now;}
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
 text(p,"▼",&inter_24,240,12);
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
 uint32_t now=millis();
 if(swing.phase==CompassSwing::Verify){if(localHeadingValid(now)&&imuQuality==3){bool ok=imu.saveCalibration();swing.cancel();lv_label_set_text(calStatus,ok?"SENSOR SAVE REQUESTED":"SAVE FAILED");}return;}
 if(swing.phase==CompassSwing::Turning)return;
 if(!localHeadingValid(now)||!gyroSeen||now-gyroStamp>350||!isfinite(lastSog)||lastSog<2){lv_label_set_text(calStatus,"IMU AND GPS REQUIRED");return;}
 if(swing.phase==CompassSwing::Idle&&!imu.setCalibrationConfig(7)){lv_label_set_text(calStatus,"CALIBRATION START FAILED");return;}
 swing.begin(imuHeading,now,swing.phase==CompassSwing::Reverse);
}
void buildExtras(){
 auto p=pages[6];buildRose(p,0);
 headingLabel=text(p,"--",&inter_96,240,205);headingNote=text(p,"MAGNETIC",&inter_16,240,268);heelLabel=text(p,"--",&inter_24,240,312);
 awsLabel=text(p,"--",&inter_48,45,43,0x35a8ff);twsLabel=text(p,"--",&inter_48,435,43,0x48df70);
 text(p,"APPARENT · kn",&inter_16,62,15,0x35a8ff);text(p,"TRUE · kn",&inter_16,430,15,0x48df70);
 for(int i=0;i<91;i++){float a=i-45;heelTrackPts[i]={(lv_coord_t)(240+a*3.65f),(lv_coord_t)(440-.018f*a*a)};}heelTrack=lineObj(p,heelTrackPts,91,0x53616e,12);
 for(int i=0;i<19;i++){float a=(i-9)*5;int x=240+int(a*3.65),y=440-int(.018f*a*a);heelMarks[i]=shape(p,3,i%3==0?13:7,a<0?0xff4a52:a>0?0x55e47d:0xffffff,false);lv_obj_set_pos(heelMarks[i],x-1,y+7);if(i%3==0){char b[12];snprintf(b,sizeof b,"%d",abs((i-9)*5));text(p,b,&inter_16,x,y+19,a<0?0xff6565:a>0?0x48df70:0xffffff);}}
 heelBall=shape(p,19,19,0xcbd4da);
 // Weather screen, real data only; history stores one sample/minute in RAM.
 p=pages[7];text(p,"BAROMETRIC PRESSURE",&inter_24,240,38);weatherP=text(p,"--",&inter_72,240,105);text(p,"hPa",&inter_24,240,155);
 weatherChart=lv_chart_create(p);lv_obj_set_size(weatherChart,430,160);lv_obj_set_pos(weatherChart,25,180);lv_chart_set_type(weatherChart,LV_CHART_TYPE_LINE);lv_chart_set_point_count(weatherChart,1440);lv_chart_set_range(weatherChart,LV_CHART_AXIS_PRIMARY_Y,9800,10400);lv_chart_set_update_mode(weatherChart,LV_CHART_UPDATE_MODE_SHIFT);pressureSeries=lv_chart_add_series(weatherChart,lv_color_hex(0xffdf00),LV_CHART_AXIS_PRIMARY_Y);lv_chart_set_all_value(weatherChart,pressureSeries,LV_CHART_POINT_NONE);lv_obj_set_style_bg_color(weatherChart,lv_color_black(),0);lv_obj_set_style_line_width(weatherChart,2,LV_PART_ITEMS);
 text(p,"24h RAM graph · SD CSV if mounted",&inter_16,240,354);weatherT=text(p,"--",&inter_24,80,415);weatherH=text(p,"--",&inter_24,240,415);weatherD=text(p,"--",&inter_24,400,415);text(p,"AIR TEMP",&inter_16,80,383);text(p,"HUMIDITY",&inter_16,240,383);text(p,"DEW POINT",&inter_16,400,383);
 p=pages[8];text(p,"VESSEL ATTITUDE",&inter_24,240,30);
 horizonPixels=(lv_color_t*)heap_caps_malloc(300*300*sizeof(lv_color_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(horizonPixels){horizonCanvas=lv_canvas_create(p);lv_canvas_set_buffer(horizonCanvas,horizonPixels,300,300,LV_IMG_CF_TRUE_COLOR);lv_obj_set_pos(horizonCanvas,90,66);lv_obj_clear_flag(horizonCanvas,LV_OBJ_FLAG_CLICKABLE);}
 text(p,"HEEL",&inter_16,80,391);attHeel=text(p,"--",&inter_24,80,426);text(p,"PITCH",&inter_16,240,391);attPitch=text(p,"--",&inter_24,240,426);text(p,"TURN °/s",&inter_16,400,391);attRot=text(p,"--",&inter_24,400,426);
 p=pages[9];text(p,"SENSOR DIAGNOSTICS",&inter_24,240,35);
 const char* names[]={"BNO086 HEADING","BME280 ENVIRONMENT","NMEA WIND · 130306","GPS · 129026","DEPTH · 128267","WAYPOINT · 129284","IMU QUALITY"};
 for(int i=0;i<7;i++){int y=88+i*51;auto l=text(p,names[i],&inter_16,240,y);lv_obj_align(l,LV_ALIGN_TOP_LEFT,20,y-10);diagRows[i]=text(p,"--",&inter_24,240,y);lv_obj_align(diagRows[i],LV_ALIGN_TOP_RIGHT,-20,y-13);}
 text(p,"READ-ONLY · NO STEERING OUTPUT",&inter_16,240,462,0xaebbc7);
 calPage=lv_obj_create(NULL);lv_obj_clear_flag(calPage,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_bg_color(calPage,lv_color_black(),0);lv_obj_set_style_bg_opa(calPage,LV_OPA_COVER,0);lv_obj_set_style_pad_all(calPage,0,0);
 buildRose(calPage,1);calHeading=text(calPage,"--",&inter_72,240,154);
 calProgress=lv_arc_create(calPage);lv_obj_set_size(calProgress,154,154);lv_obj_set_pos(calProgress,163,185);lv_arc_set_rotation(calProgress,270);lv_arc_set_bg_angles(calProgress,0,360);lv_arc_set_range(calProgress,0,100);lv_arc_set_value(calProgress,0);lv_obj_remove_style(calProgress,NULL,LV_PART_KNOB);lv_obj_clear_flag(calProgress,LV_OBJ_FLAG_CLICKABLE);lv_obj_set_style_arc_color(calProgress,lv_color_hex(0x48df70),LV_PART_INDICATOR);lv_obj_set_style_arc_width(calProgress,10,LV_PART_INDICATOR);
 calEta=text(calPage,"0%",&inter_24,240,255);calStatus=text(calPage,"READY",&inter_16,240,358);calButton=extraButton(calPage,"START / REVERSE / SAVE",380,calPress);extraButton(calPage,"CANCEL / RETURN",432,closeCal);
}
void updateExtras(uint32_t now,const Nav& n,float mag,float aws,float awa,float tws,float twa,float sog){
 lastSog=isfinite(sog)?sog*KNOTS:NAN;bool local=localHeadingValid(now),att=imuSeen&&now-imuStamp<350;
 if(now-pressureLog>=60000){pressureLog=now;bool valid=envSeen&&now-envStamp<5000;lv_chart_set_next_value(weatherChart,pressureSeries,valid?int(pressure*10):LV_CHART_POINT_NONE);if(valid&&SD_IsMounted()){File f=SD_MMC.open("/weather-v013.csv",FILE_APPEND);if(f){f.printf("%lu,%.2f,%.2f,%.2f\n",(unsigned long)(now/1000),pressure,temp,humidity);f.close();}}}
 auto p=lv_scr_act();
 if(p==pages[6]){
 drawRose(0,mag);labelValue(headingLabel,205,"%03.0f°",isfinite(mag)?fmodf(roundf(mag),360):NAN);lv_label_set_text(headingNote,!isfinite(mag)?"HEADING LOST":local?(imuQuality<3?"IMU LOW ACCURACY":gatewayClient()?"WI-FI MAGNETIC":"IMU MAGNETIC"):"NETWORK MAGNETIC");center(headingNote,268);
 labelValue(heelLabel,312,"HEEL %+.1f°",att?displayHeel:NAN);
 lv_label_set_text_fmt(awsLabel,isfinite(aws)?"%.1f":"--",aws*KNOTS);lv_label_set_text_fmt(twsLabel,isfinite(tws)?"%.1f":"--",tws*KNOTS);lv_obj_align(awsLabel,LV_ALIGN_TOP_LEFT,5,30);lv_obj_align(twsLabel,LV_ALIGN_TOP_RIGHT,-5,30);
 float b=fresh(n.waypoint,now)?n.waypoint.a:NAN;if(isfinite(b)&&n.waypoint.b==0){float v=variation(n,now);b=isfinite(v)?wrap(b-v):NAN;}
 bool wp=isfinite(b)&&isfinite(mag);hide(marks[0][0],!wp);if(wp)place(marks[0][0],b-mag,190);
 for(int j=0;j<2;j++){float a=j?twa:awa;auto o=compassArrow[j];hide(o,!isfinite(a));if(isfinite(a)){float r=j?205:191;auto pts=compassArrowPts[j];pts[0]=polarPt(a,r-31,210);pts[1]=polarPt(a-4.4f,r,210);pts[2]=polarPt(a+4.4f,r,210);pts[3]=pts[0];lv_line_set_points(o,pts,4);lineStyle(o,j?0x55e47d:0x42b4ff,j?3:7);}}
 for(int r=0;r<8;r++)for(int j=0;j<13;j++){auto o=redDots[r][j];hide(o,!isfinite(awa));if(isfinite(awa))place(o,awa-noGo+j*2.f*noGo/12,125+r*8);}
 hide(heelBall,!att);if(att){float a=fmaxf(-45,fminf(45,displayHeel));lv_obj_set_pos(heelBall,240+int(a*3.65)-9,440-int(.018f*a*a)-9);}
 }else if(p==pages[7]){
 bool e=envSeen&&now-envStamp<5000;labelValue(weatherP,105,"%.1f",e?pressure:NAN);char b[24];snprintf(b,sizeof b,e?"%.1f C":"--",temp);lv_label_set_text(weatherT,b);snprintf(b,sizeof b,e?"%.0f %%":"--",humidity);lv_label_set_text(weatherH,b);float g=humidity>0?logf(humidity/100)+17.62f*temp/(243.12f+temp):NAN;snprintf(b,sizeof b,e&&isfinite(g)?"%.1f C":"--",243.12f*g/(17.62f-g));lv_label_set_text(weatherD,b);lv_obj_update_layout(weatherT);lv_obj_update_layout(weatherH);lv_obj_update_layout(weatherD);lv_obj_align(weatherT,LV_ALIGN_TOP_LEFT,80-lv_obj_get_width(weatherT)/2,402);lv_obj_align(weatherH,LV_ALIGN_TOP_LEFT,240-lv_obj_get_width(weatherH)/2,402);lv_obj_align(weatherD,LV_ALIGN_TOP_LEFT,400-lv_obj_get_width(weatherD)/2,402);
 }else if(p==pages[8]){
 if(horizonCanvas){float r=(att?heel:0)*RAD,ss=sinf(r),cc=cosf(r),offset=att?fmaxf(-130,fminf(130,pitch*3)):0;lv_color_t black=lv_color_black(),sky=lv_color_hex(tint(0x2472b2)),sea=lv_color_hex(tint(0x764a26)),grid=lv_color_hex(tint(0xffffff)),lost=lv_color_hex(tint(0x493b29));
 for(int y=0;y<300;y++)for(int x=0;x<300;x++){float dx=x-150,dy=y-150,rr=dx*dx+dy*dy;lv_color_t c=black;if(rr<149*149){float q=dy*cc+dx*ss-offset;c=!att?lost:q<0?sky:sea;if(att&&(fabsf(q)<1.5f||(fabsf(dx*cc-dy*ss)<35&&fabsf(remainderf(q,30))<.9f)))c=grid;if(rr>146*146)c=grid;if(att&&fabsf(dy)<2&&((fabsf(dx)>12&&fabsf(dx)<55)))c=grid;}horizonPixels[y*300+x]=c;}lv_obj_invalidate(horizonCanvas);}
 char b[24];lv_label_set_text_fmt(attHeel,att?"%+.1f°":"--",heel);lv_label_set_text_fmt(attPitch,att?"%+.1f°":"--",pitch);lv_label_set_text_fmt(attRot,gyroSeen&&now-gyroStamp<350?"%+.1f":"--",rot);
 lv_obj_align(attHeel,LV_ALIGN_TOP_LEFT,35,412);lv_obj_align(attPitch,LV_ALIGN_TOP_LEFT,195,412);lv_obj_align(attRot,LV_ALIGN_TOP_LEFT,355,412);
 }else if(p==pages[9]){
 bool valid[]={local,envSeen&&now-envStamp<5000,isfinite(aws),isfinite(sog),fresh(n.depth,now),fresh(n.waypoint,now)};
 for(int i=0;i<6;i++){lv_label_set_text(diagRows[i],valid[i]?"VALID":"LOST");lv_obj_set_style_text_color(diagRows[i],lv_color_hex(tint(valid[i]?0x55e47d:0xff4a52)),0);lv_obj_align(diagRows[i],LV_ALIGN_TOP_RIGHT,-20,75+i*51);}
 lv_label_set_text_fmt(diagRows[6],local?"%u / 3":"--",imuQuality);lv_obj_align(diagRows[6],LV_ALIGN_TOP_RIGHT,-20,381);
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
