#include "../DisplayBuffer.h"
#include <cassert>
#include <cmath>
int main(){
 using namespace DisplayBuffer;
 Hold h;assert(!std::isfinite(h.get(1,FastHold)));h.set(123,100);
 h.set(NAN,200);assert(h.get(5000,FastHold)==123);assert(!std::isfinite(h.get(15100,FastHold)));
 h.set(1,0xfffffff0u);assert(h.get(32,100)==1);h.clear();assert(!std::isfinite(h.get(32,100)));
 Filter f;assert(f.step(359,.1,.1,true)==359);assert(f.step(1,.1,.1,true)==0);
 assert(f.step(5,.1,.1,true)==2.5);assert(!std::isfinite(f.step(NAN,.1,.1,true)));
 assert(filtered(20,10,.1,.1,false)==15);
 for(unsigned up=0;up<6;up++){for(unsigned right=0;right<6;right++){int m=mountFromUpRight(up,right);assert((m<0)==(up/2==right/2));if(m>=0){auto a=mounting(m);assert(equal(a.up,axis(up)));assert(equal(cross(a.forward,a.up),axis(right)));}}}
 assert(DefaultMount==mountFromUpRight(2,0));
 RecoveryNotice warning;assert(warning.update(true,100));assert(warning.update(false,500));assert(!warning.update(false,1100));
 DepthSource depth;assert(!depth.accept(4,false,1));assert(depth.accept(5,true,10));assert(!depth.accept(4,false,20));assert(!depth.accept(4,true,30));assert(depth.accept(5,false,40));assert(depth.accept(5,true,50));assert(depth.accept(4,true,5050)); // +Y up, +X starboard -> -Z bow; +Z points aft.
 for(unsigned i=0;i<24;i++){auto m=mounting(i);auto a=m.forward,b=m.up;
 assert(a.x*b.x+a.y*b.y+a.z*b.z==0);assert(a.x*a.x+a.y*a.y+a.z*a.z==1);assert(b.x*b.x+b.y*b.y+b.z*b.z==1);
 for(unsigned j=0;j<i;j++){auto n=mounting(j);assert(a.x!=n.forward.x||a.y!=n.forward.y||a.z!=n.forward.z||b.x!=n.up.x||b.y!=n.up.y||b.z!=n.up.z);}
 }
}
