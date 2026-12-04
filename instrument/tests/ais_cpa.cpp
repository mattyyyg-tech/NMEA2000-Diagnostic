#include "../AisCpa.h"
#include <cassert>
#include <cmath>
int main(){
 auto a=aisCpa(2,0,5,0,5,180);assert(a.valid&&fabs(a.distanceNm)<1e-8&&fabs(a.minutes-12)<1e-8);
 a=aisCpa(2,0,5,180,5,0);assert(a.valid&&a.receding&&a.minutes==0&&fabs(a.distanceNm-2)<1e-8);
 a=aisCpa(2,0,5,0,5,0);assert(!a.valid&&a.parallel);
 a=aisCpa(2,0,0,NAN,10,180);assert(a.valid&&fabs(a.minutes-12)<1e-8);
 a=aisCpa(2,0,5,NAN,10,180);assert(!a.valid);
 a=aisCpa(1,90,5,0,5,270);assert(a.valid&&fabs(a.distanceNm-sqrt(.5))<1e-8&&fabs(a.minutes-6)<1e-8);
}
