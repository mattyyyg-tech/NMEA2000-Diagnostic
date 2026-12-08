#pragma once
#include <cmath>
// She's Apples II AUS 4527; copied from Android ApplesPolar.java.
// ORC VPP via https://offwind.org/orc/5b0f27c6-bc7b-44e9-8f39-e1517d953b99
// Predicted STW in knots; not SOG. No extrapolation.
namespace ApplesPolar {
constexpr double rows[7][21]={{6,42.7,4.939349,52,5.52,60,5.83,75,6.09,90,6.02,110,5.9,120,5.75,135,5.18,140.7,4.897652,150,4.38},
{8,41.2,5.781385,52,6.53,60,6.85,75,7.07,90,7.04,110,7.12,120,6.97,135,6.38,149.2,5.518302,150,5.47},
{10,41.2,6.565526,52,7.22,60,7.42,75,7.56,90,7.6,110,7.73,120,7.64,135,7.32,148.2,6.6126,150,6.5},
{12,39.7,6.888489,52,7.54,60,7.7,75,7.84,90,7.89,110,8.1,120,8.04,135,7.81,150,7.33,155.2,7.061202},
{14,38.4,6.99253,52,7.68,60,7.86,75,8.06,90,8.12,110,8.44,120,8.43,135,8.18,150,7.78,169.2,7.136405},
{16,38,7.068431,52,7.75,60,7.95,75,8.24,90,8.36,110,8.72,120,8.83,135,8.58,150,8.12,180,7.56},
{20,38,7.131882,52,7.82,60,8.03,75,8.43,90,8.8,110,9.07,120,9.47,135,9.45,150,8.89,180,8.26}};
constexpr double runs[7]={140.7,149.2,148.2,155.2,169.2,180,180};
inline double lerp(double a,double b,double f){return a+(b-a)*f;}
inline double signedAngle(double a){return std::remainder(a,360.0);}
inline int bracket(double w){if(!std::isfinite(w)||w<6||w>20)return -1;for(int i=0;i<6;i++)if(w<=rows[i+1][0])return i;return 5;}
inline double fraction(int i,double w){return (w-rows[i][0])/(rows[i+1][0]-rows[i][0]);}
inline double edge(int i,double f,int j){return lerp(rows[i][j],rows[i+1][j],f);}
inline double row(int i,double a){const auto& r=rows[i];if(a<=r[1])return r[2];for(int j=3;j<21;j+=2)if(a<=r[j])return lerp(r[j-1],r[j+1],(a-r[j-2])/(r[j]-r[j-2]));return r[20];}
inline double speed(double w,double a){int i=bracket(w);if(i<0||!std::isfinite(a))return NAN;a=std::fabs(signedAngle(a));double f=fraction(i,w),lo=edge(i,f,1),hi=edge(i,f,19);if(a<lo-1e-7||a>hi+1e-7)return NAN;double a0=a,a1=a;if(a<52){double t=(a-lo)/(52-lo);a0=lerp(rows[i][1],52,t);a1=lerp(rows[i+1][1],52,t);}else if(a>135){double t=(a-135)/(hi-135);a0=lerp(135,rows[i][19],t);a1=lerp(135,rows[i+1][19],t);}return lerp(row(i,a0),row(i+1,a1),f);}
inline double percent(double w,double a,double actual){double t=speed(w,a);if(!std::isfinite(actual)||actual<0||!std::isfinite(t)||t<=0)return NAN;return 100*actual/t;}
inline double beat(double w){int i=bracket(w);return i<0?NAN:edge(i,fraction(i,w),1);}
inline double run(double w){int i=bracket(w);return i<0?NAN:lerp(runs[i],runs[i+1],fraction(i,w));}

inline double apparentBeat(double w){
 const double a=beat(w),v=speed(w,a),r=0.017453292519943295;
 if(!std::isfinite(a)||!std::isfinite(v))return NAN;
 return std::atan2(w*std::sin(a*r),w*std::cos(a*r)+v)/r;
}
// Relative-to-bow heading on each tack. Waypoint targets maximize predicted VMG
// independently on each tack, and are not offered if progress is non-positive.
struct Steering {double port,starboard,portVmg,starboardVmg;};
inline Steering steering(double w,double twa,double relativeWp,bool waypointActive){
 Steering result={NAN,NAN,NAN,NAN};
 int i=bracket(w);if(i<0||!std::isfinite(twa)||(waypointActive&&!std::isfinite(relativeWp)))return result;
 const double wind=signedAngle(twa),lo=beat(w),hi=edge(i,fraction(i,w),19),r=0.017453292519943295;
 if(!waypointActive){
   double a=std::fabs(wind)<=90?lo:run(w);
   result.port=signedAngle(wind+a);result.starboard=signedAngle(wind-a);
   return result;
 }
 for(int side=-1;side<=1;side+=2){
   double best=0,course=NAN;int n=int(std::ceil(hi-lo));
   for(int k=0;k<=n;k++){
     double a=std::fmin(hi,lo+k),c=signedAngle(wind-side*a);
     double v=speed(w,a)*std::cos(signedAngle(c-relativeWp)*r);
     if(v>best+1e-7){best=v;course=c;}
   }
   if(side<0){result.port=course;result.portVmg=std::isfinite(course)?best:NAN;}
   else{result.starboard=course;result.starboardVmg=std::isfinite(course)?best:NAN;}
 }
 return result;
}

struct BestCourse {double angle;bool waypoint;};
inline BestCourse bestCourse(double w,double twa,double relativeWp,bool waypointActive){
 auto t=steering(w,twa,relativeWp,waypointActive);
 if(waypointActive){
  if(std::isfinite(t.portVmg)&&(!std::isfinite(t.starboardVmg)||t.portVmg>t.starboardVmg+1e-7))return {t.port,true};
  if(std::isfinite(t.starboardVmg)&&(!std::isfinite(t.portVmg)||t.starboardVmg>t.portVmg+1e-7))return {t.starboard,true};
 }
 if(std::isfinite(t.port)&&std::isfinite(t.starboard))return {std::fabs(t.port)<=std::fabs(t.starboard)?t.port:t.starboard,waypointActive};
 return {NAN,false};
}
}
