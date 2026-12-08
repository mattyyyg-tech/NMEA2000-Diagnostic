// Main compass drawing follows the approved 480x480 V0.13 browser prototype.
// Single RGB565 canvas for geometry; LVGL labels only for supported text glyphs.
// Canvas geometry is independent of LVGL line widget layout and point clipping.
#include "CompassCorner.h"
struct CP {float x,y;};
lv_color_t* compassPixels=nullptr;lv_obj_t* compassCanvas=nullptr;
lv_obj_t *compassNums[12]={},*compassHeelNums[7]={},*compassHeelDir=nullptr,*compassHeading=nullptr,*compassRef=nullptr,*compassHeelValue=nullptr,*compassAws=nullptr,*compassTws=nullptr,*compassWp=nullptr,*compassRelativeWind=nullptr;
lv_obj_t* compassWindUnits[2]={};
lv_obj_t *compassSog=nullptr,*compassPolarPct=nullptr,*compassPolarTarget=nullptr,*compassVmgStatus=nullptr;
constexpr uint32_t CB=AndroidPalette::background,CF=AndroidPalette::speed,CL=AndroidPalette::rim,CM=AndroidPalette::muted,CR=AndroidPalette::port,CG=AndroidPalette::trueWind,CA=AndroidPalette::apparent,CY=AndroidPalette::heading;
CP cp(float a,float r){return {240+r*sinf(a*RAD),208-r*cosf(a*RAD)};}
CP hp(float a){return {240+a*3.82f,443-.017f*a*a};}
void cPixel(int x,int y,lv_color_t c){if(x>=0&&x<480&&y>=0&&y<480)compassPixels[y*480+x]=c;}
void cDisk(CP p,float r,lv_color_t c){int x0=floorf(p.x-r),x1=ceilf(p.x+r),y0=floorf(p.y-r),y1=ceilf(p.y+r);for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){float dx=x-p.x,dy=y-p.y;if(dx*dx+dy*dy<=r*r)cPixel(x,y,c);}}
void cLine(CP a,CP b,float width,lv_color_t c){float dx=b.x-a.x,dy=b.y-a.y;int n=fmaxf(1,ceilf(hypotf(dx,dy)));for(int i=0;i<=n;i++){float t=float(i)/n;cDisk({a.x+dx*t,a.y+dy*t},width*.5f,c);}}
void cRing(CP p,float r,float w,lv_color_t c){float lo=(r-w*.5f)*(r-w*.5f),hi=(r+w*.5f)*(r+w*.5f);int x0=floorf(p.x-r-w),x1=ceilf(p.x+r+w),y0=floorf(p.y-r-w),y1=ceilf(p.y+r+w);for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){float dx=x-p.x,dy=y-p.y,d=dx*dx+dy*dy;if(d>=lo&&d<=hi)cPixel(x,y,c);}}
float cCross(CP a,CP b,CP p){return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);}
void cTriangle(CP a,CP b,CP d,lv_color_t col){int x0=floorf(fminf(a.x,fminf(b.x,d.x))),x1=ceilf(fmaxf(a.x,fmaxf(b.x,d.x))),y0=floorf(fminf(a.y,fminf(b.y,d.y))),y1=ceilf(fmaxf(a.y,fmaxf(b.y,d.y)));for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){CP p{float(x),float(y)};float f=cCross(a,b,p),g=cCross(b,d,p),h=cCross(d,a,p);if((f>=0&&g>=0&&h>=0)||(f<=0&&g<=0&&h<=0))cPixel(x,y,col);}}
void cArrow(float a,float r,bool open,lv_color_t color,lv_color_t bg){CP tip=cp(a,r-33),l=cp(a-4.4f,r),q=cp(a+4.4f,r);cTriangle(tip,l,q,open?bg:color);if(open){cLine(tip,l,4,color);cLine(l,q,4,color);cLine(q,tip,4,color);}}
void cVmgArrow(double angle,lv_color_t fg,lv_color_t bg){
 if(!isfinite(angle))return;
 cTriangle(cp(angle,205),cp(angle-3.5,182),cp(angle+3.5,182),bg);
 cTriangle(cp(angle,202),cp(angle-2.5,185),cp(angle+2.5,185),fg);
}
lv_obj_t* cLabel(lv_obj_t* p,const char* s,const lv_font_t* f,int x,int y,uint32_t col,bool backing=false){auto o=text(p,s,f,x,y,col);if(backing){lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);lv_obj_set_style_bg_color(o,lv_color_hex(CB),0);}return o;}
void cPosition(lv_obj_t* o,CP p){lv_obj_update_layout(o);lv_obj_set_pos(o,int(p.x)-lv_obj_get_width(o)/2,int(p.y)-lv_obj_get_height(o)/2);}
void cText(lv_obj_t* o,const char* s,CP p,uint32_t col){lv_label_set_text(o,s);lv_obj_set_style_text_color(o,lv_color_hex(tint(col)),0);cPosition(o,p);}
void buildMainCompass(lv_obj_t* p){
 lv_obj_set_style_bg_color(p,lv_color_hex(CB),0);
 compassPixels=(lv_color_t*)heap_caps_malloc(480*480*sizeof(lv_color_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(compassPixels){compassCanvas=lv_canvas_create(p);lv_canvas_set_buffer(compassCanvas,compassPixels,480,480,LV_IMG_CF_TRUE_COLOR);lv_obj_set_pos(compassCanvas,0,0);lv_obj_clear_flag(compassCanvas,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(compassCanvas,LV_OBJ_FLAG_GESTURE_BUBBLE);lv_canvas_fill_bg(compassCanvas,lv_color_hex(CB),LV_OPA_COVER);}
 for(int i=0;i<12;i++)compassNums[i]=cLabel(p,"--",i%3==0?&inter_48:&inter_24,240,208,CF,true);
 for(int i=0;i<7;i++){char b[8];snprintf(b,sizeof b,"%d",abs(i-3)*15);auto q=hp((i-3)*15);compassHeelNums[i]=cLabel(p,b,&inter_16,q.x,q.y+28,CF);}
 // No backing rectangles: all corner labels are transparent and outside the full rose envelope.
 auto l=cLabel(p,"APPARENT",&inter_16,48,12,CA);lv_obj_align(l,LV_ALIGN_TOP_LEFT,4,1);
 l=cLabel(p,"TRUE WIND",&inter_16,430,12,CG);lv_obj_align(l,LV_ALIGN_TOP_RIGHT,-4,1);
 compassAws=cLabel(p,"--",&inter_48,48,36,CA);compassTws=cLabel(p,"--",&inter_48,432,36,CG);
 compassWindUnits[0]=cLabel(p,"kn",&inter_16,14,61,CA);
 compassWindUnits[1]=cLabel(p,"kn",&inter_16,466,61,CG);
 for(auto o:{compassAws,compassTws,compassWindUnits[0],compassWindUnits[1]})lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);
 compassHeading=cLabel(p,"--",&inter_96,240,217,CF);
 compassRef=cLabel(p,"NORTH UP",&inter_16,240,270,CM);
 compassWp=cLabel(p,"",&inter_16,240,110,CY);
 compassRelativeWind=cLabel(p,"",&inter_16,240,137,CM);
 cLabel(p,"HEEL",&inter_16,240,292,CM);
 compassHeelValue=cLabel(p,"--",&inter_48,240,318,CF);
 compassHeelDir=cLabel(p,"IMU LOST",&inter_16,240,352,CR);
 cLabel(p,"SOG",&inter_16,52,347,CM);
 compassSog=cLabel(p,"-- kn",&inter_24,59,370,CF);
 compassPolarPct=cLabel(p,"--%",&inter_16,64,391,CM);
 cLabel(p,"ORC TARGET",&inter_16,430,352,CM);
 compassPolarTarget=cLabel(p,"-- kn",&inter_24,430,374,CF);
 cLabel(p,"STW",&inter_16,430,395,CM);
 compassVmgStatus=cLabel(p,"VMG --",&inter_16,240,382,CM);
}
void cWind(lv_obj_t* o,const char* b,bool left){
 auto u=compassWindUnits[left?0:1];lv_label_set_text(o,b);lv_obj_update_layout(u);
 const lv_font_t* fonts[]={&inter_72,&inter_48,&lv_font_montserrat_36,&lv_font_montserrat_32,&lv_font_montserrat_28,&inter_24,&inter_16};
 // Largest readable font whose complete rectangle and unit fit the protected disk.
 int y=20;bool fit=false;
 for(auto f:fonts){
  lv_obj_set_style_text_font(o,f,0);lv_obj_update_layout(o);
  int w=lv_obj_get_width(o),h=lv_obj_get_height(o),x=left?4:476-w;
  int uw=lv_obj_get_width(u),uh=lv_obj_get_height(u),ux=left?4:476-uw,uy=y+h+1;
  if(compassCornerFits(x,y,w,h)&&compassCornerFits(ux,uy,uw,uh)){
   lv_obj_set_pos(o,x,y);lv_obj_set_pos(u,ux,uy);fit=true;break;
  }
 }
 if(!fit){lv_label_set_text(o,"--");lv_obj_set_style_text_font(o,&inter_24,0);lv_obj_update_layout(o);lv_obj_set_pos(o,left?4:476-lv_obj_get_width(o),y);lv_obj_set_pos(u,left?4:476-lv_obj_get_width(u),y+lv_obj_get_height(o)+1);}
}
void drawMainCompass(uint32_t now,const Nav& n,float mag,float aws,float awa,float tws,float twa,bool att){
 float v=variation(n,now),trueH=NAN;
 if(fresh(n.heading,now)&&n.heading.b==0&&isfinite(n.heading.a))trueH=n.heading.a;
 float bt=NAN,bm=NAN;bool wp=fresh(n.waypoint,now);
 if(wp){
  if(n.waypoint.b==0)bt=n.waypoint.a;else if(n.waypoint.b==1)bm=n.waypoint.a;
  if(!isfinite(bt)&&isfinite(bm)&&isfinite(v))bt=convertBearing(bm,1,0,v);
  if(!isfinite(bt)&&fresh(n.position,now))bt=geoBearing(n.position.a,n.position.b,n.waypointLat,n.waypointLon);
 }
 auto mode=chooseRose(mag,trueH,bt,bm,v);
 bool haveHeading=mode.headingUp,magnetic=mode.ref==1,haveHeel=att&&isfinite(displayHeel);
 float h=mode.rotation,bearing=waypointAngle(mode,bt,bm,v);
 float sectorLimit=polarLimit(false),sectorCenter=polarAutoNoGo?guidanceAngle:awa;
 auto targets=ApplesPolar::steering(guidanceWind,guidanceAngle,haveHeading?bearing:NAN,wp);

 if(compassPixels){
  lv_color_t bg=lv_color_hex(tint(CB)),fg=lv_color_hex(tint(CF)),mut=lv_color_hex(tint(CL)),red=lv_color_hex(tint(CR)),green=lv_color_hex(tint(CG)),blue=lv_color_hex(tint(CA)),yellow=lv_color_hex(tint(CY));
  for(int i=0;i<480*480;i++)compassPixels[i]=bg;
  if(isfinite(sectorCenter)&&isfinite(sectorLimit))for(int r=131;r<=181;r+=8)for(int j=0;j<=14;j++)cDisk(cp(sectorCenter-sectorLimit+2.f*sectorLimit*j/14,r),1.9f,red);
  cRing({240,208},203,2,mut);
  for(int i=0;i<72;i++){float a=i*5-(haveHeading?h:0);cLine(cp(a,i%6==0?185:i%2==0?191:196),cp(a,202),i%6==0?3:1.5f,fg);}
  if(haveHeading)cTriangle({240,1},{229,19},{251,19},fg);
  if(isfinite(awa))cArrow(awa,210,false,blue,bg);
  if(isfinite(twa))cArrow(twa,225,true,green,bg);
  if(isfinite(bearing)){auto q=cp(bearing,194);cDisk(q,11,bg);cDisk(q,9,yellow);}
  cVmgArrow(targets.port,fg,bg);cVmgArrow(targets.starboard,fg,bg);
  for(int i=-45;i<45;i++)cLine(hp(i),hp(i+1),14,mut);
  for(int i=-45;i<45;i++)cLine(hp(i),hp(i+1),9,lv_color_hex(tint(0x17232c)));
  for(int a=-45;a<=45;a+=5){CP q=hp(a);cLine({q.x,q.y+9},{q.x,q.y+(a%15==0?19.f:14.f)},2,a<0?red:a>0?green:fg);}
  if(haveHeel){CP q=hp(fmaxf(-45,fminf(45,displayHeel)));cDisk(q,12,mut);cDisk(q,10,fg);cDisk({q.x-3,q.y-3},4,lv_color_hex(tint(CM)));}
  lv_obj_invalidate(compassCanvas);
 }
 static const char* names[]={"N","30","60","E","120","150","S","210","240","W","300","330"};
 char b[32];
 for(int i=0;i<12;i++){auto o=compassNums[i];float a=i*30-(haveHeading?h:0);snprintf(b,sizeof b,"%s",names[i]);lv_obj_set_style_text_font(o,i%3==0?&inter_48:&inter_24,0);lv_obj_set_style_bg_color(o,lv_color_hex(tint(CB)),0);cText(o,b,cp(a,164),i==0?CR:CF);hide(o,distanceMode&&i%3);}
 if(isfinite(aws))snprintf(b,sizeof b,"%.1f",aws*KNOTS);else strcpy(b,"--");cWind(compassAws,b,true);lv_obj_set_style_text_color(compassAws,lv_color_hex(tint(isfinite(aws)?CA:CM)),0);
 if(isfinite(tws))snprintf(b,sizeof b,"%.1f",tws*KNOTS);else strcpy(b,"--");cWind(compassTws,b,false);lv_obj_set_style_text_color(compassTws,lv_color_hex(tint(isfinite(tws)?CG:CM)),0);
 if(haveHeading)snprintf(b,sizeof b,"%03d°",int(lroundf(wrap(h)))%360);else strcpy(b,"--");cText(compassHeading,b,{240,217},CY);
 cText(compassRef,haveHeading?(magnetic?"MAGNETIC":"TRUE"):(magnetic?"NORTH UP - MAGNETIC":"NORTH UP - TRUE"),{240,270},CM);
 if(wp&&isfinite(bearing))snprintf(b,sizeof b,"WP %03d° %c",int(lroundf(roseWrap(bearing+h)))%360,magnetic?'M':'T');else strcpy(b,wp?"WP: REFERENCE UNAVAILABLE":"");cText(compassWp,b,{240,110},CY);hide(compassWp,!wp);
 if(!haveHeading){char ab[12],tb[12];if(isfinite(awa))snprintf(ab,sizeof ab,"%03d",int(lroundf(roseWrap(awa)))%360);else strcpy(ab,"--");if(isfinite(twa))snprintf(tb,sizeof tb,"%03d",int(lroundf(roseWrap(twa)))%360);else strcpy(tb,"--");snprintf(b,sizeof b,"ARROWS REL TO BOW%s",trueWindEstimated?" / TWA EST":"");cText(compassRelativeWind,b,{240,137},CM);}if(haveHeading&&trueWindEstimated)cText(compassRelativeWind,"TRUE WIND: STATIONARY EST.",{240,137},CM);hide(compassRelativeWind,haveHeading&&!trueWindEstimated);
 if(haveHeel)snprintf(b,sizeof b,"%.1f°",fabsf(displayHeel));else strcpy(b,"--");cText(compassHeelValue,b,{240,318},CF);
 cText(compassHeelDir,haveHeel?(displayHeel<-.1f?"PORT":displayHeel>.1f?"STARBOARD":"LEVEL"):"IMU LOST",{240,352},haveHeel?CM:CR);
 if(fresh(n.gps,now)&&isfinite(n.gps.b))snprintf(b,sizeof b,"%.1f kn",n.gps.b*KNOTS);else strcpy(b,"-- kn");
 cText(compassSog,b,{59,370},CF);
 polarPerformanceText(b,sizeof b);cText(compassPolarPct,b,{64,391},CM);
 if(isfinite(targets.port)||isfinite(targets.starboard))snprintf(b,sizeof b,"%s%s",wp?"WP VMG":"POLAR VMG",polarWaterBasis?"":" EST.");else snprintf(b,sizeof b,"VMG UNAVAILABLE");
 cText(compassVmgStatus,b,{240,382},CM);
 if(isfinite(polarTarget))snprintf(b,sizeof b,"%.1f kn",polarTarget);else strcpy(b,"-- kn");
 cText(compassPolarTarget,b,{430,374},CF);
}
