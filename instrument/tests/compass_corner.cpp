#include "../CompassCorner.h"
#include <cassert>
int main(){
 assert(compassCornerFits(4,2,100,16));assert(compassCornerFits(376,2,100,16));
 assert(compassCornerFits(4,20,60,30));assert(compassCornerFits(416,20,60,30));
 assert(!compassCornerFits(4,20,132,66));assert(!compassCornerFits(344,20,132,66));
 assert(!compassCornerFits(230,0,20,20));assert(!compassCornerFits(-1,2,10,10));
 for(int w=1;w<=140;w++)for(int h=1;h<=90;h++)assert(compassCornerFits(4,20,w,h)==compassCornerFits(476-w,20,w,h));
}
