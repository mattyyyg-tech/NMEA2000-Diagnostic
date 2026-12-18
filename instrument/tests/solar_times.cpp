#include "../SolarTimes.h"
#include <cassert>
#include <cstdio>
int main(){
 using namespace Solar;
 // 2026-12-18 GPS day, Melbourne: summer daylight-saving time.
 const int dec18=20805; // replaced/verified below
 auto e=calculate(dec18,-37.81,144.96,660);
 assert(e.valid&&e.rise>=345&&e.rise<=365&&e.set>=1230&&e.set<=1260);
 auto u=calculate(dec18,-37.81,144.96,0);
 assert(u.valid&&u.rise>=1120&&u.rise<=1150&&u.set>=570&&u.set<=600);
 auto equator=calculate(20532,0,0,0);assert(equator.valid&&equator.rise>=340&&equator.rise<=380&&equator.set>=1060&&equator.set<=1100);
 auto polar=calculate(dec18,85,0,0);assert(polar.valid&&polar.rise<0&&polar.set<0);
 Gps gps;uint8_t msg[8]={0};msg[0]=dec18&255;msg[1]=dec18>>8;uint16_t z=660;msg[6]=z&255;msg[7]=z>>8;
 gps.receive(129033,msg,8,1000);gps.setPosition(-37.81,144.96,1000);
 assert(gps.ready(1000)&&gps.zone(1000)==660&&gps.localDay(1000)==dec18);
 assert(!gps.ready(121000));
 gps.setTime(dec18,863990000,1000);assert(gps.localDay(3000)==dec18+1);
 assert(!calculate(dec18,91,0,0).valid);
}
