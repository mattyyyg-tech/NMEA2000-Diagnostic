from pathlib import Path
import sys, shutil, re
root=Path(sys.argv[1])/'ESP32-S3_Square_Display-NMEA'
src=root/'src'
def replace(s,a,b):
    if s.count(a)!=1:
        raise RuntimeError(f'Expected exactly one occurrence: {a[:100]} ({s.count(a)})')
    return s.replace(a,b,1)
p=src/'main.cpp'
s=p.read_text(encoding='utf-8-sig')
marker=re.search(r'(?m)^\s*// Initialize RGB565 binary image decoder[^\n]*',s)
assert marker and 'Lvgl_Init();' in s[:marker.start()]
p.write_text('void instrument_begin();\nvoid instrument_poll();\n'+s[:marker.start()]+'\n    instrument_begin();\n}\n\nvoid loop() {\n    instrument_poll();\n    Lvgl_Loop();\n    power_key_loop();\n    delay(1);\n}\n',encoding='utf-8')
shutil.copy2(Path(__file__).with_name('instrument.cpp'),src/'instrument.cpp')
for name in ('apples_polar.h','android_palette.h'):
    shutil.copy2(Path(__file__).with_name(name),src/name)
p=src/'nmea2000_config.cpp'
s=p.read_text(encoding='utf-8-sig')
s=replace(s,'static void handle_n2k_msg(const tN2kMsg& msg) {\n    n2k_msg_count++;','extern void instrument_receive(uint32_t p,const uint8_t* b,int len,uint8_t source);\nstatic void handle_n2k_msg(const tN2kMsg& msg) {\n    instrument_receive(msg.PGN,msg.Data,msg.DataLen,msg.Source);\n    n2k_msg_count++;')
# Disable persisted WiFi gateway and use the wired CAN listener.
s=replace(s,'if (n2k_gw_enabled()) {','if (false) {')
s=replace(s,'SetN2kCANReceiveFrameBufSize(100)','SetN2kCANReceiveFrameBufSize(512)')
p.write_text(s,encoding='utf-8')
p=src/'ais_display.cpp'
s=p.read_text(encoding='utf-8-sig')
s=replace(s,'float ref_hdg = isnan(own_hdg) ? own_cog : own_hdg;','float ref_hdg = own_hdg; // north-up when heading is unavailable')
# Avoid overwriting the original Bailey or diagnostic screen settings.
s=replace(s,'if (save_screen_config_now(', 'if (save_instrument_range(') if 'if (save_screen_config_now(' in s else s
# Save only the AIS range in a separate namespace, no full screen settings writes.
s=replace(s,'extern bool save_screen_config_now(int s);','extern bool save_instrument_range(int s);')
s=s.replace('save_screen_config_now(', 'save_instrument_range(')
p.write_text(s,encoding='utf-8')
p=src/'anchor_display.cpp'
s=p.read_text(encoding='utf-8-sig').replace('"anchor_%d"','"windanchor_%d"')
s=replace(s,'g_state[s].alarm_armed = !g_state[s].alarm_armed;','if (!g_state[s].alarm_armed && (isnan(g_state[s].last_own_lat) || isnan(g_state[s].last_own_lon) || isnan(g_state[s].anchor_lat) || isnan(g_state[s].anchor_lon))) return;\n            g_state[s].alarm_armed = !g_state[s].alarm_armed;')
s=replace(s,'    // ── Redraw canvas','    if (g_state[n].alarm_armed && !has_gps && now - g_state[n].last_alarm_ms >= 10000) {\n        g_state[n].last_alarm_ms = now;\n        trigger_buzzer_alert();\n    }\n\n    // ── Redraw canvas')
s=replace(s,'snprintf(buf, sizeof(buf), "No GPS");','snprintf(buf, sizeof(buf), g_state[n].alarm_armed ? "GPS LOST - ALARM ARMED" : "No GPS");')
p.write_text(s,encoding='utf-8')
print('Four-screen source patched successfully')

# Candidate only: use the existing shared Wire instance, not a second I2C driver.
shutil.copy2(Path(__file__).with_name('marine_extra.h'),src/'marine_extra.h')
shutil.copy2(Path(__file__).with_name('STHeading.h'),src/'STHeading.h')
shutil.copy2(Path(__file__).with_name('CompassSwing.h'),src/'CompassSwing.h')
p=root/'platformio.ini'
s=p.read_text()
s=replace(s,'    ttlappalainen/NMEA2000-library@^4.24.1','    ttlappalainen/NMEA2000-library@^4.24.1\n    adafruit/Adafruit BME280 Library@^2.2.4')
p.write_text(s)

shutil.copy2(Path(__file__).with_name('marine_gateway.h'),src/'marine_gateway.h')
p=src/'nmea2000_config.cpp'
s=p.read_text(encoding='utf-8')
s=replace(s,'extern void instrument_receive(uint32_t p,const uint8_t* b,int len,uint8_t source);','extern void instrument_receive(uint32_t p,const uint8_t* b,int len,uint8_t source);\nextern bool marine_wifi_client();\nextern void marine_wifi_forward(uint32_t p,uint8_t src,uint8_t dst,uint8_t pri,const uint8_t* b,int len);')
s=replace(s,'static void handle_n2k_msg(const tN2kMsg& msg) {\n    instrument_receive(msg.PGN,msg.Data,msg.DataLen,msg.Source);','static void handle_n2k_msg(const tN2kMsg& msg) {\n    if(!marine_wifi_client()) marine_wifi_forward(msg.PGN,msg.Source,msg.Destination,msg.Priority,msg.Data,msg.DataLen);\n    instrument_receive(msg.PGN,msg.Data,msg.DataLen,msg.Source);')
s=replace(s,'    init_sensor_mutex();\n\n    // WiFi gateway selected','    init_sensor_mutex();\n    if(marine_wifi_client()){n2k_running=true;return;} // WiFi receiver, no CAN driver.\n\n    // WiFi gateway selected')
s+='\nvoid marine_wifi_decode(uint32_t p,uint8_t src,uint8_t dst,uint8_t pri,const uint8_t* b,int len){if(!marine_wifi_client()||len<1||len>223)return;tN2kMsg msg;msg.SetPGN(p);msg.Source=src;msg.Destination=dst;msg.Priority=pri;msg.DataLen=len;memcpy(msg.Data,b,len);handle_n2k_msg(msg);}\n'
p.write_text(s,encoding='utf-8')

shutil.copy2(Path(__file__).with_name('marine_v013.h'),src/'marine_v013.h')

shutil.copy2(Path(__file__).with_name('compass_original.h'),src/'compass_original.h')

shutil.copy2(Path(__file__).with_name("WindFields.h"),src/"WindFields.h")

# V0.15: extend the existing AIS storage and plot rather than duplicate target filtering.
for name in ('MarineAisInfo.h','AisCpa.h','marine_ais_ui.h','marine_ais_store.h'):
    shutil.copy2(Path(__file__).with_name(name),src/name)
p=src/'ais_display.cpp'
s=p.read_text(encoding='utf-8')
s=replace(s,'#include "ais_display.h"','#include "ais_display.h"\n#include "MarineAisInfo.h"')
s=replace(s,'// Static shapes (LVGL keeps pointers to these; same for every screen)','#include "marine_ais_store.h"\n// Static shapes (LVGL keeps pointers to these; same for every screen)')
s=replace(s,'bool due = (a_last_redraw[n] == 0) || since >= 30000;','bool due = (a_last_redraw[n] == 0) || since >= 30000 || range_idx != a_ring_range[n];')
s=replace(s,'        int visible_count = 0;','        int visible_count = 0;\n        if(n==3){marine_visible_count=0;marine_visible_range=range;marine_plotted_at=now;}')
s=replace(s,'                    visible_count++;','                    visible_count++;\n                    if(n==3 && marine_visible && marine_visible_count<AIS_MAX_TARGETS){auto& info=marine_visible[marine_visible_count++];marine_fill(info,tg);info.distance=dist_m/1852.0f;info.bearing=brg;}')
s=replace(s,'float ta = (tg.cog - rot) * DEG_TO_RAD;','float ta = (isfinite(tg.cog)?tg.cog-rot:0) * DEG_TO_RAD;')
p.write_text(s,encoding='utf-8')
p=src/'nmea2000_config.cpp'
s=p.read_text(encoding='utf-8')
s=replace(s,'#include "ais_display.h"','#include "ais_display.h"\n#include "MarineAisInfo.h"')
# Never turn missing SOG or COG into a false zero, and keep dynamic metadata by identity.
s=s.replace('!N2kIsNA(cog)  ? RadToDeg(cog)  : 0.0','!N2kIsNA(cog)  ? RadToDeg(cog)  : NAN')
s=s.replace('!N2kIsNA(sog)  ? sog * 3600.0 / 1852.0 : 0.0','!N2kIsNA(sog)  ? sog * 3600.0 / 1852.0 : NAN')
start=s.index('static void handle_ais_class_a_pos(')
end=s.index('static void handle_ais_class_b_pos(',start)
block=s[start:end]
block=replace(block,'ais_n2k_update_position(userID, lat, lon, cog_deg, sog_kn);','{ ais_n2k_update_position(userID, lat, lon, cog_deg, sog_kn); marine_ais_dynamic(userID,1,N2kIsNA(heading)?NAN:RadToDeg(heading),N2kIsNA(rot)?NAN:RadToDeg(rot),uint8_t(navStatus),accuracy,raim); }')
s=s[:start]+block+s[end:]
start=s.index('static void handle_ais_class_b_pos(')
end=s.index('static void handle_ais_class_a_static(',start)
block=s[start:end]
block=replace(block,'ais_n2k_update_position(userID, lat, lon, cog_deg, sog_kn);','{ ais_n2k_update_position(userID, lat, lon, cog_deg, sog_kn); marine_ais_dynamic(userID,2,N2kIsNA(heading)?NAN:RadToDeg(heading),NAN,255,accuracy,raim); }')
s=s[:start]+block+s[end:]
start=s.index('static void handle_ais_class_a_static(')
end=s.index('static void handle_ais_class_b_static_a(',start)
block=s[start:end]
block=replace(block,'ais_n2k_update_name(userID, name);','ais_n2k_update_name(userID, name);\n        marine_ais_static(userID,1,imoNumber,callsign,destination,vesselType,N2kIsNA(length)?NAN:length,N2kIsNA(beam)?NAN:beam,N2kIsNA(draught)?NAN:draught,N2kIsNA(posRefBow)?NAN:posRefBow,N2kIsNA(posRefStbd)?NAN:posRefStbd,etaDate,N2kIsNA(etaTime)?NAN:etaTime);')
s=s[:start]+block+s[end:]
s=replace(s,'if (callsign[0]) ais_n2k_update_name(userID, callsign);','marine_ais_static(userID,2,0,callsign,nullptr,vesselType,N2kIsNA(length)?NAN:length,N2kIsNA(beam)?NAN:beam,NAN,N2kIsNA(posRefBow)?NAN:posRefBow,N2kIsNA(posRefStbd)?NAN:posRefStbd,65535,NAN);')
p.write_text(s,encoding='utf-8')

shutil.copy2(Path(__file__).with_name("WaypointRose.h"),src/"WaypointRose.h")
shutil.copy2(Path(__file__).with_name("AttitudeRx.h"),src/"AttitudeRx.h")

for name in ("StationaryWind.h","WindArrow.h","DepthHold.h","DisplayBuffer.h","MasterMenu.h"):
    shutil.copy2(Path(__file__).with_name(name),src/name)

shutil.copy2(Path(__file__).with_name("CompassCorner.h"),src/"CompassCorner.h")
p=root/"include"/"lv_conf.h"
s=p.read_text()
s=replace(s,"#define LV_FONT_MONTSERRAT_48 0","#define LV_FONT_MONTSERRAT_48 0\n#define LV_FONT_MONTSERRAT_28 1\n#define LV_FONT_MONTSERRAT_32 1\n#define LV_FONT_MONTSERRAT_36 1")
p.write_text(s)

# V0.31: transmit only locally measured sensors, from the same task that parses CAN.
shutil.copy2(Path(__file__).with_name('SensorTx.h'),src/'SensorTx.h')
p=src/'nmea2000_config.cpp'
s=p.read_text(encoding='utf-8')
s=replace(s,'#include <N2kMessages.h>','#include <N2kMessages.h>\n#include "SensorTx.h"\n#include <atomic>')
s=replace(s,'static void n2k_task(void* param) {',r'''extern bool marine_sensor_snapshot(SensorTx::Sample& out);
static std::atomic<uint32_t> attTxOK{0},attTxFail{0};
void marine_attitude_tx_stats(uint32_t& ok,uint32_t& fail){ok=attTxOK.load();fail=attTxFail.load();}
static const unsigned long sensorPGNs[]={127250L,127251L,127257L,130310L,130311L,130312L,130313L,130314L,130316L,0};
static std::atomic<uint32_t> weatherSent{0},weatherFailed{0};
void marine_weather_tx_stats(uint32_t& sent,uint32_t& failed){sent=weatherSent.load();failed=weatherFailed.load();}
static void send_weather(tN2kMsg& m){if(NMEA2000.SendMsg(m))++weatherSent;else ++weatherFailed;}
static void sensor_tx_poll(){
    if(!NMEA2000_drv.SensorReadyToSend())return;
    SensorTx::Sample s={};if(!marine_sensor_snapshot(s))return;
    uint32_t now=millis();static uint32_t lastFast=0,lastAtt=0,lastWeather=0;static uint8_t sid=0,weatherSlot=0,weatherSid=0;
    constexpr double rad=3.14159265358979323846/180.0;
    tN2kMsg m;
    if(now-lastFast>=100){lastFast=now;sid=(sid+1)%253;
        if(SensorTx::headingOK(s,now)){SetN2kMagneticHeading(m,sid,s.heading*rad);NMEA2000.SendMsg(m);}
        if(SensorTx::rotationOK(s,now)){SetN2kRateOfTurn(m,sid,s.rot*rad);NMEA2000.SendMsg(m);}
    }
    if(now-lastAtt>=1000){lastAtt=now;if(SensorTx::attitudeOK(s,now)){SetN2kAttitude(m,sid,N2kDoubleNA,s.pitch*rad,s.heel*rad);if(NMEA2000.SendMsg(m))++attTxOK;else ++attTxFail;}}
    // Spread weather PGNs across the cycle rather than enqueueing a burst.
    if(now-lastWeather>=250){lastWeather=now;
        uint8_t slot=weatherSlot;weatherSlot=(weatherSlot+1)%8;if(slot==0)weatherSid=(weatherSid+1)%253;
        bool t=SensorTx::tempOK(s,now),rh=SensorTx::humidityOK(s,now),p=SensorTx::pressureOK(s,now);
        auto ts=s.outside?N2kts_OutsideTemperature:N2kts_InsideTemperature;
        auto hs=s.outside?N2khs_OutsideHumidity:N2khs_InsideHumidity;
        double kelvin=t?s.temp+273.15:N2kDoubleNA;
        double humid=rh?s.rh:N2kDoubleNA,pa=p?s.pressure*100.0:N2kDoubleNA;
        float dp=t&&rh?SensorTx::dewPoint(s.temp,s.rh):NAN;
        switch(slot){
          case 0: if(p||(t&&s.outside)){SetN2kPGN130310(m,weatherSid,N2kDoubleNA,s.outside?kelvin:N2kDoubleNA,pa);send_weather(m);}break;
          case 1: if(t||rh||p){SetN2kPGN130311(m,weatherSid,ts,kelvin,hs,humid,pa);send_weather(m);}break;
          case 2: if(t){SetN2kTemperature(m,weatherSid,0,ts,kelvin);send_weather(m);}break;
          case 3: if(rh){SetN2kHumidity(m,weatherSid,0,hs,humid);send_weather(m);}break;
          case 4: if(p){SetN2kPressure(m,weatherSid,0,N2kps_Atmospheric,pa);send_weather(m);}break;
          case 5: if(t){SetN2kTemperatureExt(m,weatherSid,0,ts,kelvin);send_weather(m);}break;
          case 6: if(std::isfinite(dp)){SetN2kTemperature(m,weatherSid,1,N2kts_DewPointTemperature,dp+273.15);send_weather(m);}break;
          case 7: if(std::isfinite(dp)){SetN2kTemperatureExt(m,weatherSid,1,N2kts_DewPointTemperature,dp+273.15);send_weather(m);}break;
        }
    }
}
static void n2k_task(void* param) {''')
s=replace(s,'        NMEA2000.ParseMessages();','        NMEA2000.ParseMessages();\n        sensor_tx_poll();')
s=replace(s,'NMEA2000.SetN2kCANMsgBufSize(8)','NMEA2000.SetN2kCANMsgBufSize(24)')
s=replace(s,'    // Set product information (shows up when other devices query us)','    // Set product information (shows up when other devices query us)\n    const uint64_t chip=ESP.getEfuseMac();\n    char serial[20];snprintf(serial,sizeof serial,"%012llX",(unsigned long long)chip);')
s=replace(s,'"00000001",','serial,')
s=replace(s,'"Marine Display",','"MadiGtech Marine Instruments",')
s=replace(s,'        "1.0.0",                 // Software version','        "0.38",                  // Software version')
s=replace(s,'        1,                       // Unique number','        (uint32_t)((chip^(chip>>21)^(chip>>42))&0x1fffff), // hardware-derived unique number')
s=replace(s,'    NMEA2000.SetMode(tNMEA2000::N2km_ListenOnly, 25);','    NMEA2000.SetMode(tNMEA2000::N2km_ListenAndNode, 25);\n    NMEA2000.ExtendTransmitMessages(sensorPGNs);')
p.write_text(s,encoding='utf-8')

# The library readiness guard is protected in the pinned NMEA2000 release.
p=root/'lib'/'NMEA2000_twai'/'NMEA2000_esp32_twai.h'
s=p.read_text(encoding='utf-8')
s=replace(s,'public:','public:\n    bool SensorReadyToSend() const { return IsReadyToSend(); }')
p.write_text(s,encoding='utf-8')

shutil.copy2(Path(__file__).with_name("WeatherRx.h"),src/"WeatherRx.h")

shutil.copy2(Path(__file__).with_name("SolarTimes.h"),src/"SolarTimes.h")

for name in ("LunarPhase.h","FactoryDefaults.h"):
    shutil.copy2(Path(__file__).with_name(name),src/name)
