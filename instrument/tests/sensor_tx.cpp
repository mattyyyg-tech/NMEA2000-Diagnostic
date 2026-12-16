#include "../SensorTx.h"
#include <cassert>
int main(){using namespace SensorTx;Sample s={};s.enabled=true;s.headingAt=s.attAt=s.rotAt=s.envAt=100;s.heading=359;s.pitch=10;s.heel=-20;s.rot=5;s.temp=20;s.rh=50;s.pressure=1013;
assert(headingOK(s,200)&&attitudeOK(s,200)&&rotationOK(s,200)&&weatherOK(s,200));
assert(!headingOK(s,450)&&!attitudeOK(s,450)&&!rotationOK(s,450)&&!weatherOK(s,5100));
assert(std::fabs(temperature(28,-35)-24.5f)<.001f);assert(clampOffset(-200)==-150&&clampOffset(200)==150);
assert(std::fabs(dewPoint(20,50)-9.26f)<.1f);assert(std::isnan(dewPoint(20,0)));
s.rh=NAN;assert(pressureOK(s,200)&&tempOK(s,200)&&!humidityOK(s,200)&&weatherOK(s,200));
s.temp=NAN;assert(!tempOK(s,200)&&pressureOK(s,200));s.pressure=NAN;assert(!weatherOK(s,200));
s.enabled=false;assert(!headingOK(s,200)&&!weatherOK(s,200));
s.enabled=true;s.heading=NAN;assert(!headingOK(s,200));assert(fresh(10,0xfffffff0u,350));
}
