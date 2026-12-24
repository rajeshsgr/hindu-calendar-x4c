#include <stdlib.h>
#include "../src/pages.h"
static uint8_t fb[48000];
static void save(const char* n){FILE*f=fopen(n,"wb");fprintf(f,"P4\n480 800\n");for(int y=0;y<800;y++){uint8_t r[60]={0};for(int x=0;x<480;x++){int X=y,Y=479-x;if(!(fb[Y*100+X/8]&(0x80>>(X&7))))r[x/8]|=0x80>>(x&7);}fwrite(r,1,60,f);}fclose(f);}
int main(){setenv("TZ","CST6CDT,M3.2.0,M11.1.0",1);tzset();Canvas c{fb};Cfg g;pj::Day o;
pj::compute(2026,12,24,g.p,o);pageToday(c,g,o,100);save("/tmp/r0.pbm");pageMonth(c,g,2026,12,24);save("/tmp/r1.pbm");pageRegional(c,g,o);save("/tmp/r2.pbm");
pageSetup(c,"Panchang-4F2A","k7mq29xd","Waiting for your phone");save("/tmp/r3.pbm");
pj::compute(2026,12,20,g.p,o);pageToday(c,g,o,12);save("/tmp/r4.pbm");
setenv("TZ","IST-5:30",1);tzset();g.city="Thiruvananthapuram";g.p={8.52,76.94};pj::compute(2026,5,29,g.p,o);pageToday(c,g,o,90);save("/tmp/r5.pbm");pageMonth(c,g,2026,10,0);save("/tmp/r6.pbm");pageMonth(c,g,2026,5,0);save("/tmp/r7.pbm");}
