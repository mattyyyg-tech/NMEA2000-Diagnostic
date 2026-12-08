
// Extension of upstream AIS store. All cache writes use the existing mutex.
struct MarineMeta {uint32_t mmsi;MarineAisInfo info;};
#include <esp_heap_caps.h>
static MarineMeta* marine_meta=nullptr;
static unsigned marine_meta_next=0;
static MarineAisInfo* marine_visible=nullptr;
extern "C" void marine_ais_allocate(){
 if(!marine_meta)marine_meta=static_cast<MarineMeta*>(heap_caps_calloc(256,sizeof(MarineMeta),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
 if(!marine_visible)marine_visible=static_cast<MarineAisInfo*>(heap_caps_calloc(AIS_MAX_TARGETS,sizeof(MarineAisInfo),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
}
static int marine_visible_count=0;static float marine_visible_range=0;static uint32_t marine_plotted_at=0;
static MarineAisInfo* marine_meta_get(uint32_t m,bool add){
 if(!m||!marine_meta)return nullptr;
 for(unsigned i=0;i<256;i++)if(marine_meta[i].mmsi==m)return &marine_meta[i].info;
 if(!add)return nullptr;
 auto& e=marine_meta[marine_meta_next++%256];e={};e.mmsi=m;
 auto& d=e.info;d.heading=d.rot=d.length=d.beam=d.draught=d.refBow=d.refStbd=d.etaTime=NAN;
 d.etaDate=65535;d.navStatus=d.shipType=255;d.accuracy=d.raim=255;
 return &d;
}
static void marine_fill(MarineAisInfo& d,const AisTarget& t){
 auto meta=marine_meta_get(strtoul(t.mmsi,nullptr,10),false);
 if(meta)d=*meta;else{d={};d.heading=d.rot=d.length=d.beam=d.draught=d.refBow=d.refStbd=d.etaTime=NAN;d.etaDate=65535;d.navStatus=d.shipType=d.accuracy=d.raim=255;}
 strncpy(d.id,t.id,sizeof d.id-1);strncpy(d.name,t.name,sizeof d.name-1);strncpy(d.mmsi,t.mmsi,sizeof d.mmsi-1);
 d.lat=t.lat;d.lon=t.lon;d.cog=t.cog;d.sog=t.sog;d.position_ms=t.seen_ms;d.distance=d.bearing=NAN;
}
extern "C" int marine_ais_snapshot(int screen,MarineAisInfo* out,int cap,float* range,uint32_t* plotted_at){
 if(screen!=3||!out||!marine_visible||cap<0)return -1;
 if(range)*range=marine_visible_range;if(plotted_at)*plotted_at=marine_plotted_at;
 int n=cap<marine_visible_count?cap:marine_visible_count;
 memcpy(out,marine_visible,n*sizeof(MarineAisInfo));return n;
}
extern "C" bool marine_ais_lookup(const char* id,MarineAisInfo* out){
 if(!id||!out||!g_ais_mutex||!xSemaphoreTake(g_ais_mutex,pdMS_TO_TICKS(10)))return false;
 int i=ais_find(id);bool ok=i>=0&&g_ais_targets[i].has_pos&&millis()-g_ais_targets[i].seen_ms<=AIS_TARGET_EXPIRE_MS;
 if(ok)marine_fill(*out,g_ais_targets[i]);xSemaphoreGive(g_ais_mutex);return ok;
}
extern "C" void marine_ais_dynamic(uint32_t m,uint8_t cls,float heading,float rot,uint8_t nav,bool acc,bool raim){
 if(!g_ais_mutex||!xSemaphoreTake(g_ais_mutex,pdMS_TO_TICKS(20)))return;
 auto d=marine_meta_get(m,true);if(d){d->cls=cls;d->heading=heading;d->rot=rot;d->navStatus=nav;d->accuracy=acc;d->raim=raim;}
 xSemaphoreGive(g_ais_mutex);
}
extern "C" void marine_ais_static(uint32_t m,uint8_t cls,uint32_t imo,const char* call,const char* dest,uint8_t type,float length,float beam,float draft,float bow,float stbd,uint16_t date,float eta){
 if(!g_ais_mutex||!xSemaphoreTake(g_ais_mutex,pdMS_TO_TICKS(20)))return;
 auto d=marine_meta_get(m,true);if(d){d->cls=cls;d->imo=imo;d->shipType=type;d->length=length;d->beam=beam;d->draught=draft;d->refBow=bow;d->refStbd=stbd;d->etaDate=date;d->etaTime=eta;if(call){strncpy(d->callsign,call,7);d->callsign[7]=0;}if(dest){strncpy(d->destination,dest,20);d->destination[20]=0;}}
 xSemaphoreGive(g_ais_mutex);
}
