#pragma once
#include <cmath>
#include <cstdint>
// GPS-derived UTC date/time and NOAA approximate solar ephemeris.
// Offline; sea-level, unobstructed horizon; does not model terrain or weather.
namespace Solar {
constexpr double pi=3.14159265358979323846, r=pi/180.;
constexpr uint32_t clockLimit=3600000, positionLimit=120000;
inline uint16_t u16(const uint8_t* b){return uint16_t(b[0])|(uint16_t(b[1])<<8);}
inline uint32_t u32(const uint8_t* b){return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);}
inline int64_t i64(const uint8_t* b){uint64_t v=0;for(int i=0;i<8;i++)v|=uint64_t(b[i])<<(8*i);return int64_t(v);}
inline bool recent(uint32_t now,uint32_t at,uint32_t limit){return uint32_t(now-at)<limit;}
inline bool coords(double lat,double lon){return std::isfinite(lat)&&std::isfinite(lon)&&fabs(lat)<=90&&fabs(lon)<=180;}
inline bool leap(int y){return y%4==0&&(y%100!=0||y%400==0);}
inline int yearOfDay(int day){int y=1970;while(day>=365+int(leap(y))){day-=365+int(leap(y));++y;}return y;}
inline int yearStart(int y){int d=0;for(int i=1970;i<y;++i)d+=365+int(leap(i));return d;}
inline int firstSunday(int y,int month){
 const int m[]={0,31,59,90,120,151,181,212,243,273,304,334};
 int day=yearStart(y)+m[month-1]+(month>2&&leap(y)?1:0);
 return day+(7-(day+4)%7)%7; // 1970-01-01 was a Thursday
}
// Victoria: change at 02:00 AEST on first Sunday in October / April.
// Both transitions occur at 16:00 UTC on the previous day.
inline int melbourneClockZone(int64_t utcSeconds){
 int y=yearOfDay(int((utcSeconds+36000)/86400));
 int64_t end=int64_t(firstSunday(y,4))*86400-28800;
 int64_t start=int64_t(firstSunday(y,10))*86400-28800;
 return utcSeconds<end||utcSeconds>=start?660:600;
}
// Solar events near Melbourne occur after the overnight transition;
// use the offset for the target calendar day's daytime.
inline int melbourneEventZone(int day){
 int y=yearOfDay(day);return day<firstSunday(y,4)||day>=firstSunday(y,10)?660:600;
}
struct Gps {
 uint16_t utcDays=0;uint32_t utcTicks=0,clockAt=0,positionAt=0;
 bool clockSeen=false,posSeen=false;
 double lat=NAN,lon=NAN;
 void setTime(uint16_t d,uint32_t t,uint32_t now){
  if(d>=10957&&d<65533&&t<864010000u){utcDays=d;utcTicks=t;clockAt=now;clockSeen=true;}
 }
 void setPosition(double a,double b,uint32_t now){if(coords(a,b)){lat=a;lon=b;positionAt=now;posSeen=true;}}
 void receive(uint32_t p,const uint8_t* b,int n,uint32_t now){
  if(!b)return;
  if(p==126992&&n>=8)setTime(u16(b+2),u32(b+4),now);
  else if(p==129033&&n>=8){
   setTime(u16(b),u32(b+2),now);
  }else if(p==129029&&n>=32){
   setTime(u16(b+1),u32(b+3),now);
   unsigned method=b[31]>>4;
   if(method>=1&&method<=5)setPosition(double(i64(b+7))*1e-16,double(i64(b+15))*1e-16,now);
  }else if(p==129025&&n>=8)setPosition(double(int32_t(u32(b)))*1e-7,double(int32_t(u32(b+4)))*1e-7,now);
 }
 bool ready(uint32_t now)const{return clockSeen&&posSeen&&recent(now,clockAt,clockLimit)&&recent(now,positionAt,positionLimit);}
 int64_t utcNow(uint32_t now)const{return int64_t(utcDays)*86400+utcTicks/10000+uint32_t(now-clockAt)/1000;}
 int localDay(uint32_t now,int base=600,bool vicDst=true)const{
  int64_t utc=utcNow(now);int adjust=vicDst&&base==600?melbourneClockZone(utc):base;
  return int((utc+adjust*60)/86400);
 }
 int zone(uint32_t now,int base=600,bool vicDst=true)const{return vicDst&&base==600?melbourneEventZone(localDay(now,base,vicDst)):base;}
};
inline void solarTerms(double epochDay,double& eq,double& decl){
 int day=int(floor(epochDay)),year=1970,d=day;
 while(d>=365+int(leap(year))){d-=365+int(leap(year));++year;}
 while(d<0){--year;d+=365+int(leap(year));}
 double g=2*pi/(365+int(leap(year)))*(d+epochDay-floor(epochDay)-.5);
 eq=229.18*(.000075+.001868*cos(g)-.032077*sin(g)-.014615*cos(2*g)-.040849*sin(2*g));
 decl=.006918-.399912*cos(g)+.070257*sin(g)-.006758*cos(2*g)+.000907*sin(2*g)-.002697*cos(3*g)+.00148*sin(3*g);
}
inline double eventUtc(int utcDay,double lat,double lon,bool rise){
 double t=720-4*lon;for(int i=0;i<4;i++){
  double eq,decl;solarTerms(utcDay+t/1440.,eq,decl);
  double den=cos(lat*r)*cos(decl);if(fabs(den)<1e-12)return NAN;
  double c=(cos(90.833*r)-sin(lat*r)*sin(decl))/den;
  if(c<-1||c>1)return NAN;
  double ha=acos(c)/r;
  t=720-4*lon-eq+(rise?-4:4)*ha;
 }
 return t;
}
struct Events {int rise=-1,set=-1;bool valid=false;};
inline Events calculate(int localDay,double lat,double lon,int offset){
 Events e;if(localDay<10957||!coords(lat,lon)||offset<-720||offset>840)return e;
 e.valid=true;
 // Select events on the requested calendar date, not just modulo 24h:
 // longitude/date-line and UTC display can put sunrise on another UTC day.
 for(int d=-2;d<=2;d++)for(int i=0;i<2;i++){
  double t=eventUtc(localDay+d,lat,lon,i==0)+d*1440+offset;
  if(std::isfinite(t)&&t>=0&&t<1440){
   int minute=int(floor(t+.5));if(minute>=1440)minute=1439;
   if(i==0)e.rise=minute;else e.set=minute;
  }
 }
 return e;
}
}
