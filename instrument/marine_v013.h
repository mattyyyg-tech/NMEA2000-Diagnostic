// Live resources. No simulated readings in firmware.
lv_obj_t *perfValues[5]={},*perfBars[5]={},*perfInfo=nullptr,*perfBlock=nullptr,*perfSD=nullptr;
uint32_t perfLast=0;
void buildV013(){
 auto p=pages[9];text(p,"SYSTEM PERFORMANCE",&inter_24,240,28);text(p,"LIVE · V0.26",&inter_16,240,54,0xaebbc7);
 const char* n[]={"INTERNAL HEAP","PSRAM","APP PARTITION","UI UPDATE TIME","MIN. INTERNAL FREE"};
 for(int i=0;i<5;i++){int y=86+i*60;auto l=text(p,n[i],&inter_16,240,y);lv_obj_align(l,LV_ALIGN_TOP_LEFT,20,y-11);perfValues[i]=text(p,"--",&inter_16,240,y);lv_obj_align(perfValues[i],LV_ALIGN_TOP_RIGHT,-20,y-15);perfBars[i]=lv_bar_create(p);lv_obj_set_size(perfBars[i],440,14);lv_obj_set_pos(perfBars[i],20,y+17);lv_bar_set_range(perfBars[i],0,100);lv_obj_set_style_bg_color(perfBars[i],lv_color_hex(0x29323a),LV_PART_MAIN);lv_obj_set_style_bg_color(perfBars[i],lv_color_hex(0x55e47d),LV_PART_INDICATOR);lv_obj_clear_flag(perfBars[i],LV_OBJ_FLAG_CLICKABLE);}
 perfBlock=text(p,"Largest internal block: --",&inter_16,240,397,0xaebbc7);perfSD=text(p,"SD: --",&inter_16,240,423,0xaebbc7);perfInfo=text(p,"--",&inter_16,240,451);
}
void metric(int i,int v,const char* b){lv_label_set_text(perfValues[i],b);lv_obj_align(perfValues[i],LV_ALIGN_TOP_RIGHT,-20,71+i*60);lv_bar_set_value(perfBars[i],v<0?0:v>100?100:v,LV_ANIM_OFF);lv_obj_set_style_bg_color(perfBars[i],lv_color_hex(tint(v>=85?0xff4a52:v>=70?0xffde27:0x55e47d)),LV_PART_INDICATOR);}
void updateV013(uint32_t now,const Nav& n,float mag,float aws,float awa,float tws,float twa,float sog){
 float dt=lastSmooth?fminf(1,(now-lastSmooth)*.001f):.15f;lastSmooth=now;displayAwa=smooth(displayAwa,awa,dt,true);displayTwa=smooth(displayTwa,twa,dt,true);displayHeel=smooth(displayHeel,imuSeen&&now-imuStamp<350?heel:NAN,dt,false);
 updateExtras(now,n,mag,aws,displayAwa,tws,displayTwa,sog);
 if(lv_scr_act()!=pages[9]||now-perfLast<1000)return;perfLast=now;
 size_t total=heap_caps_get_total_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),fr=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),mn=heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 size_t ps=ESP.getPsramSize(),pf=ESP.getFreePsram(),app=ESP.getSketchSize();char b[48];int v=total?100*(total-fr)/total:0;snprintf(b,sizeof b,"%d%% | %u KiB free",v,unsigned(fr/1024));metric(0,v,b);
 v=ps?100*(ps-pf)/ps:0;if(ps)snprintf(b,sizeof b,"%d%% | %u KiB free",v,unsigned(pf/1024));else strcpy(b,"N/A");metric(1,v,b);
 v=100*app/6553600;snprintf(b,sizeof b,"%d%%",v);metric(2,v,b);
 snprintf(b,sizeof b,"%.1f ms",uiFrameUs*.001f);metric(3,uiFrameUs/1500,b);snprintf(b,sizeof b,"%u KiB",unsigned(mn/1024));metric(4,total?100*(total-mn)/total:0,b);
 size_t largest=heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
 lv_label_set_text_fmt(perfBlock,"Largest internal block: %u KiB",unsigned(largest/1024));center(perfBlock,397);
 if(SD_IsMounted()){uint64_t cap=SD_MMC.totalBytes(),used=SD_MMC.usedBytes();snprintf(b,sizeof b,"SD: %.1f / %.1f GiB free",double(cap>=used?cap-used:0)/1073741824.,double(cap)/1073741824.);}else strcpy(b,"SD: NOT MOUNTED");
 lv_label_set_text(perfSD,b);center(perfSD,423);
 lv_label_set_text_fmt(perfInfo,"WIFI: %s   GPS: %s",gatewayClient()?"CLIENT":gwMode==GW_MASTER?"MASTER":"OFF",fresh(n.gps,now)?"VALID":"LOST");center(perfInfo,451);
}
