#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
class CompassSwing {
public:
 int pass=0,covered[2]={}; enum Phase{Idle,Turning,Reverse,Verify}; Phase phase=Idle;
 double target=0,heading=0,rate=3; bool targetValid=false; const char* status="READY";
 static double wrap(double a){a=fmod(a,360);return a<0?a+360:a;}
 static double diff(double a){return wrap(a+180)-180;}
 void begin(double h,uint32_t ms,bool second=false){if(!second){covered[0]=covered[1]=0;pass=0;}else pass=1;for(bool &x:seen)x=false;phase=Turning;heading=h;previous=h;target=wrap(h+dir()*8);last=ms;synced=true;targetValid=true;}
 void cancel(){phase=Idle;targetValid=false;}
 int dir()const{return pass? -1:1;}
 int percent()const{return (covered[0]+covered[1])*100/144;}
 int eta()const{return (144-covered[0]-covered[1])*5/3;}
 void update(double h,double r,double sog,bool valid,uint32_t ms){
 if(phase!=Turning)return;uint32_t elapsed=ms-last;last=ms;
 if(!valid||sog<2||elapsed>500){synced=false;targetValid=false;status="WAIT FOR VALID DATA";return;}
 if(!synced){previous=h;target=wrap(h+dir()*8);synced=true;targetValid=true;return;}
 double dt=elapsed/1000.,d=dir()*diff(h-previous),prev=previous;previous=h;heading=h;
 if(std::abs(d)>std::max(3.,dt*12)){synced=false;targetValid=false;status="HEADING JUMP";return;}
 double lead=dir()*diff(target-h)+rate*dt;target=wrap(h+dir()*std::max(0.,std::min(15.,lead)));targetValid=true;
 double v=dir()*r;status=v<-.3?"WRONG DIRECTION":v>3.5?"TURN SLOWER":v<1.5?"TURN FASTER":"FOLLOW DOT";
 if(v>=1.5&&v<=3.5&&d>0){double a=dir()*prev,b=a+d;for(int k=int(floor(a/5))+1;k<=int(floor(b/5));k++){int ix=((k%72)+72)%72;if(!seen[ix]){seen[ix]=true;covered[pass]++;}}}
 if(covered[pass]==72){phase=pass?Verify:Reverse;targetValid=false;status=pass?"VERIFY SENSOR QUALITY":"REVERSE TURN";}
 }
private: bool seen[72]={},synced=false;uint32_t last=0;double previous=0;
};