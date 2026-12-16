#pragma once
#include <cmath>
#include <cstdint>
namespace SensorTx {
struct Sample{bool enabled,outside;uint32_t headingAt,attAt,rotAt,envAt;float heading,pitch,heel,rot,temp,rh,pressure;};
inline bool fresh(uint32_t now,uint32_t at,uint32_t age){return at!=0&&uint32_t(now-at)<age;}
inline int clampOffset(int v){return v<-150?-150:v>150?150:v;}
inline float temperature(float raw,int tenths){return std::isfinite(raw)?raw+clampOffset(tenths)*0.1f:NAN;}
inline float dewPoint(float t,float rh){if(!std::isfinite(t)||!std::isfinite(rh)||t<-55||t>100||rh<=0||rh>100)return NAN;float g=std::log(rh/100.f)+17.62f*t/(243.12f+t);return 243.12f*g/(17.62f-g);}
inline bool headingOK(const Sample&s,uint32_t now){return s.enabled&&fresh(now,s.headingAt,350)&&std::isfinite(s.heading)&&s.heading>=0&&s.heading<360;}
inline bool attitudeOK(const Sample&s,uint32_t now){return s.enabled&&fresh(now,s.attAt,350)&&std::isfinite(s.pitch)&&std::fabs(s.pitch)<=90&&std::isfinite(s.heel)&&std::fabs(s.heel)<=180;}
inline bool rotationOK(const Sample&s,uint32_t now){return s.enabled&&fresh(now,s.rotAt,350)&&std::isfinite(s.rot)&&std::fabs(s.rot)<=250;}
inline bool weatherFresh(const Sample&s,uint32_t now){return s.enabled&&fresh(now,s.envAt,5000);}
inline bool tempOK(const Sample&s,uint32_t now){return weatherFresh(s,now)&&std::isfinite(s.temp)&&s.temp>=-55&&s.temp<=100;}
inline bool humidityOK(const Sample&s,uint32_t now){return weatherFresh(s,now)&&std::isfinite(s.rh)&&s.rh>=0&&s.rh<=100;}
inline bool pressureOK(const Sample&s,uint32_t now){return weatherFresh(s,now)&&std::isfinite(s.pressure)&&s.pressure>=300&&s.pressure<=1100;}
inline bool weatherOK(const Sample&s,uint32_t now){return tempOK(s,now)||humidityOK(s,now)||pressureOK(s,now);}
}
