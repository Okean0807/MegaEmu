
#include <cstdio>
#include "megadrive.h"
static void I(MegaDrive&m){m.reset();m.bus().setZ80Reset(false);}
static unsigned O(unsigned a,unsigned f){bool n=f&2,h=f&16,c=f&1;unsigned adj=0,nc=c;if(c||a>0x99){adj|=0x60;nc=1;}if(h||(a&15)>9)adj|=6;unsigned r=n?(a-adj)&255:(a+adj)&255;unsigned nf=(r&128)|(!r?64:0)|((r^a)&16)|((__builtin_parity(r)==0)?4:0)|(n?2:0)|(nc?1:0)|(r&40);return (r<<8)|nf;}
int main(){MegaDrive m;for(unsigned a=0;a<256;a++)for(unsigned f=0;f<256;f++){I(m);m.z80().setA(a);m.z80().setF(f);m.loadZ80Ram(0,0x27);if(m.runZ80Cycles(4)!=4)return 2;unsigned e=O(a,f);if(m.z80().a()!=(e>>8)||m.z80().f()!=(e&255)){printf("FAIL %02X/%02X got %02X/%02X exp %02X/%02X\n",a,f,m.z80().a(),m.z80().f(),e>>8,e&255);return 1;}}puts("DAA_65536_OK");}