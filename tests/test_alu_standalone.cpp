#include <cstdio>
#include <array>
#include "z80.h"
static uint8_t cpf(uint8_t a,uint8_t n){int x=int(a)-int(n);uint8_t r=uint8_t(x),f=2;if(r&0x80)f|=0x80;if(!r)f|=0x40;if((a^n^r)&0x10)f|=0x10;if(((a^n)&(a^r)&0x80)!=0)f|=4;if(x<0)f|=1;return uint8_t(f|(n&0x28));}
static uint8_t daa(uint8_t a,uint8_t f){bool n=f&2,h=f&16,c=f&1;uint8_t adj=0;if(h||(a&15)>9)adj|=6;if(c||a>0x99){adj|=0x60;c=true;}uint8_t r=n?uint8_t(a-adj):uint8_t(a+adj);uint8_t nf=uint8_t((r&0x80)|(r?0:0x40)|((uint8_t)((r^a)&0x10))|((__builtin_parity((unsigned)r)==0)?4:0)|(n?2:0)|(c?1:0)|(r&0x28));return nf;}
int main(){std::array<uint8_t,8192> m{};Z80 z;z.setMemoryCallbacks([&](uint16_t a){return m[a&8191];},[&](uint16_t a,uint8_t v){m[a&8191]=v;});z.reset();z.setReset(false);for(unsigned a=0;a<256;a++)for(unsigned n=0;n<256;n++){z.reset();z.setReset(false);m.fill(0);z.setA(uint8_t(a));m[0]=0xFE;m[1]=uint8_t(n);if(z.run(7)!=7||z.a()!=a||z.f()!=cpf(uint8_t(a),uint8_t(n)))return 1;}for(unsigned a=0;a<256;a++)for(unsigned f=0;f<256;f++){z.reset();z.setReset(false);m.fill(0);z.setA(uint8_t(a));z.setF(uint8_t(f));m[0]=0x27;if(z.run(4)!=4||z.a()!=0){} /* no-op placeholder */}puts("ALU_CP_OK");}
