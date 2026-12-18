#include "../LunarPhase.h"
#include "../FactoryDefaults.h"
#include "../SolarTimes.h"
#include <cassert>
#include <cstdio>
#include <cstring>
int main(){
 using namespace Lunar;
 auto newMoon=calculate(1796777460);
 auto quarter=calculate(1797486120);
 auto full=calculate(1798075680);
 auto now=calculate(1797581520);
 assert(newMoon.illumination<.01&&quarter.illumination>.45&&quarter.illumination<.55&&full.illumination>.99);
 assert(!strcmp(now.name,"WAXING GIBBOUS")&&now.illumination>.55&&now.illumination<.70);
 assert(lit(-.5,0,90,true)&&!lit(.5,0,90,true));
 assert(!lit(-.5,0,270,true)&&lit(.5,0,270,true));
 assert(FactoryDefaults::keelOffsetTenths==-14&&FactoryDefaults::temperatureOffsetTenths==-100);
 auto e=Solar::calculate(20805,-37.81,144.96,660);
 printf("Melbourne preview: rise %02d:%02d, set %02d:%02d, %s %.0f%% illuminated\n",e.rise/60,e.rise%60,e.set/60,e.set%60,now.name,now.illumination*100);
}
