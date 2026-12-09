package org.marine.companion;
import org.json.*;
final class DemoData {
 static JSONObject frame(double t){
  JSONObject j=new JSONObject();try{
   double wind=10+5*Math.sin(t/15),angle=75+25*Math.sin(t/19),a=Math.toRadians(angle),heading=(t*2+360)%360;
   double stw=ApplesPolar.speed(wind,angle)*(.86+.1*Math.sin(t/8));
   double x=wind*Math.cos(a)+stw,y=wind*Math.sin(a);
   double lat=-38.27+.00022*Math.sin(t/30),lon=144.67+.00022*Math.cos(t/30);
   j.put("protocol","marine-instruments-1").put("uptime_ms",(long)(t*1000)).put("heading_deg",heading).put("heading_reference","true").put("waypoint_reference","true").put("waypoint_bearing_deg",65).put("twa_deg",angle).put("tws_m_s",wind/1.94384449).put("awa_deg",Math.toDegrees(Math.atan2(y,x))).put("aws_m_s",Math.hypot(x,y)/1.94384449).put("stw_m_s",stw/1.94384449).put("sog_m_s",stw/1.94384449).put("heel_deg",-15+5*Math.sin(t/5)).put("depth_transducer_m",6+4*Math.sin(t/25)).put("latitude_deg",lat).put("longitude_deg",lon).put("pressure_hpa",1016+Math.sin(t/60)).put("temperature_c",21+Math.sin(t/30)).put("humidity_pct",62+3*Math.sin(t/30));
   JSONArray ais=new JSONArray();for(int i=0;i<3;i++)ais.put(new JSONObject().put("name","DEMO "+(i+1)).put("latitude_deg",lat+.008*(i+1)).put("longitude_deg",lon+.01*Math.sin(t/60+i)).put("cog_deg",80+i*45));j.put("ais_targets",ais);
  }catch(JSONException ex){throw new IllegalStateException(ex);}return j;
 }
}
