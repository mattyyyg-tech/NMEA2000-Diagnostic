#pragma once
#include <cmath>
#include <cstdint>
namespace Lunar {
constexpr double rad=3.14159265358979323846/180.;
inline double wrap(double a){a=fmod(a,360.);return a<0?a+360:a;}
inline double sn(double a){return sin(wrap(a)*rad);}
inline double cs(double a){return cos(wrap(a)*rad);}
inline double anomaly(double m,double e){
 double M=wrap(m)*rad,E=M;for(int i=0;i<5;i++)E-=(E-e*sin(E)-M)/(1-e*cos(E));
 return atan2(sqrt(1-e*e)*sin(E),cos(E)-e)/rad;
}
struct Moon{double phase,illumination;const char* name;};
inline Moon calculate(int64_t unixSeconds){
 // Low-order geocentric solar/lunar orbit with principal lunar longitude perturbations.
 double d=double(unixSeconds)/86400.-10956.;
 double ms=wrap(356.0470+.9856002585*d),ws=wrap(282.9404+.0000470935*d);
 double sun=wrap(anomaly(ms,.016709-.000000001151*d)+ws);
 double N=wrap(125.1228-.0529538083*d),w=wrap(318.0634+.1643573223*d),m=wrap(115.3654+13.0649929509*d);
 double u=anomaly(m,.054900)+w;
 double x=cs(N)*cs(u)-sn(N)*sn(u)*cs(5.1454),y=sn(N)*cs(u)+cs(N)*sn(u)*cs(5.1454);
 double L=atan2(y,x)/rad,Lm=wrap(m+w+N),D=wrap(Lm-ms-ws),F=wrap(Lm-N);
 L+=-1.274*sn(m-2*D)+.658*sn(2*D)-.186*sn(ms)-.059*sn(2*m-2*D)
  -.057*sn(m-2*D+ms)+.053*sn(m+2*D)+.046*sn(2*D-ms)+.041*sn(m-ms)
  -.035*sn(D)-.031*sn(m+ms)-.015*sn(2*F-2*D)+.011*sn(m-4*D);
 double phase=wrap(L-sun),illum=(1-cs(phase))*.5;
 const char* name=phase<6||phase>=354?"NEW MOON":phase<84?"WAXING CRESCENT":phase<=96?"FIRST QUARTER":phase<174?"WAXING GIBBOUS":phase<=186?"FULL MOON":phase<264?"WANING GIBBOUS":phase<=276?"LAST QUARTER":"WANING CRESCENT";
 return {phase,illum,name};
}
// Southern Hemisphere schematic icon: left illumination while waxing.
inline bool lit(double x,double y,double phase,bool southern){
 double extent=sqrt(fmax(0.,1-y*y));bool waxing=phase<180.;
 bool left=southern?waxing:!waxing;double c=cs(phase);
 return left?x<=-c*extent:x>=c*extent;
}
}
