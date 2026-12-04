// Small chroma-keyed canvas: truly filled apparent arrow, outlined true arrow.
// No full-screen canvas added, and no unsupported font glyphs.
static lv_color_t windArrowPixels[2][64*64];
lv_obj_t* makeWindArrow(lv_obj_t* p,int i){
 auto o=lv_canvas_create(p);lv_canvas_set_buffer(o,windArrowPixels[i],64,64,LV_IMG_CF_TRUE_COLOR_CHROMA_KEYED);
 lv_canvas_fill_bg(o,LV_COLOR_CHROMA_KEY,LV_OPA_COVER);lv_obj_clear_flag(o,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(o,LV_OBJ_FLAG_GESTURE_BUBBLE);return o;
}
struct WApt{float x,y;};
float waCross(WApt a,WApt b,WApt p){return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);}
float waEdge(WApt a,WApt b,WApt p){return fabsf(waCross(a,b,p))/fmaxf(.1f,hypotf(b.x-a.x,b.y-a.y));}
void drawWindArrow(int i,float a){
 auto o=windArrows[i];if(!o)return;
 float t=a*RAD,s=sinf(t),c=cosf(t);
 // Centre of arrow at radius 212; triangle from radius 191 to 232.
 WApt tip{32-21*s,32+21*c},l{32+20*s-15*c,32-20*c-15*s},r{32+20*s+15*c,32-20*c+15*s};
 auto color=lv_color_hex(tint(i?0x55e47d:0x42b4ff));
 for(int y=0;y<64;y++)for(int x=0;x<64;x++){
  WApt p{float(x),float(y)};float a1=waCross(tip,l,p),a2=waCross(l,r,p),a3=waCross(r,tip,p);
  bool inside=(a1>=0&&a2>=0&&a3>=0)||(a1<=0&&a2<=0&&a3<=0);
  bool filled=inside&&(!i||waEdge(tip,l,p)<3||waEdge(l,r,p)<3||waEdge(r,tip,p)<3);
  windArrowPixels[i][y*64+x]=filled?color:LV_COLOR_CHROMA_KEY;
 }
 lv_obj_set_pos(o,int(lroundf(240+212*s))-32,int(lroundf(240-212*c))-32);
 lv_obj_invalidate(o);
}
