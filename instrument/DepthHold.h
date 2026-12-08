#pragma once
#include <cmath>
#include <cstdint>
// Hold only the last actual valid transducer measurement. Invalid packets
// never refresh the timestamp. Unsigned elapsed time handles millis rollover.
inline float dashboardDepthHold(bool valid,float lastRaw,uint32_t lastAt,uint32_t now){
 return valid&&std::isfinite(lastRaw)&&lastRaw>=0&&uint32_t(now-lastAt)<3000u?lastRaw:NAN;
}
