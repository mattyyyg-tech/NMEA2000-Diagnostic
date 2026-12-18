#pragma once
#include <cmath>
#include <stdint.h>
struct RoseMode {bool headingUp;uint8_t ref;float rotation;};
inline float roseWrap(float a){if(!std::isfinite(a))return NAN;float v=fmodf(a,360.f);return v<0?v+360:v;}
inline float convertBearing(float b,uint8_t from,uint8_t to,float variation){
 if(!std::isfinite(b)||from>1||to>1)return NAN;
 if(from==to)return roseWrap(b);
 return std::isfinite(variation)?roseWrap(b+(from==1?variation:-variation)):NAN;
}
inline RoseMode chooseRose(float magnetic,float trueHeading,float trueBearing,float magBearing,float variation){
 if(std::isfinite(magnetic))return {true,1,roseWrap(magnetic)};
 if(std::isfinite(trueHeading))return {true,0,roseWrap(trueHeading)};
 if(!std::isfinite(trueBearing)&&std::isfinite(magBearing)&&!std::isfinite(variation))return {false,1,0};
 return {false,0,0};
}
inline float waypointAngle(RoseMode rose,float trueBearing,float magBearing,float variation){
 float b=rose.ref==0?trueBearing:magBearing;
 if(!std::isfinite(b))b=convertBearing(rose.ref==0?magBearing:trueBearing,1-rose.ref,rose.ref,variation);
 return roseWrap(b-rose.rotation);
}
inline float geoBearing(float lat,float lon,float destLat,float destLon){
 if(!std::isfinite(lat)||!std::isfinite(lon)||!std::isfinite(destLat)||!std::isfinite(destLon)||fabs(lat)>90||fabs(destLat)>90||fabs(lon)>180||fabs(destLon)>180)return NAN;
 constexpr double r=.017453292519943295;
 double a=lat*r,b=destLat*r,d=(double(destLon)-lon)*r;
 double y=sin(d)*cos(b),x=cos(a)*sin(b)-sin(a)*cos(b)*cos(d);
 if(hypot(x,y)<1e-9)return NAN;
 return roseWrap(atan2(y,x)/r);
}
inline uint32_t wpU32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint16_t wpU16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
struct WaypointFields {float bearing,lat,lon;uint8_t ref;uint32_t id;bool valid;};
inline WaypointFields decode129284(const uint8_t* b,int n){
 WaypointFields w={NAN,NAN,NAN,255,0xffffffffu,false};
 if(!b||n<34)return w;
 w.ref=b[5]&3;w.id=wpU32(b+20);
 uint16_t a=wpU16(b+14);if(a<=62832&&w.ref<=1)w.bearing=roseWrap(a*.0001f*57.295779513f);
 int32_t lat=int32_t(wpU32(b+24)),lon=int32_t(wpU32(b+28));
 if(lat>=-900000000&&lat<=900000000&&lon>=-1800000000&&lon<=1800000000){w.lat=lat*1e-7;w.lon=lon*1e-7;}
 w.valid=std::isfinite(w.bearing)||(w.id<0xfffffffdU&&std::isfinite(w.lat)&&std::isfinite(w.lon));
 return w;
}

/* Display-only waypoint cache: independent bearing/coordinate freshness.
   Navigation termination and destination changes invalidate the old target. */
struct WaypointView {float bearing;uint8_t ref;bool active,held;};
struct WaypointDisplayCache {
 static constexpr uint32_t freshMs=5000,holdMs=120000;
 uint8_t source=255,ref=255;
 uint32_t id=0xffffffffu,generation=0,bearingAt=0,positionAt=0;
 float bearing=NAN,lat=NAN,lon=NAN;
 static bool recent(uint32_t now,uint32_t at,uint32_t limit){return uint32_t(now-at)<limit;}
 bool hasBearing(uint32_t now,uint32_t limit)const{return std::isfinite(bearing)&&ref<=1&&recent(now,bearingAt,limit);}
 bool hasPosition(uint32_t now,uint32_t limit)const{return std::isfinite(lat)&&std::isfinite(lon)&&recent(now,positionAt,limit);}
 bool active(uint32_t now)const{return hasBearing(now,holdMs)||hasPosition(now,holdMs);}
 void clear(){++generation;source=ref=255;id=0xffffffffu;bearing=lat=lon=NAN;bearingAt=positionAt=0;}
 void accept(WaypointFields w,uint8_t src,uint32_t now){
  bool known=w.id<0xfffffffdU,coords=std::isfinite(w.lat)&&std::isfinite(w.lon);
  bool direct=std::isfinite(w.bearing)&&w.ref<=1;
  // Ignore other talkers while the selected route still has usable data.
  if(source!=255&&src!=source&&active(now))return;
  if(!w.valid&&!known)return;
  if(source!=src||!active(now)||(known&&id!=0xffffffffu&&w.id!=id)||
    (coords&&hasPosition(now,holdMs)&&(w.lat!=lat||w.lon!=lon))){
   clear();source=src;
  }
  if(known)id=w.id;
  if(direct){bearing=w.bearing;ref=w.ref;bearingAt=now;}
  if(coords&&w.valid){lat=w.lat;lon=w.lon;positionAt=now;}
 }
 void terminate(uint8_t src){if(src==source)clear();}
 WaypointView view(uint32_t now,float ownLat,float ownLon,bool ownHeld=false)const{
  if(hasBearing(now,freshMs))return {bearing,ref,true,false};
  if(hasPosition(now,holdMs)){
   float b=geoBearing(ownLat,ownLon,lat,lon);
   if(std::isfinite(b))return {b,0,true,ownHeld||!hasPosition(now,freshMs)};
  }
  if(hasBearing(now,holdMs))return {bearing,ref,true,true};
  return {NAN,255,active(now),false};
 }
};
struct WaypointRoseChoice {RoseMode mode;bool local;};
inline WaypointRoseChoice chooseWaypointRose(float mag,float trueH,float bt,float bm,float variation,float local,bool aligned){
 const bool target=std::isfinite(bt)||std::isfinite(bm);
 // Prefer a verified heading in the same reference as the waypoint, when possible.
 if(target){
  if(aligned&&std::isfinite(local)&&std::isfinite(waypointAngle({true,1,local},bt,bm,variation)))
   return {{true,1,roseWrap(local)},true};
  if(std::isfinite(mag)&&std::isfinite(waypointAngle({true,1,mag},bt,bm,variation)))
   return {{true,1,roseWrap(mag)},false};
  if(std::isfinite(trueH)&&std::isfinite(waypointAngle({true,0,trueH},bt,bm,variation)))
   return {{true,0,roseWrap(trueH)},false};
 }
 // Heading has priority: an unmatched waypoint must never force a valid heading
 // into north-up. Show the raw waypoint bearing separately when no safe conversion exists.
 if(aligned&&std::isfinite(local))return {{true,1,roseWrap(local)},true};
 if(std::isfinite(mag))return {{true,1,roseWrap(mag)},false};
 if(std::isfinite(trueH))return {{true,0,roseWrap(trueH)},false};
 // Local unaligned data is a clearly labelled display-only preview, not a nav source.
 if(std::isfinite(local))return {{true,1,roseWrap(local)},true};
 return {chooseRose(NAN,NAN,bt,bm,variation),false};
}

// Estimated display guidance may use an aligned local heading; never a held or unaligned sample.
inline bool vmgHeadingReady(WaypointRoseChoice choice,bool aligned,bool headingHeld,bool variationHeld,bool waypointHeld,bool windHeld,bool waypointActive,float relativeBearing){
 return choice.mode.headingUp&&(!choice.local||aligned)&&!headingHeld&&!variationHeld&&!waypointHeld&&!windHeld&&(!waypointActive||std::isfinite(relativeBearing));
}
