#pragma once
#include <cmath>
#include <cstdint>
namespace STHeading {
inline float wrap(float a){float v=std::fmod(a,360.0f);return v<0?v+360:v;}
inline bool fresh(uint32_t now,uint32_t stamp){return stamp!=0 && uint32_t(now-stamp)<350;}
inline float offset(uint32_t packed,unsigned mount){
 return (packed&0xff000000u)==0x29000000u&&((packed>>16)&255u)==mount&&(packed&0xffffu)<=3600u?
 (int(packed&0xffffu)-1800)*0.1f:NAN;
}
template<class V> float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
template<class V> V mul(V a,float k){return {a.x*k,a.y*k,a.z*k};}
template<class V> V sub(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
template<class V> V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
template<class V> float heading(V m,V up,V forward){
 float field=std::sqrt(dot(m,m)),g=std::sqrt(dot(up,up));
 if(!std::isfinite(field)||field<15||field>100||!std::isfinite(g)||g<0.8f||g>1.2f)return NAN;
 up=mul(up,1/g);
 V north=sub(m,mul(up,dot(m,up)));
 if(std::sqrt(dot(north,north))<5)return NAN;
 V east=cross(north,up);
 float x=dot(forward,east),y=dot(forward,north);
 if(!std::isfinite(x)||!std::isfinite(y)||std::hypot(x,y)<5)return NAN;
 return wrap(std::atan2(x,y)*57.29577951308232f);
}
inline float aligned(float raw,float offset){return std::isfinite(raw)?wrap(raw+(std::isfinite(offset)?offset:0)):NAN;}
}
