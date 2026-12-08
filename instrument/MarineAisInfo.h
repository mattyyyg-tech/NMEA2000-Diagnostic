// Shared with the upstream AIS store; positions are current reports, not estimates.
#pragma once
#include <stdint.h>
typedef struct {
 char id[64],name[21],mmsi[12],callsign[8],destination[21];
 float lat,lon,cog,sog,heading,rot,length,beam,draught,refBow,refStbd,distance,bearing;
 uint32_t position_ms,imo; uint16_t etaDate; float etaTime;
 uint8_t cls,shipType,navStatus,accuracy,raim;
} MarineAisInfo;
#ifdef __cplusplus
extern "C" {
#endif
void marine_ais_allocate();
int marine_ais_snapshot(int screen,MarineAisInfo* out,int cap,float* range,uint32_t* plotted_at);
bool marine_ais_lookup(const char* id,MarineAisInfo* out);
void marine_ais_dynamic(uint32_t mmsi,uint8_t cls,float heading,float rot,uint8_t navStatus,bool accuracy,bool raim);
void marine_ais_static(uint32_t mmsi,uint8_t cls,uint32_t imo,const char* call,const char* dest,uint8_t shipType,float length,float beam,float draught,float refBow,float refStbd,uint16_t etaDate,float etaTime);
#ifdef __cplusplus
}
#endif
