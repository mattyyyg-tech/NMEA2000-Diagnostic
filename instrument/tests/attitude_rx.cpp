#include "../AttitudeRx.h"
#include <cassert>
#include <cmath>
int main(){uint8_t b[8]={0,0xff,0x7f,0,0,0xd1,0x0d,0xff};auto a=decodeAttitude127257(b,8);assert(std::fabs(a.roll-20.27f)<0.1f&&a.pitch==0);b[5]=0xff;b[6]=0x7f;assert(std::isnan(decodeAttitude127257(b,8).roll));b[5]=0x2f;b[6]=0xf2;assert(decodeAttitude127257(b,8).roll<0);assert(std::isnan(decodeAttitude127257(b,6).roll));}
