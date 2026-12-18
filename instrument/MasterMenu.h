// Central setup, existing panels remain authoritative for saving settings.
lv_obj_t *masterMenu=nullptr,*imuMenu=nullptr,*mountUpChoice=nullptr,*mountRightChoice=nullptr,*mountStatus=nullptr,*holdNotice=nullptr;
void closeMaster(lv_event_t*){hide(masterMenu,true);}
void closeImuMenu(lv_event_t*){hide(imuMenu,true);}
void showDisplayMenu(lv_event_t*){hide(controls,false);lv_obj_move_foreground(controls);}
void showDiagnostics(lv_event_t*){closeMaster(nullptr);lv_scr_load(pages[8]);}
void showPerformance(lv_event_t*){closeMaster(nullptr);lv_scr_load(pages[9]);}
void saveMount(lv_event_t*){
 if(gatewayClient()){lv_label_set_text(mountStatus,"SET ORIENTATION ON MASTER");return;}
 const int m=DisplayBuffer::mountFromUpRight(lv_dropdown_get_selected(mountUpChoice),lv_dropdown_get_selected(mountRightChoice));
 if(m<0){lv_label_set_text(mountStatus,"UP AND STARBOARD MUST BE DIFFERENT AXES");center(mountStatus,230);return;}
 if(m==mountYaw){lv_label_set_text(mountStatus,"ORIENTATION ALREADY SAVED");return;}
 Preferences p;bool ok=false;
 if(p.begin("v013display",false)){ok=p.putUChar("mount34",m)==1;p.end();}
 if(!ok){lv_label_set_text(mountStatus,"SAVE FAILED");return;}
 mountYaw=m;alignOffset=NAN;alignMount=-1;
 // Invalidate the previous mount's saved alignment so it cannot be silently reused.
 if(p.begin("stcompass",false)){p.putUInt("align",0);p.end();}
 imuSeen=gyroSeen=false;STBringup::gravityValid=false;
 displayHeel=NAN;updateSensorSnapshot();
 lv_label_set_text(mountStatus,"SAVED - REALIGN COMPASS");center(mountStatus,230);
}
void openImuMenu(lv_event_t*){
 if(!imuMenu){
  imuMenu=lv_obj_create(lv_layer_top());lv_obj_set_size(imuMenu,480,480);lv_obj_set_pos(imuMenu,0,0);
  lv_obj_clear_flag(imuMenu,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_style_pad_all(imuMenu,0,0);lv_obj_set_style_radius(imuMenu,0,0);lv_obj_set_style_border_width(imuMenu,0,0);
  lv_obj_set_style_bg_color(imuMenu,lv_color_hex(AndroidPalette::settings),0);lv_obj_set_style_bg_opa(imuMenu,LV_OPA_COVER,0);
  text(imuMenu,"IMU / COMPASS",&inter_24,240,30);
  text(imuMenu,"AXIS POINTING UP",&inter_16,105,79);
  mountUpChoice=lv_dropdown_create(imuMenu);lv_dropdown_set_options(mountUpChoice,"+X\n-X\n+Y\n-Y\n+Z\n-Z");
  lv_obj_set_size(mountUpChoice,200,52);lv_obj_set_pos(mountUpChoice,254,53);
  text(imuMenu,"AXIS POINTING STARBOARD",&inter_16,125,145);
  mountRightChoice=lv_dropdown_create(imuMenu);lv_dropdown_set_options(mountRightChoice,"+X\n-X\n+Y\n-Y\n+Z\n-Z");
  lv_obj_set_size(mountRightChoice,200,52);lv_obj_set_pos(mountRightChoice,254,119);
  text(imuMenu,"Starboard = right when facing the bow.",&inter_16,240,185);
  text(imuMenu,"Use printed board axis marks (+ / -).",&inter_16,240,205);
  mountStatus=text(imuMenu,"",&inter_16,240,230,0xffbb45);
  depthButton(imuMenu,"SAVE ORIENTATION",20,251,440,58,saveMount);
  depthButton(imuMenu,"COMPASS ALIGNMENT",20,320,440,65,openAlign);
  depthButton(imuMenu,"BACK TO SETUP",20,399,440,60,closeImuMenu);
 }
 auto mount=DisplayBuffer::mounting(mountYaw);lv_dropdown_set_selected(mountUpChoice,DisplayBuffer::axisIndex(mount.up));lv_dropdown_set_selected(mountRightChoice,DisplayBuffer::axisIndex(DisplayBuffer::cross(mount.forward,mount.up)));lv_label_set_text(mountStatus,gatewayClient()?"SET ON WIRED MASTER":"CHECK LEVEL / HEADING AFTER CHANGE");center(mountStatus,230);
 hide(imuMenu,false);lv_obj_move_foreground(imuMenu);
}
// Fixed offsets are independent of GPS source; Victorian DST applies only to UTC+10.
lv_obj_t *timePanel=nullptr,*timeZoneValue=nullptr,*timeZoneSwitch=nullptr,*timeStatus=nullptr;
int draftZone=600;bool draftVicDst=true;
void updateZonePanel(){
 char b[32];snprintf(b,sizeof b,"UTC%c%02d:%02d",draftZone<0?'-':'+',abs(draftZone)/60,abs(draftZone)%60);
 lv_label_set_text(timeZoneValue,b);center(timeZoneValue,106);
 if(draftZone==600)lv_obj_clear_state(timeZoneSwitch,LV_STATE_DISABLED);else lv_obj_add_state(timeZoneSwitch,LV_STATE_DISABLED);
 if(draftVicDst&&draftZone==600)lv_obj_add_state(timeZoneSwitch,LV_STATE_CHECKED);else lv_obj_clear_state(timeZoneSwitch,LV_STATE_CHECKED);
}
void adjustZone(lv_event_t* e){
 draftZone+=int(intptr_t(lv_event_get_user_data(e)));if(draftZone<-720)draftZone=-720;if(draftZone>840)draftZone=840;
 if(draftZone!=600)draftVicDst=false;
 updateZonePanel();lv_label_set_text(timeStatus,"");
}
void toggleZoneDst(lv_event_t*){draftVicDst=draftZone==600&&lv_obj_has_state(timeZoneSwitch,LV_STATE_CHECKED);}
void defaultZone(lv_event_t*){draftZone=600;draftVicDst=true;updateZonePanel();lv_label_set_text(timeStatus,"DEFAULT READY TO SAVE");center(timeStatus,371);}
void closeZone(lv_event_t*){hide(timePanel,true);}
void saveZone(lv_event_t*){
 uint32_t v=0x35000000u|uint32_t(draftZone+720)|((draftVicDst&&draftZone==600)?2048u:0u);
 Preferences p;bool ok=false;if(p.begin("timeZone35",false)){ok=p.putUInt("config",v)==sizeof(uint32_t);p.end();}
 if(ok){timeZoneBase=draftZone;timeZoneVicDst=draftZone==600&&draftVicDst;}
 lv_label_set_text(timeStatus,ok?"TIME ZONE SAVED":"SAVE FAILED");center(timeStatus,371);
}
void openZone(lv_event_t*){
 if(!timePanel){
  timePanel=lv_obj_create(lv_layer_top());lv_obj_set_size(timePanel,480,480);lv_obj_set_pos(timePanel,0,0);
  lv_obj_clear_flag(timePanel,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_style_pad_all(timePanel,0,0);lv_obj_set_style_radius(timePanel,0,0);lv_obj_set_style_border_width(timePanel,0,0);
  lv_obj_set_style_bg_color(timePanel,lv_color_hex(AndroidPalette::settings),0);lv_obj_set_style_bg_opa(timePanel,LV_OPA_COVER,0);
  text(timePanel,"TIME ZONE",&inter_24,240,28);
  text(timePanel,"STANDARD UTC OFFSET",&inter_16,240,65);
  timeZoneValue=text(timePanel,"UTC+10:00",&inter_48,240,106);
  depthButton(timePanel,"-1 H",12,148,110,52,adjustZone,(void*)intptr_t(-60));
  depthButton(timePanel,"-15 M",128,148,110,52,adjustZone,(void*)intptr_t(-15));
  depthButton(timePanel,"+15 M",244,148,110,52,adjustZone,(void*)intptr_t(15));
  depthButton(timePanel,"+1 H",360,148,108,52,adjustZone,(void*)intptr_t(60));
  text(timePanel,"VICTORIA DAYLIGHT SAVING",&inter_16,165,242);
  timeZoneSwitch=lv_switch_create(timePanel);lv_obj_set_size(timeZoneSwitch,82,38);lv_obj_set_pos(timeZoneSwitch,372,222);
  lv_obj_add_event_cb(timeZoneSwitch,toggleZoneDst,LV_EVENT_VALUE_CHANGED,nullptr);
  text(timePanel,"UTC+10 only; other zones use fixed offsets.",&inter_16,240,275);
  depthButton(timePanel,"RESET TO MELBOURNE",20,300,440,52,defaultZone);
  timeStatus=text(timePanel,"",&inter_16,240,371,0xffbb45);
  depthButton(timePanel,"SAVE",12,411,220,55,saveZone);depthButton(timePanel,"BACK",248,411,220,55,closeZone);
 }
 draftZone=timeZoneBase;draftVicDst=timeZoneVicDst;updateZonePanel();lv_label_set_text(timeStatus,"");hide(timePanel,false);lv_obj_move_foreground(timePanel);
}
void menuTile(const char* icon,const char* label,int x,int y,lv_event_cb_t cb){
 auto b=lv_btn_create(masterMenu);lv_obj_set_size(b,220,104);lv_obj_set_pos(b,x,y);lv_obj_set_style_bg_color(b,lv_color_hex(0x263c50),0);
 auto i=lv_label_create(b);lv_label_set_text(i,icon);lv_obj_align(i,LV_ALIGN_TOP_MID,0,9);
 auto l=lv_label_create(b);lv_label_set_text(l,label);lv_obj_set_style_text_font(l,&inter_16,0);lv_obj_align(l,LV_ALIGN_BOTTOM_MID,0,-9);
 lv_obj_add_event_cb(b,cb,LV_EVENT_CLICKED,nullptr);
}
void openMaster(lv_event_t*){
 if(!masterMenu){
  masterMenu=lv_obj_create(lv_layer_top());lv_obj_set_size(masterMenu,480,480);lv_obj_set_pos(masterMenu,0,0);
  lv_obj_clear_flag(masterMenu,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_style_pad_all(masterMenu,0,0);lv_obj_set_style_radius(masterMenu,0,0);lv_obj_set_style_border_width(masterMenu,0,0);
  lv_obj_set_style_bg_color(masterMenu,lv_color_hex(AndroidPalette::settings),0);lv_obj_set_style_bg_opa(masterMenu,LV_OPA_COVER,0);
  text(masterMenu,"MASTER SETUP · V0.38",&inter_24,240,25);
  menuTile(LV_SYMBOL_SETTINGS,"IMU / COMPASS",12,52,openImuMenu);
  menuTile(LV_SYMBOL_DOWN,"DEPTH OFFSET",248,52,openDepth);
  menuTile(LV_SYMBOL_IMAGE,"DISPLAY / DAMPING",12,162,showDisplayMenu);
  menuTile(LV_SYMBOL_REFRESH,"WEATHER / NMEA",248,162,openSensorSettings);
  menuTile(LV_SYMBOL_WIFI,"WI-FI GATEWAY",12,272,gatewaySettings);
  menuTile(LV_SYMBOL_EDIT,"SAILS / POLARS",248,272,openWardrobe);
  auto diag=depthButton(masterMenu,"DIAGNOSTICS",12,383,148,48,showDiagnostics);lv_obj_set_style_text_font(lv_obj_get_child(diag,0),&inter_16,0);
  depthButton(masterMenu,"SYSTEM",166,383,148,48,showPerformance);
  auto zone=depthButton(masterMenu,"TIME ZONE",320,383,148,48,openZone);lv_obj_set_style_text_font(lv_obj_get_child(zone,0),&inter_16,0);
  auto ret=depthButton(masterMenu,"RETURN",12,437,456,35,closeMaster);lv_obj_set_style_text_font(lv_obj_get_child(ret,0),&inter_16,0);
 }
 hide(masterMenu,false);lv_obj_move_foreground(masterMenu);
}
void updateHoldNotice(){
 auto p=lv_scr_act();
 const bool eligible=p==pages[0]||p==pages[1]||p==pages[4]||p==pages[5]||p==pages[6]||p==pages[7]||p==pages[10];
 bool headingAlert=headingNotice.update((p==pages[6]||p==pages[10])&&selectedHeadingHeld,millis());
 const bool relevant=p==pages[0]||p==pages[1]?windHeld:p==pages[4]?(depthNotice.visible||speedHeld):p==pages[5]?polarHeld:p==pages[6]?(windHeld||headingAlert||variationHeld||heelHeld||waypointHeld):p==pages[7]?weatherHeld:p==pages[10]?(windHeld||headingAlert||speedHeld||depthNotice.visible||polarHeld):false;
 if(!holdNotice){holdNotice=text(lv_layer_top(),"HELD DATA - CHECK SOURCE",&inter_16,240,9,0xffbb45);lv_obj_set_style_bg_color(holdNotice,lv_color_black(),0);lv_obj_set_style_bg_opa(holdNotice,LV_OPA_COVER,0);lv_obj_clear_flag(holdNotice,LV_OBJ_FLAG_CLICKABLE);}
 // Setup panels should never be covered by a data warning.
 hide(holdNotice,!eligible||!relevant||(masterMenu&&!lv_obj_has_flag(masterMenu,LV_OBJ_FLAG_HIDDEN))||
  (controls&&!lv_obj_has_flag(controls,LV_OBJ_FLAG_HIDDEN))||(depthPanel&&!lv_obj_has_flag(depthPanel,LV_OBJ_FLAG_HIDDEN))||
  (imuMenu&&!lv_obj_has_flag(imuMenu,LV_OBJ_FLAG_HIDDEN))||(alignPanel&&!lv_obj_has_flag(alignPanel,LV_OBJ_FLAG_HIDDEN))||
  (sensorPanel&&!lv_obj_has_flag(sensorPanel,LV_OBJ_FLAG_HIDDEN))||(timePanel&&!lv_obj_has_flag(timePanel,LV_OBJ_FLAG_HIDDEN))||gwPanel||(wardrobe&&!lv_obj_has_flag(wardrobe,LV_OBJ_FLAG_HIDDEN)));
 if(!lv_obj_has_flag(holdNotice,LV_OBJ_FLAG_HIDDEN)){lv_label_set_text(holdNotice,p==pages[6]?(headingAlert?(selectedHeadingHeld?"HELD HEADING - CHECK SOURCE":"HEADING RECOVERING"):waypointHeld?"HELD WAYPOINT - CHECK SOURCE":variationHeld?"HELD VARIATION - CHECK SOURCE":heelHeld?"HELD HEEL - CHECK SOURCE":"HELD WIND - CHECK SOURCE"):p==pages[4]?(depthNotice.visible?(depthHeld?"HELD DEPTH - CHECK SOURCE":"DEPTH RECOVERING"):"HELD SOG - CHECK SOURCE"):p==pages[10]&&headingAlert?(selectedHeadingHeld?"HELD HEADING - CHECK SOURCE":"HEADING RECOVERING"):"HELD DATA - CHECK SOURCE");lv_obj_move_foreground(holdNotice);center(holdNotice,9);}
}
