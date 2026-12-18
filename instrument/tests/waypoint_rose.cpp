#include "../WaypointRose.h"
#include <cassert>
#include <cmath>
int main(){
 WaypointRoseChoice localAligned={{true,1,55},true};
 assert(vmgHeadingReady(localAligned,true,false,false,false,false,true,30));
 assert(!vmgHeadingReady(localAligned,false,false,false,false,false,true,30));
 assert(!vmgHeadingReady(localAligned,true,true,false,false,false,true,30));
 assert(!vmgHeadingReady(localAligned,true,false,false,false,false,true,NAN));
 assert(!vmgHeadingReady(localAligned,true,false,true,false,false,true,30));
 assert(vmgHeadingReady(localAligned,true,false,false,false,false,false,NAN));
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

 // Regression: a valid bearing must survive invalid/coordinate-only frames
 // without borrowing from another waypoint, and must honour cancellation.
 WaypointDisplayCache cache;
 WaypointFields valid={90,NAN,NAN,0,17,true};
 cache.accept(valid,10,1000);
 auto a=cache.view(2000,NAN,NAN);assert(a.active&&!a.held&&a.bearing==90);
 cache.accept({NAN,0,1,0,17,true},10,2000);
 a=cache.view(7000,NAN,NAN);assert(a.active&&a.held&&a.bearing==90);
 a=cache.view(3000,0,0);assert(a.active&&!a.held&&a.bearing==90);
 cache.terminate(11);assert(cache.active(3000));
 cache.accept({40,NAN,NAN,0,99,true},11,3000);assert(cache.view(3000,NAN,NAN).bearing==90);
 cache.accept({NAN,NAN,NAN,0,18,false},10,8000);assert(!cache.active(8000));
 cache.accept({25,NAN,NAN,1,18,true},10,9000);
 assert(cache.active(128999));assert(!cache.active(129000));
 cache.terminate(10);assert(!cache.active(9100));
 cache.accept({NAN,0,1,0,22,true},10,10000);
 a=cache.view(10001,0,0);assert(a.active&&!a.held&&fabs(a.bearing-90)<.01);
 auto choice=chooseWaypointRose(55,NAN,90,NAN,NAN,55,true);
 assert(choice.mode.headingUp&&choice.mode.ref==1&&choice.local&&choice.mode.rotation==55&&std::isnan(waypointAngle(choice.mode,90,NAN,NAN)));
 choice=chooseWaypointRose(55,60,90,NAN,NAN,55,true);
 assert(choice.mode.headingUp&&choice.mode.ref==0&&waypointAngle(choice.mode,90,NAN,NAN)==30);
 choice=chooseWaypointRose(55,NAN,90,NAN,10,55,true);
 assert(choice.local&&choice.mode.ref==1&&waypointAngle(choice.mode,90,NAN,10)==25);
 choice=chooseWaypointRose(NAN,NAN,90,NAN,NAN,55,false);
 assert(choice.mode.headingUp&&choice.local&&choice.mode.ref==1&&choice.mode.rotation==55);
 choice=chooseWaypointRose(NAN,NAN,NAN,75,NAN,55,false);
 assert(choice.mode.headingUp&&choice.local&&choice.mode.ref==1);
 // A true-north waypoint from the plotter cannot erase an available local or network heading.
 choice=chooseWaypointRose(NAN,NAN,270,NAN,NAN,55,true);
 assert(choice.local&&choice.mode.headingUp&&choice.mode.rotation==55&&std::isnan(waypointAngle(choice.mode,270,NAN,NAN)));
 choice=chooseWaypointRose(55,NAN,270,NAN,NAN,NAN,false);
 assert(choice.mode.headingUp&&!choice.local&&choice.mode.ref==1&&std::isnan(waypointAngle(choice.mode,270,NAN,NAN)));
 choice=chooseWaypointRose(NAN,55,NAN,270,NAN,NAN,false);
 assert(choice.mode.headingUp&&!choice.local&&choice.mode.ref==0&&std::isnan(waypointAngle(choice.mode,NAN,270,NAN)));
 choice=chooseWaypointRose(NAN,NAN,270,NAN,NAN,NAN,false);
 assert(!choice.mode.headingUp&&!choice.local&&choice.mode.ref==0&&waypointAngle(choice.mode,270,NAN,NAN)==270);
 choice=chooseWaypointRose(NAN,NAN,270,NAN,10,55,true);
 assert(choice.local&&choice.mode.headingUp&&waypointAngle(choice.mode,270,NAN,10)==205);
 choice=chooseWaypointRose(95,NAN,NAN,NAN,NAN,55,false);
 assert(choice.mode.headingUp&&!choice.local&&choice.mode.rotation==95);
 choice=chooseWaypointRose(NAN,NAN,NAN,NAN,NAN,55,false);
 assert(choice.mode.headingUp&&choice.local);
 choice=chooseWaypointRose(NAN,NAN,NAN,270,NAN,NAN,false);
 assert(!choice.mode.headingUp&&choice.mode.ref==1&&waypointAngle(choice.mode,NAN,270,NAN)==270);
}
