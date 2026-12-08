// AIS list membership is frozen to the last actual plot, including the selected range.
// Dynamic values for those identities are refreshed without changing list membership or scroll.
MarineAisInfo* aisRows=nullptr;int aisRowCount=0;float aisListRange=0;uint32_t aisPlotStamp=0;
lv_obj_t *aisListPage=nullptr,*aisDetailPage=nullptr,*aisListBody=nullptr,*aisDetailBody=nullptr,*aisListTitle=nullptr,*aisListFoot=nullptr;
lv_obj_t* aisNames[AIS_MAX_TARGETS]={};lv_obj_t* aisValues[25]={};lv_obj_t *aisDetailName=nullptr,*aisDetailMmsi=nullptr,*aisDetailStatus=nullptr;
int aisSelection=-1;uint32_t aisListRefresh=0;
float aisOwnLat=NAN,aisOwnLon=NAN,aisOwnCog=NAN,aisOwnSog=NAN;
void aisOpenList(lv_event_t*);
void aisBackPlot(lv_event_t*){lv_scr_load(pages[3]);if(aisListBody)lv_obj_clean(aisListBody);if(aisDetailPage){lv_obj_del(aisDetailPage);aisDetailPage=nullptr;}aisRowCount=0;}
void aisBackList(lv_event_t*){lv_scr_load(aisListPage);}
void aisPageBase(lv_obj_t* p){lv_obj_set_style_bg_color(p,lv_color_black(),0);lv_obj_set_style_bg_opa(p,LV_OPA_COVER,0);lv_obj_set_style_pad_all(p,0,0);lv_obj_clear_flag(p,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);}
lv_obj_t* aisHeaderButton(lv_obj_t* p,const char* label,lv_event_cb_t cb){
 auto b=lv_btn_create(p);lv_obj_set_pos(b,8,8);lv_obj_set_size(b,88,48);lv_obj_add_event_cb(b,cb,LV_EVENT_CLICKED,nullptr);
 auto l=lv_label_create(b);lv_label_set_text(l,label);lv_obj_set_style_text_font(l,&inter_24,0);lv_obj_center(l);return b;
}
lv_obj_t* aisBody(lv_obj_t* p,int y,int h){
 auto b=lv_obj_create(p);lv_obj_remove_style_all(b);lv_obj_set_pos(b,0,y);lv_obj_set_size(b,480,h);lv_obj_set_style_bg_color(b,lv_color_black(),0);lv_obj_set_style_bg_opa(b,LV_OPA_COVER,0);
 lv_obj_set_scroll_dir(b,LV_DIR_VER);lv_obj_set_scrollbar_mode(b,LV_SCROLLBAR_MODE_AUTO);lv_obj_set_flex_flow(b,LV_FLEX_FLOW_COLUMN);lv_obj_set_style_pad_row(b,2,0);lv_obj_clear_flag(b,LV_OBJ_FLAG_SCROLL_CHAIN_VER);return b;
}
void aisTitle(lv_obj_t* l,const MarineAisInfo& t){lv_label_set_text(l,t.name[0]?t.name:"UNKNOWN VESSEL");}
void aisFmt(lv_obj_t* l,float n,const char* fmt){char b[48];if(isfinite(n))snprintf(b,sizeof b,fmt,n);else strcpy(b,"Not received");lv_label_set_text(l,b);}
const char* aisShipType(unsigned t){
 if(t==30)return "Fishing";if(t==31||t==32)return "Towing";if(t==36)return "Sailing";if(t==37)return "Pleasure craft";if(t==50)return "Pilot";if(t==51)return "Search and rescue";if(t==52)return "Tug";if(t==53)return "Port tender";if(t>=60&&t<=69)return "Passenger";if(t>=70&&t<=79)return "Cargo";if(t>=80&&t<=89)return "Tanker";return nullptr;
}
const char* aisNavStatus(unsigned n){static const char* v[]={"Under way, engine","At anchor","Not under command","Restricted manoeuvrability","Constrained by draught","Moored","Aground","Fishing","Under sail"};return n<9?v[n]:nullptr;}
void aisDetailRow(const char* name,int index){
 auto r=lv_obj_create(aisDetailBody);lv_obj_remove_style_all(r);lv_obj_set_size(r,476,42);lv_obj_set_style_bg_color(r,lv_color_hex(0x10191f),0);lv_obj_set_style_bg_opa(r,LV_OPA_COVER,0);lv_obj_clear_flag(r,LV_OBJ_FLAG_SCROLLABLE);
 auto l=text(r,name,&inter_16,112,21,0xaab8c5);lv_obj_align(l,LV_ALIGN_LEFT_MID,12,0);
 auto v=text(r,"--",&inter_24,352,21);lv_obj_set_width(v,275);lv_label_set_long_mode(v,LV_LABEL_LONG_SCROLL_CIRCULAR);lv_obj_set_style_text_align(v,LV_TEXT_ALIGN_RIGHT,0);lv_obj_align(v,LV_ALIGN_RIGHT_MID,-10,0);aisValues[index]=v;
}
void aisDetailTile(lv_obj_t* row,const char* name,int index,int x){
 auto tile=lv_obj_create(row);lv_obj_remove_style_all(tile);lv_obj_set_size(tile,231,88);lv_obj_set_pos(tile,x,0);lv_obj_set_style_bg_color(tile,lv_color_hex(0x10191f),0);lv_obj_set_style_bg_opa(tile,LV_OPA_COVER,0);lv_obj_clear_flag(tile,LV_OBJ_FLAG_SCROLLABLE);
 text(tile,name,&inter_16,115,18,0xaab8c5);aisValues[index]=text(tile,"--",&inter_48,115,55,index<2?0x42b4ff:0xffffff);
}
void aisBuildDetails(){
 aisDetailPage=lv_obj_create(nullptr);aisPageBase(aisDetailPage);aisHeaderButton(aisDetailPage,"< LIST",aisBackList);text(aisDetailPage,"VESSEL DETAILS",&inter_24,285,32);
 aisDetailBody=aisBody(aisDetailPage,65,370);
 auto name=lv_obj_create(aisDetailBody);lv_obj_remove_style_all(name);lv_obj_set_size(name,476,66);lv_obj_clear_flag(name,LV_OBJ_FLAG_SCROLLABLE);
 aisDetailName=text(name,"--",&inter_24,238,20);lv_obj_set_width(aisDetailName,452);lv_label_set_long_mode(aisDetailName,LV_LABEL_LONG_SCROLL_CIRCULAR);lv_obj_set_style_text_align(aisDetailName,LV_TEXT_ALIGN_CENTER,0);lv_obj_align(aisDetailName,LV_ALIGN_TOP_MID,0,5);
 aisDetailMmsi=text(name,"--",&inter_16,238,49,0xaab8c5);
 for(int i=0;i<2;i++){auto r=lv_obj_create(aisDetailBody);lv_obj_remove_style_all(r);lv_obj_set_size(r,476,90);lv_obj_clear_flag(r,LV_OBJ_FLAG_SCROLLABLE);aisDetailTile(r,i?"SOG (kn)":"CPA (NM)",2*i,5);aisDetailTile(r,i?"COG (true)":"TCPA (min)",2*i+1,240);}
 const char* rows[]={"Distance (NM)","Bearing (true)","Heading (true)","Rate of turn (deg/s)","Position age","Navigation status","Latitude","Longitude","AIS class","Vessel type","Call sign","IMO","Length (m)","Beam (m)","Draught (m)","Destination","ETA (UTC)","Position accuracy","RAIM","Ref from bow (m)","Ref from stbd (m)"};
 for(int i=0;i<21;i++)aisDetailRow(rows[i],i+4);
 auto footer=text(aisDetailPage,"CPA assumes unchanged course and speed",&inter_16,240,466,0xaab8c5);
 aisDetailStatus=text(aisDetailPage,"--",&inter_16,240,443,0xffbb45);
}
void aisShowDetail(lv_event_t* e){int i=int(intptr_t(lv_event_get_user_data(e)));if(i<0||i>=aisRowCount)return;aisSelection=i;if(!aisDetailPage)aisBuildDetails();lv_obj_scroll_to_y(aisDetailBody,0,LV_ANIM_OFF);aisListRefresh=0;lv_scr_load(aisDetailPage);}
void aisBuildList(){
 aisRows=psArray<MarineAisInfo>(AIS_MAX_TARGETS);
 aisListPage=lv_obj_create(nullptr);aisPageBase(aisListPage);aisHeaderButton(aisListPage,"< AIS",aisBackPlot);
 text(aisListPage,"VESSEL LIST",&inter_24,246,31);aisListTitle=text(aisListPage,"--",&inter_16,434,31,0x55e47d);aisListBody=aisBody(aisListPage,66,366);aisListFoot=text(aisListPage,"--",&inter_16,240,458,0x55e47d);
}
void aisOpenList(lv_event_t*){
 aisRowCount=aisRows?marine_ais_snapshot(3,aisRows,AIS_MAX_TARGETS,&aisListRange,&aisPlotStamp):0;
 if(aisRowCount<0)aisRowCount=0;
 for(int i=1;i<aisRowCount;i++){MarineAisInfo t=aisRows[i];int j=i;while(j>0&&aisRows[j-1].distance>t.distance){aisRows[j]=aisRows[j-1];j--;}aisRows[j]=t;}
 lv_obj_clean(aisListBody);memset(aisNames,0,sizeof aisNames);
 char b[80];snprintf(b,sizeof b,"%g NM",aisListRange);lv_label_set_text(aisListTitle,b);lv_obj_align(aisListTitle,LV_ALIGN_TOP_RIGHT,-8,22);
 snprintf(b,sizeof b,"%d plotted targets - nearest first",aisRowCount);lv_label_set_text(aisListFoot,b);center(aisListFoot,458);
 if(!aisRowCount){auto l=lv_label_create(aisListBody);lv_label_set_text(l,"No visible targets");lv_obj_set_style_text_font(l,&inter_24,0);}
 for(int i=0;i<aisRowCount;i++){
  auto r=lv_btn_create(aisListBody);lv_obj_set_size(r,476,74);lv_obj_set_style_radius(r,0,0);lv_obj_set_style_bg_color(r,lv_color_hex(0x10191f),0);lv_obj_set_style_pad_all(r,0,0);
  lv_obj_add_event_cb(r,aisShowDetail,LV_EVENT_CLICKED,(void*)intptr_t(i));auto l=lv_label_create(r);aisNames[i]=l;lv_obj_set_style_text_font(l,&inter_24,0);lv_obj_set_width(l,416);lv_label_set_long_mode(l,LV_LABEL_LONG_DOT);aisTitle(l,aisRows[i]);lv_obj_set_pos(l,14,8);
  snprintf(b,sizeof b,"MMSI: %s",aisRows[i].mmsi[0]?aisRows[i].mmsi:"Not received");l=lv_label_create(r);lv_label_set_text(l,b);lv_obj_set_style_text_font(l,&inter_16,0);lv_obj_set_style_text_color(l,lv_color_hex(0xaab8c5),0);lv_obj_set_pos(l,14,43);
  l=lv_label_create(r);lv_label_set_text(l,">");lv_obj_set_style_text_font(l,&inter_24,0);lv_obj_align(l,LV_ALIGN_RIGHT_MID,-10,0);
 }
 lv_obj_scroll_to_y(aisListBody,0,LV_ANIM_OFF);aisListRefresh=0;lv_scr_load(aisListPage);
}
void aisRangeBearing(float lat,float lon,float tl,float tn,float& range,float& bearing){
 range=bearing=NAN;if(!isfinite(lat)||!isfinite(lon)||!isfinite(tl)||!isfinite(tn))return;
 double a=lat*RAD,b=tl*RAD,dl=(tn-lon)*RAD,dp=b-a;
 double x=sin(dp/2)*sin(dp/2)+cos(a)*cos(b)*sin(dl/2)*sin(dl/2);
 range=2*6371000.0/1852.0*asin(sqrt(fmax(0.,fmin(1.,x))));bearing=wrap(atan2(sin(dl)*cos(b),cos(a)*sin(b)-sin(a)*cos(b)*cos(dl))/RAD);
}
void aisTick(uint32_t now,float lat,float lon,float cog,float sog){
 auto page=lv_scr_act();if(page!=aisListPage&&page!=aisDetailPage)return;if(aisListRefresh&&now-aisListRefresh<1000)return;aisListRefresh=now;
 if(page==aisListPage){for(int i=0;i<aisRowCount;i++){MarineAisInfo t;if(marine_ais_lookup(aisRows[i].id,&t)&&t.name[0])aisTitle(aisNames[i],t);}return;}
 if(aisSelection<0||aisSelection>=aisRowCount)return;
 MarineAisInfo t;bool found=marine_ais_lookup(aisRows[aisSelection].id,&t);if(!found)t=aisRows[aisSelection];
 uint32_t age=now-t.position_ms;bool timely=found&&age<=60000;
 float d=NAN,b=NAN;aisRangeBearing(lat,lon,t.lat,t.lon,d,b);
 auto c=timely?aisCpa(d,b,sog,cog,t.sog,t.cog):AisCpa{NAN,NAN,false,false,false};
 aisTitle(aisDetailName,t);char buf[96];snprintf(buf,sizeof buf,"MMSI: %s",t.mmsi[0]?t.mmsi:"Not received");lv_label_set_text(aisDetailMmsi,buf);lv_obj_align(aisDetailMmsi,LV_ALIGN_BOTTOM_MID,0,-3);
 for(int i=0;i<4;i++){float v=i==0?c.distanceNm:i==1?c.minutes:i==2?t.sog:t.cog;if(i>=2&&!timely)v=NAN;if(isfinite(v))snprintf(buf,sizeof buf,i==0?"%.2f":i==3?"%03.0f°":"%.1f",v);else strcpy(buf,"--");lv_label_set_text(aisValues[i],buf);lv_obj_set_style_text_font(aisValues[i],strlen(buf)>6?&inter_24:&inter_48,0);center(aisValues[i],55);lv_obj_align(aisValues[i],LV_ALIGN_BOTTOM_MID,0,-5);}
 lv_obj_set_style_text_color(aisValues[0],lv_color_hex(c.valid&&c.distanceNm<.5&&c.minutes<=30?0xffbb45:0x42b4ff),0);
 aisFmt(aisValues[4],timely?d:NAN,"%.2f");aisFmt(aisValues[5],timely?b:NAN,"%03.0f°");aisFmt(aisValues[6],timely?t.heading:NAN,"%03.0f°");aisFmt(aisValues[7],timely?t.rot:NAN,"%+.2f");
 snprintf(buf,sizeof buf,"%lu s%s",(unsigned long)(age/1000),timely?"":" (stale)");lv_label_set_text(aisValues[8],buf);
 const char* ns=aisNavStatus(t.navStatus);lv_label_set_text(aisValues[9],ns?ns:"Not received");
 aisFmt(aisValues[10],t.lat,"%.5f");aisFmt(aisValues[11],t.lon,"%.5f");
 lv_label_set_text(aisValues[12],t.cls==1?"Class A":t.cls==2?"Class B":"Not received");const char* ty=aisShipType(t.shipType);if(ty)lv_label_set_text(aisValues[13],ty);else if(t.shipType!=255&&t.shipType!=0){snprintf(buf,sizeof buf,"Type %u",t.shipType);lv_label_set_text(aisValues[13],buf);}else lv_label_set_text(aisValues[13],"Not received");
 lv_label_set_text(aisValues[14],t.callsign[0]?t.callsign:"Not received");if(t.imo&&t.imo!=0xffffffffu){snprintf(buf,sizeof buf,"%lu",(unsigned long)t.imo);lv_label_set_text(aisValues[15],buf);}else lv_label_set_text(aisValues[15],"Not received");
 aisFmt(aisValues[16],t.length,"%.1f");aisFmt(aisValues[17],t.beam,"%.1f");aisFmt(aisValues[18],t.draught,"%.1f");lv_label_set_text(aisValues[19],t.destination[0]?t.destination:"Not received");
 if(t.etaDate<65533&&isfinite(t.etaTime)&&t.etaTime>=0&&t.etaTime<86400){time_t ts=(time_t)t.etaDate*86400+(time_t)t.etaTime;struct tm tmv;if(gmtime_r(&ts,&tmv)){strftime(buf,sizeof buf,"%d %b %H:%M",&tmv);lv_label_set_text(aisValues[20],buf);}else lv_label_set_text(aisValues[20],"Not received");}else lv_label_set_text(aisValues[20],"Not received");
 lv_label_set_text(aisValues[21],t.accuracy==255?"Not received":t.accuracy?"High":"Low");lv_label_set_text(aisValues[22],t.raim==255?"Not received":t.raim?"Yes":"No");aisFmt(aisValues[23],t.refBow,"%.1f");aisFmt(aisValues[24],t.refStbd,"%.1f");
 lv_label_set_text(aisDetailStatus,!timely?"STALE / TARGET LOST - CPA UNAVAILABLE":!isfinite(d)?"OWN GPS LOST - CPA UNAVAILABLE":c.parallel?"NO RELATIVE MOTION":!c.valid?"CPA DATA UNAVAILABLE":c.receding?"OPENING / CPA NOW":c.minutes>180?"LONG-RANGE ESTIMATE":"LIVE REPORT - ESTIMATED CPA");center(aisDetailStatus,443);
}
