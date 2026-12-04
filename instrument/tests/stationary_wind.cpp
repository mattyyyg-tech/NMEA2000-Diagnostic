#include "../StationaryWind.h"
#include <cassert>
int main(){StationaryWind s;
 assert(!s.update(0,.1f));assert(!s.update(4999,.2f));assert(s.update(5000,.2f));
 assert(s.update(5100,.6f));assert(s.update(5200,.71f));assert(s.update(9000,.5f));
 assert(s.update(10000,.8f));assert(!s.update(15000,.8f));
 assert(!s.update(16000,.4f));assert(!s.update(17000,.2f));assert(s.update(22000,.2f));
 assert(!s.update(22100,NAN));assert(!s.update(22200,.1f));
 StationaryWind t;assert(!t.update(0xfffffff0u,.1f));assert(t.update(4984,.1f));
}
