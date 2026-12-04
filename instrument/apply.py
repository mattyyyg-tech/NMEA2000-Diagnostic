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
p=src/'nmea2000_config.cpp'
s=p.read_text(encoding='utf-8-sig')
s=replace(s,'static void handle_n2k_msg(const tN2kMsg& msg) {\n    n2k_msg_count++;','extern void instrument_receive(uint32_t p,const uint8_t* b,int len);\nstatic void handle_n2k_msg(const tN2kMsg& msg) {\n    instrument_receive(msg.PGN,msg.Data,msg.DataLen);\n    n2k_msg_count++;')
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
shutil.copy2(Path(__file__).with_name('CompassSwing.h'),src/'CompassSwing.h')
p=root/'platformio.ini'
s=p.read_text()
s=replace(s,'    ttlappalainen/NMEA2000-library@^4.24.1','    ttlappalainen/NMEA2000-library@^4.24.1\n    https://github.com/sparkfun/SparkFun_BNO08x_Arduino_Library.git\n    adafruit/Adafruit BME280 Library@^2.2.4')
p.write_text(s)

shutil.copy2(Path(__file__).with_name('marine_gateway.h'),src/'marine_gateway.h')
p=src/'nmea2000_config.cpp'
s=p.read_text(encoding='utf-8')
s=replace(s,'extern void instrument_receive(uint32_t p,const uint8_t* b,int len);','extern void instrument_receive(uint32_t p,const uint8_t* b,int len);\nextern bool marine_wifi_client();\nextern void marine_wifi_forward(uint32_t p,uint8_t src,uint8_t dst,uint8_t pri,const uint8_t* b,int len);')
s=replace(s,'static void handle_n2k_msg(const tN2kMsg& msg) {\n    instrument_receive(msg.PGN,msg.Data,msg.DataLen);','static void handle_n2k_msg(const tN2kMsg& msg) {\n    if(!marine_wifi_client()) marine_wifi_forward(msg.PGN,msg.Source,msg.Destination,msg.Priority,msg.Data,msg.DataLen);\n    instrument_receive(msg.PGN,msg.Data,msg.DataLen);')
s=replace(s,'    init_sensor_mutex();\n\n    // WiFi gateway selected','    init_sensor_mutex();\n    if(marine_wifi_client()){n2k_running=true;return;} // WiFi receiver, no CAN driver.\n\n    // WiFi gateway selected')
s+='\nvoid marine_wifi_decode(uint32_t p,uint8_t src,uint8_t dst,uint8_t pri,const uint8_t* b,int len){if(!marine_wifi_client()||len<1||len>223)return;tN2kMsg msg;msg.SetPGN(p);msg.Source=src;msg.Destination=dst;msg.Priority=pri;msg.DataLen=len;memcpy(msg.Data,b,len);handle_n2k_msg(msg);}\n'
p.write_text(s,encoding='utf-8')

shutil.copy2(Path(__file__).with_name('marine_v013.h'),src/'marine_v013.h')

shutil.copy2(Path(__file__).with_name('compass_original.h'),src/'compass_original.h')

shutil.copy2(Path(__file__).with_name("WindFields.h"),src/"WindFields.h")
