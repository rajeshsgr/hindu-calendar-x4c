#include "../src/panchang.h"
#include <stdlib.h>
using namespace pj;
int main(int c,char**v){setenv("TZ",v[1],1);tzset();Place p{atof(v[2]),atof(v[3])};int y=2026,m=1,d=1;for(int i=0;i<1461;i++){Day o;compute(y,m,d,p,o,false);if(o.ekadashi)printf("%04d-%02d-%02d %d\n",y,m,d,o.tithi);addDays(y,m,d,1);}}
