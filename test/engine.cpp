#include "../src/panchang.h"
#include <stdlib.h>
using namespace pj;
int main(int c,char**v){ // tz lat lon y m d n
 setenv("TZ",v[1],1);tzset();Place p{atof(v[2]),atof(v[3])};int y=atoi(v[4]),m=atoi(v[5]),d=atoi(v[6]),n=atoi(v[7]);
 for(int i=0;i<n;i++){Day o;compute(y,m,d,p,o);
 printf("%04d-%02d-%02d|%.6f|%.6f|%d|%.6f|%d|%.6f|%d|%.6f|%d|%.6f|%d|%d|%d|%d|%d/%d|%d/%d/%d|%d/%d/%d|%d/%d/%d|%s\n",y,m,d,o.rise,o.set,o.tithi,o.tithiEnd,o.nak,o.nakEnd,o.yoga,o.yogaEnd,o.karana,o.karanaEnd,o.masa,o.adhika,o.vikram,o.shaka,o.tamM,o.tamD,o.malM,o.malD,o.kollam,o.benM,o.benD,o.bangla,o.natM,o.natD,o.natY,o.fest?o.fest:"");
 addDays(y,m,d,1);}}
