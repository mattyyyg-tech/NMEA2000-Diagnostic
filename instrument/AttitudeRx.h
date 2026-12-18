#pragma once
#include <cmath>
#include <cstdint>
struct AttitudeRx {float pitch,roll;};
inline AttitudeRx decodeAttitude127257(const uint8_t* b,int n){
 if(!b||n<7)return {NAN,NAN};
 auto angle=[&](int i,int limit){int16_t v=int16_t(uint16_t(b[i])|(uint16_t(b[i+1])<<8));return v>=-limit&&v<=limit?v*0.0001f*57.295779513f:NAN;};
 return {angle(3,15708),angle(5,31416)};
}
