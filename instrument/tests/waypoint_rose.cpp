#include "../WaypointRose.h"
#include <cassert>
#include <cmath>
int main(){
 auto r=chooseRose(NAN,NAN,90,NAN,NAN);assert(!r.headingUp&&r.ref==0&&waypointAngle(r,90,NAN,NAN)==90);
 r=chooseRose(NAN,NAN,NAN,80,NAN);assert(!r.headingUp&&r.ref==1&&waypointAngle(r,NAN,80,NAN)==80);
 r=chooseRose(NAN,NAN,NAN,80,10);assert(!r.headingUp&&r.ref==0&&waypointAngle(r,NAN,80,10)==90);
 r=chooseRose(60,NAN,90,NAN,10);assert(r.headingUp&&r.ref==1&&waypointAngle(r,90,NAN,10)==20);
 r=chooseRose(350,NAN,NAN,10,NAN);assert(waypointAngle(r,NAN,10,NAN)==20);
 assert(std::isnan(waypointAngle(r,90,NAN,NAN)));
 assert(fabs(geoBearing(0,0,0,1)-90)<.001);
 assert(std::isnan(geoBearing(0,0,0,0)));
 uint8_t p[34];for(auto& x:p)x=255;p[5]=0;p[14]=0x5c;p[15]=0x3d;
 for(int i=24;i<32;i++)p[i]=0x7f;
 auto w=decode129284(p,34);assert(w.valid&&fabs(w.bearing-90)<.02&&std::isnan(w.lat));
 p[14]=p[15]=255;p[20]=1;p[21]=p[22]=p[23]=0;for(int i=24;i<32;i++)p[i]=0;
 w=decode129284(p,34);assert(w.valid&&std::isnan(w.bearing)&&w.lat==0&&w.lon==0);
 assert(!decode129284(p,30).valid);
}
