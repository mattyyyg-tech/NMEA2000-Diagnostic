#pragma once
#include <stdint.h>
#include <math.h>
struct WindFields {bool apparent;float speed,angle;uint8_t reference;};
inline uint16_t windU16(const uint8_t* b){return uint16_t(b[0])|(uint16_t(b[1])<<8);}
inline WindFields decodeWind130306(const uint8_t* b,int n){
 if(!b||n<6)return {false,NAN,NAN,255};
 uint8_t ref=b[5]&7;
 if(ref!=2)return {false,NAN,NAN,ref};
 uint16_t speed=windU16(b+1),angle=windU16(b+3);
 return {true,speed<65533?speed*.01f:NAN,angle<=62832?fmodf(angle*.0001f*57.295779513f,360.f):NAN,ref};
}

// Keep independent true-wind samples; they must never overwrite apparent wind.
inline WindFields decodeRelativeTrueWind130306(const uint8_t* b,int n){
 if(!b||n<6)return {false,NAN,NAN,255};
 uint8_t ref=b[5]&7;
 if(ref!=3&&ref!=4)return {false,NAN,NAN,ref};
 uint16_t speed=windU16(b+1),angle=windU16(b+3);
 return {false,speed<65533?speed*.01f:NAN,angle<=62832?fmodf(angle*.0001f*57.295779513f,360.f):NAN,ref};
}
