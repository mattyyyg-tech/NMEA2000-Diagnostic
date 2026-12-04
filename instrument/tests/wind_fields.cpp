#include "../WindFields.h"
#include <cassert>
#include <cmath>
int main(){
 uint8_t b[]={0,0xe8,0x03,0x5c,0x3d,0xfa,0xff,0xff};
 auto w=decodeWind130306(b,8);
 assert(w.apparent&&fabs(w.speed-10)<.001&&fabs(w.angle-90)<.02);
 b[3]=b[4]=255;w=decodeWind130306(b,8);assert(w.apparent&&isfinite(w.speed)&&isnan(w.angle));
 b[1]=b[2]=255;b[3]=0x5c;b[4]=0x3d;w=decodeWind130306(b,8);assert(w.apparent&&isnan(w.speed)&&isfinite(w.angle));
 b[5]=0xfb;assert(!decodeWind130306(b,8).apparent);
 assert(!decodeWind130306(b,5).apparent);
 b[5]=0xfa;b[1]=b[2]=0;b[3]=b[4]=0;w=decodeWind130306(b,8);assert(w.apparent&&w.speed==0&&w.angle==0);
 b[1]=0xfd;b[2]=0xff;assert(isnan(decodeWind130306(b,8).speed));
}
