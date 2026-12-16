#include "../STHeading.h"
#include <cassert>
struct V{float x,y,z;};
int main(){
 using namespace STHeading;
 V up={0,0,1},north={0,30,-40};
 assert(std::fabs(heading(north,up,V{0,1,0}))<.001);
 assert(std::fabs(heading(north,up,V{1,0,0})-90)<.001);
 assert(std::fabs(heading(north,up,V{0,-1,0})-180)<.001);
 assert(std::fabs(heading(north,up,V{-1,0,0})-270)<.001);
 // Board rolled 30 degrees around its forward axis; horizontal north unchanged.
 assert(std::fabs(heading(V{20,30,-34.641016f},V{-.5f,0,.8660254f},V{0,1,0}))<.001);
 assert(std::isnan(heading(V{0,0,40},up,V{0,1,0})));
 assert(std::isnan(heading(V{0,1,0},up,V{0,1,0})));
 assert(std::fabs(aligned(350,20)-10)<.001);
 assert(std::fabs(aligned(5,-10)-355)<.001);
 assert(std::fabs(aligned(25,NAN)-25)<.001);
 assert(std::isnan(aligned(NAN,25)));
 assert(std::fabs(offset(0x29000000u|1900u,0)-10)<.001);
 assert(std::isnan(offset(0x29000000u|1900u,1)));
 assert(std::isnan(offset(0,0)));
 assert(fresh(400,100)&&!fresh(450,100)&&!fresh(500,0));
 assert(fresh(10,0xfffffff0u));
}
