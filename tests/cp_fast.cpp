
#include <cstdio>
#include "megadrive.h"
static void I(MegaDrive&m){m.reset();m.bus().setZ80Reset(false);m.bus().advanceBusTiming(8);m.loadZ80Ram(0,0xFE);m.loadZ80Ram(1,0);m.loadZ80Ram(2,0xC3);m.loadZ80Ram(3,0);m.loadZ80Ram(4,0);}
static unsigned F(unsigned a,unsigned n){int x=int(a)-int(n),r=x&255;unsigned f=2;if(r&128)f|=128;if(!r)f|=64;if((a^n^r)&16)f|=16;if((a^n)&(a^r)&128)f|=4;if(x<0)f|=1;return f|(n&40);}
int main(){MegaDrive m;I(m);for(unsigned a=0;a<256;a++)for(unsigned n=0;n<256;n++){m.z80().setA(a);m.loadZ80Ram(0,0xFE);m.loadZ80Ram(1,n);if(m.runZ80Cycles(7)!=7||m.z80().a()!=a||m.z80().f()!=F(a,n)){printf("CP_FAIL %02X %02X got %02X/%02X exp %02X\n",a,n,m.z80().a(),m.z80().f(),F(a,n));return 1;}m.runZ80Cycles(10);}puts("CP_65536_OK");}