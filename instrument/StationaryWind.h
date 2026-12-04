#pragma once
#include <cmath>
#include <stdint.h>
struct StationaryWind {
 bool stationary=false,pending=false;uint32_t since=0;
 bool update(uint32_t now,float knots){
  if(!std::isfinite(knots)||knots<0){stationary=pending=false;return false;}
  bool transition=stationary?knots>.7f:knots<.3f;
  if(!transition){pending=false;return stationary;}
  if(!pending){pending=true;since=now;}
  if(uint32_t(now-since)>=5000){stationary=!stationary;pending=false;}
  return stationary;
 }
};
