#pragma once
#include <cmath>
#include <cstdint>
namespace DisplayBuffer {
// Presentation only. Never use a synthetic display timestamp for logs, alarms or transmission.
constexpr uint32_t FastHold=15000, DepthHold=10000, WaypointHold=120000, WeatherHold=120000;
inline bool recent(uint32_t now,uint32_t at,uint32_t limit){return uint32_t(now-at)<limit;}
inline float wrap(float a){float b=std::fmod(a,360.f);return b<0?b+360:b;}
inline float filtered(float previous,float next,float dt,float seconds,bool circular){
 if(!std::isfinite(next))return NAN;
 if(!std::isfinite(previous)||seconds<=0)return circular?wrap(next):next;
 const float delta=circular?std::remainder(next-previous,360.f):next-previous;
 const float value=previous+delta*dt/(dt+seconds);
 return circular?wrap(value):value;
}
struct Hold {
 float value=NAN;uint32_t at=0;bool seen=false;
 void clear(){value=NAN;seen=false;}
 void set(float v,uint32_t stamp){if(std::isfinite(v)){value=v;at=stamp;seen=true;}}
 float get(uint32_t now,uint32_t timeout)const{return seen&&recent(now,at,timeout)?value:NAN;}
};
struct Filter {
 float value=NAN;
 float step(float input,float dt,float seconds,bool circular=false){
  value=filtered(value,input,dt,seconds,circular);return value;
 }
 void clear(){value=NAN;}
};
// Board orientations: 0-7 preserve old firmware selector IDs. Remaining
// combinations support all orthogonal physical mounts (including component-side down).
struct Axis{float x,y,z;};
struct Mount{Axis forward,up;};
inline Mount mounting(unsigned i){
 static const Mount m[]={
 {{0,1,0},{0,0,1}},{{1,0,0},{0,0,1}},{{0,-1,0},{0,0,1}},{{-1,0,0},{0,0,1}},
 {{0,0,1},{0,1,0}},{{0,0,-1},{0,1,0}},{{0,0,1},{0,-1,0}},{{0,0,-1},{0,-1,0}},
 {{0,1,0},{0,0,-1}},{{1,0,0},{0,0,-1}},{{0,-1,0},{0,0,-1}},{{-1,0,0},{0,0,-1}},
 {{1,0,0},{0,1,0}},{{-1,0,0},{0,1,0}},{{1,0,0},{0,-1,0}},{{-1,0,0},{0,-1,0}},
 {{0,0,1},{1,0,0}},{{0,0,-1},{1,0,0}},{{0,1,0},{1,0,0}},{{0,-1,0},{1,0,0}},
 {{0,0,1},{-1,0,0}},{{0,0,-1},{-1,0,0}},{{0,1,0},{-1,0,0}},{{0,-1,0},{-1,0,0}}};
 return m[i<24?i:0];
}
inline Axis cross(Axis a,Axis b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline bool equal(Axis a,Axis b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
inline Axis axis(unsigned i){static const Axis a[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};return a[i<6?i:0];}
inline unsigned axisIndex(Axis a){for(unsigned i=0;i<6;i++)if(equal(a,axis(i)))return i;return 6;}
inline int mountFromUpRight(unsigned up,unsigned right){
 if(up>=6||right>=6)return -1;
 for(unsigned i=0;i<24;i++){
  auto m=mounting(i);
  if(equal(m.up,axis(up))&&equal(cross(m.forward,m.up),axis(right)))return int(i);
 }
 return -1;
}
}
