#include "../WeatherRx.h"
#include <cassert>
using namespace WeatherRx;
bool near(float a,float b){return std::fabs(a-b)<.02f;}
int main(){
 uint8_t legacy[]={1,255,255,0x83,0x72,0xf5,3,255};auto a=decode(130310,legacy,8);assert(near(a.temp,20)&&near(a.pressure,1013));
 uint8_t combined[]={1,0x41,0x83,0x72,0xd4,0x30,0xf5,3};auto b=decode(130311,combined,8);assert(near(b.temp,20)&&near(b.rh,50)&&near(b.pressure,1013));
 uint8_t temp[]={1,0,2,0x83,0x72,255,255,255};assert(near(decode(130312,temp,8).temp,20));temp[2]=9;assert(near(decode(130312,temp,8).dew,20)&&std::isnan(decode(130312,temp,8).temp));temp[2]=0;assert(std::isnan(decode(130312,temp,8).temp));
 uint8_t rh[]={1,0,0,0xd4,0x30,255,127,255};assert(near(decode(130313,rh,8).rh,50));rh[3]=255;rh[4]=127;assert(std::isnan(decode(130313,rh,8).rh));
 uint8_t p[]={1,0,0,0x10,0x75,0x0f,0,255};assert(near(decode(130314,p,8).pressure,1013.008f));p[2]=1;assert(std::isnan(decode(130314,p,8).pressure));
 uint32_t k=293150;uint8_t ext[]={1,0,1,uint8_t(k),uint8_t(k>>8),uint8_t(k>>16),255,255};assert(near(decode(130316,ext,8).temp,20));assert(std::isnan(decode(130316,ext,4).temp));
 assert(near(choose(NAN,20),20)&&near(choose(19,20),19)&&std::isnan(choose(NAN,NAN)));
}
