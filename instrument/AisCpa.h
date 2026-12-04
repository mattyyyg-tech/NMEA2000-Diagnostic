#pragma once
#include <cmath>
struct AisCpa { double distanceNm,minutes; bool valid,receding,parallel; };
inline AisCpa aisCpa(double range,double bearing,double ownSog,double ownCog,double targetSog,double targetCog){
 AisCpa o={NAN,NAN,false,false,false};
 if(!std::isfinite(range)||range<0||!std::isfinite(bearing)||!std::isfinite(ownSog)||ownSog<0||!std::isfinite(targetSog)||targetSog<0)return o;
 if((ownSog>.01&&!std::isfinite(ownCog))||(targetSog>.01&&!std::isfinite(targetCog)))return o;
 constexpr double rad=0.017453292519943295;
 double x=range*sin(bearing*rad),y=range*cos(bearing*rad);
 double vx=(targetSog>.01?targetSog*sin(targetCog*rad):0)-(ownSog>.01?ownSog*sin(ownCog*rad):0);
 double vy=(targetSog>.01?targetSog*cos(targetCog*rad):0)-(ownSog>.01?ownSog*cos(ownCog*rad):0);
 double v2=vx*vx+vy*vy;
 if(v2<.0001){o.parallel=true;return o;}
 double h=-(x*vx+y*vy)/v2;o.receding=h<0;if(h<0)h=0;
 o.distanceNm=hypot(x+h*vx,y+h*vy);o.minutes=60*h;o.valid=true;return o;
}
