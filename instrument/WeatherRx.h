#pragma once
#include <cmath>
#include <cstdint>
namespace WeatherRx {
struct Reading{float temp=NAN,rh=NAN,pressure=NAN,dew=NAN;};
inline uint32_t le(const uint8_t*b,int n){uint32_t v=0;for(int i=0;i<n;i++)v|=uint32_t(b[i])<<(8*i);return v;}
inline float temperature(uint32_t v,float scale){float t=v*scale-273.15f;return t>=-55&&t<=100?t:NAN;}
inline float humidity(uint32_t v){float h=int16_t(v)*.004f;return h>=0&&h<=100?h:NAN;}
inline float pressure(uint32_t v,float scale){float p=v*scale;return p>=300&&p<=1100?p:NAN;}
inline void assignTemperature(Reading&r,unsigned source,float t){if(source==1||source==2||source==4)r.temp=t;else if(source==9)r.dew=t;}
inline Reading decode(uint32_t p,const uint8_t*b,int len){
 Reading r;if(!b||len<8)return r;
 switch(p){
 case 130310:r.temp=temperature(le(b+3,2),.01f);r.pressure=pressure(le(b+5,2),1.f);break;
 case 130311:assignTemperature(r,b[1]&63,temperature(le(b+2,2),.01f));if((b[1]>>6)<=1)r.rh=humidity(le(b+4,2));r.pressure=pressure(le(b+6,2),1.f);break;
 case 130312:assignTemperature(r,b[2],temperature(le(b+3,2),.01f));break;
 case 130313:if(b[2]<=1)r.rh=humidity(le(b+3,2));break;
 case 130314:if(b[2]==0)r.pressure=pressure(le(b+3,4),.001f);break;
 case 130316:assignTemperature(r,b[2],temperature(le(b+3,3),.001f));break;
 }
 return r;
}
inline float choose(float local,float network){return std::isfinite(local)?local:network;}
}
